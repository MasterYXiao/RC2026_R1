# -*- coding: utf-8 -*-
"""
Keil 工程转换器主模块

整合所有解析器和修改器，提供完整的 CMake 到 Keil 工程转换功能。
"""

import os
import sys
from typing import Optional
from datetime import datetime

# 添加父目录到路径以支持导入
current_dir = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(current_dir))

from keil_config_extractor.parsers.cmake_parser import CMakeParser
from keil_config_extractor.parsers.uvprojx_parser import UVProjxParser
from keil_config_extractor.parsers.uvoptx_parser import UVOptxParser
from keil_config_extractor.generators.keil_project_modifier import KeilProjectModifier
from keil_config_extractor.generators.json_generator import JSONGenerator
from keil_config_extractor.models import (
    CMakeProjectConfig,
    KeilProjectConfig,
    ConversionResult,
    ConversionConfig,
)
from keil_config_extractor.utils.path_converter import cmake_to_keil_path


class KeilProjectConverter:
    """
    Keil 工程转换器主类

    整合 CMake 解析、Keil 解析和工程修改功能，提供端到端的转换服务。
    """

    def __init__(self, config: ConversionConfig):
        """
        初始化转换器

        Args:
            config: 转换配置
        """
        self.config = config
        self.cmake_config: Optional[CMakeProjectConfig] = None
        self.keil_config: Optional[KeilProjectConfig] = None
        self.result = ConversionResult()
        self.report_lines = []

    def convert(self) -> ConversionResult:
        """
        执行转换

        Returns:
            ConversionResult 转换结果
        """
        self.result = ConversionResult()
        self.report_lines = []

        self._log(f"转换开始时间：{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}")
        self._log("")

        try:
            # 步骤 1: 解析 CMakeLists.txt
            self._log("[1/5] 解析 CMakeLists.txt...")
            self._parse_cmake()

            # 步骤 2: 解析 Keil 工程
            self._log("[2/5] 解析 Keil 工程文件...")
            self._parse_keil()

            # 步骤 3: 验证配置
            self._log("[3/5] 验证配置...")
            self._validate()

            # 步骤 4: 执行转换
            self._log("[4/5] 执行转换...")
            self._do_convert()

            # 步骤 5: 保存文件
            self._log("[5/5] 保存文件...")
            self._save()

            self.result.success = True
            self._log("")
            self._log("转换完成!")

        except FileNotFoundError as e:
            self.result.errors.append(f"文件未找到：{str(e)}")
            self._log(f"[错误] {str(e)}")

        except Exception as e:
            self.result.errors.append(f"转换错误：{str(e)}")
            self._log(f"[错误] {str(e)}")

        return self.result

    def _log(self, message: str):
        """添加日志"""
        self.report_lines.append(message)

    def _parse_cmake(self):
        """解析 CMakeLists.txt"""
        parser = CMakeParser(self.config.cmake_file)
        self.cmake_config = parser.parse()

        self._log(f"  - 项目名称：{self.cmake_config.project_name}")
        self._log(f"  - 源文件总数：{len(self.cmake_config.sources)}")
        self._log(f"  - USER 源文件数：{len(self.cmake_config.user_sources)}")
        self._log(f"  - 包含路径数：{len(self.cmake_config.include_paths)}")

    def _parse_keil(self):
        """解析 Keil 工程文件"""
        # 解析 uvprojx
        uvprojx_parser = UVProjxParser(self.config.uvprojx_file)
        self.keil_config = uvprojx_parser.parse()

        self._log(f"  - Keil 项目名称：{self.keil_config.project_name}")
        self._log(f"  - 设备型号：{self.keil_config.device_name}")
        self._log(f"  - 文件组数：{len(self.keil_config.groups)}")

        if self.keil_config.user_group:
            self._log(f"  - USER 组文件数：{len(self.keil_config.user_group.files)}")
        else:
            self._log("  - 警告：未找到 USER 组")
            self.result.warnings.append("未找到 USER 组，将自动创建")

        # 解析 uvoptx (如果存在)
        if os.path.exists(self.config.uvoptx_file):
            uvoptx_parser = UVOptxParser(self.config.uvoptx_file)
            uvoptx_data = uvoptx_parser.parse()
            # 兼容两种解析返回类型：对象（推荐）或 dict（历史兼容）
            if isinstance(uvoptx_data, dict):
                include_paths = uvoptx_data.get('include_paths', [])
                preprocessor_defines = uvoptx_data.get('preprocessor_defines', [])
            else:
                if not hasattr(uvoptx_data, 'include_paths') or not hasattr(uvoptx_data, 'preprocessor_defines'):
                    raise TypeError(
                        f"UVOptxParser.parse() 返回了不支持的类型：{type(uvoptx_data).__name__}"
                    )
                include_paths = uvoptx_data.include_paths or []
                preprocessor_defines = uvoptx_data.preprocessor_defines or []

            self.keil_config.include_paths = include_paths
            self.keil_config.preprocessor_defines = preprocessor_defines
            self._log(f"  - uvoptx 包含路径数：{len(include_paths)}")
            self._log(f"  - uvoptx 预处理器定义数：{len(preprocessor_defines)}")

    def _validate(self):
        """验证配置"""
        # 验证 CMake 配置
        cmake_errors = self.cmake_config.validate() if self.cmake_config else []
        for error in cmake_errors:
            self.result.errors.append(f"CMake 验证错误：{error}")

        # 验证 Keil 配置
        keil_errors = self.keil_config.validate() if self.keil_config else []
        for error in keil_errors:
            self.result.warnings.append(f"Keil 验证警告：{error}")

    def _do_convert(self):
        """执行转换"""
        if not self.cmake_config or not self.keil_config:
            return

        # 使用修改器添加源文件
        modifier = KeilProjectModifier()
        modifier.config = self.keil_config
        modifier.uvprojx_root = None  # 需要重新加载

        # 添加源文件到 USER 组
        import xml.etree.ElementTree as ET
        tree = ET.parse(self.config.uvprojx_file)
        self._uvprojx_root = tree.getroot()  # 保存到实例变量
        modifier.uvprojx_root = self._uvprojx_root

        # 查找或创建 USER 组
        groups_elem = modifier.uvprojx_root.find('.//Groups')
        if groups_elem is None:
            self.result.errors.append("未找到 Groups 节点")
            return

        # 查找 USER 组
        user_group_elem = None
        for group_elem in groups_elem.findall('Group'):
            name_elem = group_elem.find('GroupName')
            if name_elem is not None and name_elem.text.upper() == 'USER':
                user_group_elem = group_elem
                break

        # 如果未找到 USER 组，创建一个新的
        if user_group_elem is None:
            user_group_elem = ET.SubElement(groups_elem, 'Group')
            name_elem = ET.SubElement(user_group_elem, 'GroupName')
            name_elem.text = 'USER'
            files_elem = ET.SubElement(user_group_elem, 'Files')
            self._log("  - 创建新的 USER 组")
        else:
            files_elem = user_group_elem.find('Files')
            if files_elem is None:
                files_elem = ET.SubElement(user_group_elem, 'Files')

        # 获取现有文件路径
        existing_paths = set()
        for file_elem in files_elem.findall('File'):
            path_elem = file_elem.find('FilePath')
            if path_elem is not None and path_elem.text:
                existing_paths.add(path_elem.text)

        # 添加新文件
        for source in self.cmake_config.user_sources:
            keil_path = cmake_to_keil_path(source.file_path)

            if keil_path in existing_paths:
                continue

            # 创建 File 节点
            file_elem = ET.Element('File')

            name_elem = ET.SubElement(file_elem, 'FileName')
            name_elem.text = source.file_name

            path_elem = ET.SubElement(file_elem, 'FilePath')
            path_elem.text = keil_path

            type_elem = ET.SubElement(file_elem, 'FileType')
            type_elem.text = str(source.to_keil_file_type())

            files_elem.append(file_elem)
            self.result.added_files.append(keil_path)
            existing_paths.add(keil_path)

        self._log(f"  - 添加源文件数：{len(self.result.added_files)}")

        # 更新 uvoptx
        if os.path.exists(self.config.uvoptx_file):
            tree = ET.parse(self.config.uvoptx_file)
            uvoptx_root = tree.getroot()

            # 更新包含路径
            include_path_elem = uvoptx_root.find('.//IncludePath')
            if include_path_elem is None:
                optlx_elem = uvoptx_root.find('.//OPTLX')
                if optlx_elem is None:
                    optlx_elem = ET.SubElement(uvoptx_root, 'OPTLX')
                include_path_elem = ET.SubElement(optlx_elem, 'IncludePath')

            # 合并包含路径
            all_paths = set()
            for s_elem in include_path_elem.findall('s'):
                if s_elem.text:
                    all_paths.add(s_elem.text)

            for path in self.cmake_config.include_paths:
                keil_path = cmake_to_keil_path(path)
                all_paths.add(keil_path)

            # 清除并重新添加
            include_path_elem.clear()
            for path in sorted(all_paths):
                s_elem = ET.SubElement(include_path_elem, 's')
                s_elem.text = path

            self.result.updated_include_paths = list(all_paths)

            # 更新预处理器定义
            preprocess_elem = uvoptx_root.find('.//Preprocess')
            if preprocess_elem is None:
                optlx_elem = uvoptx_root.find('.//OPTLX')
                if optlx_elem is None:
                    optlx_elem = ET.SubElement(uvoptx_root, 'OPTLX')
                preprocess_elem = ET.SubElement(optlx_elem, 'Preprocess')

            # 合并定义
            all_defines = set()
            for s_elem in preprocess_elem.findall('s'):
                if s_elem.text:
                    all_defines.add(s_elem.text)

            for define in self.cmake_config.compile_definitions:
                all_defines.add(define)

            # 清除并重新添加
            preprocess_elem.clear()
            for define in sorted(all_defines):
                s_elem = ET.SubElement(preprocess_elem, 's')
                s_elem.text = define

            self.result.updated_defines = list(all_defines)

            # 保存 uvoptx
            if not self.config.dry_run:
                ET.indent(tree, space="  ")
                tree.write(self.config.uvoptx_file, encoding='utf-8', xml_declaration=True)

    def _save(self):
        """保存文件"""
        if self.config.dry_run:
            self._log("  - 模拟运行模式，不保存文件")
            return

        # 备份
        if self.config.backup:
            import shutil
            if os.path.exists(self.config.uvprojx_file):
                backup_path = self.config.uvprojx_file + '.bak'
                shutil.copy2(self.config.uvprojx_file, backup_path)
                self.result.backup_files.append(backup_path)
                self._log(f"  - 备份文件：{backup_path}")

            if os.path.exists(self.config.uvoptx_file):
                backup_path = self.config.uvoptx_file + '.bak'
                shutil.copy2(self.config.uvoptx_file, backup_path)
                self.result.backup_files.append(backup_path)
                self._log(f"  - 备份文件：{backup_path}")

        # 保存 uvprojx
        import xml.etree.ElementTree as ET
        tree = ET.ElementTree(self._get_uvprojx_root())
        ET.indent(tree, space="  ")
        tree.write(self.config.uvprojx_file, encoding='utf-8', xml_declaration=True)
        self._log(f"  - 保存文件：{self.config.uvprojx_file}")

    def _get_uvprojx_root(self):
        """获取 uvprojx root (用于保存)"""
        return self._uvprojx_root if hasattr(self, '_uvprojx_root') else None

    def get_report(self) -> str:
        """
        获取转换报告

        Returns:
            转换报告文本
        """
        return "\n".join(self.report_lines)


def main():
    """CLI 入口点"""
    import argparse

    parser = argparse.ArgumentParser(
        description='Keil MDK 工程转换工具 - 从 CMakeLists.txt 转换配置到 Keil 工程'
    )
    parser.add_argument(
        '--cmake-file', '-c',
        default='CMakeLists.txt',
        help='CMakeLists.txt 文件路径 (默认：CMakeLists.txt)'
    )
    parser.add_argument(
        '--uvprojx-file', '-p',
        default='MDK-ARM/RSCF_A.uvprojx',
        help='.uvprojx 文件路径 (默认：MDK-ARM/RSCF_A.uvprojx)'
    )
    parser.add_argument(
        '--uvoptx-file', '-o',
        default='MDK-ARM/RSCF_A.uvoptx',
        help='.uvoptx 文件路径 (默认：MDK-ARM/RSCF_A.uvoptx)'
    )
    parser.add_argument(
        '--output-dir', '-O',
        default='output',
        help='输出目录 (默认：output)'
    )
    parser.add_argument(
        '--backup', '-b',
        action='store_true',
        default=True,
        help='备份原文件 (默认：开启)'
    )
    parser.add_argument(
        '--no-backup',
        action='store_false',
        dest='backup',
        help='不备份原文件'
    )
    parser.add_argument(
        '--dry-run', '-n',
        action='store_true',
        help='模拟运行，不修改文件'
    )
    parser.add_argument(
        '--verbose', '-v',
        action='store_true',
        help='详细输出'
    )

    args = parser.parse_args()

    # 创建转换配置
    config = ConversionConfig(
        cmake_file=args.cmake_file,
        uvprojx_file=args.uvprojx_file,
        uvoptx_file=args.uvoptx_file,
        output_dir=args.output_dir,
        backup=args.backup,
        dry_run=args.dry_run,
    )

    # 执行转换
    converter = KeilProjectConverter(config)
    result = converter.convert()

    # 输出结果
    print("")
    print("===================================")
    print("Keil MDK 工程转换工具 v1.0.0")
    print("===================================")
    print(converter.get_report())
    print("")
    print(result.report())

    # 返回状态码
    return 0 if result.success else 1


if __name__ == '__main__':
    sys.exit(main())
