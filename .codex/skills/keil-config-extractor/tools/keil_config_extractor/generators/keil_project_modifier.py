# -*- coding: utf-8 -*-
"""
Keil 工程修改器模块

用于修改 Keil .uvprojx 和 .uvoptx 文件，添加源文件、更新包含路径和预处理器定义。
"""

import xml.etree.ElementTree as ET
import os
import shutil
from typing import List, Dict, Optional
from ..models import (
    KeilProjectConfig,
    KeilGroup,
    KeilFile,
    SourceFile,
    ConversionResult,
    ConversionConfig,
)
from ..utils.path_converter import cmake_to_keil_path


class KeilProjectModifier:
    """
    Keil 工程修改器

    提供以下功能：
    - 加载和解析 Keil 工程文件
    - 添加源文件到指定组
    - 更新包含路径
    - 更新预处理器定义
    - 备份和保存文件
    """

    def __init__(self):
        """初始化 Keil 工程修改器"""
        self.uvprojx_root: Optional[ET.Element] = None
        self.uvoptx_root: Optional[ET.Element] = None
        self.uvprojx_file: str = ""
        self.uvoptx_file: str = ""
        self.config: Optional[KeilProjectConfig] = None
        self.result = ConversionResult()

    def load_project(self, uvprojx_file: str, uvoptx_file: Optional[str] = None) -> KeilProjectConfig:
        """
        加载 Keil 工程文件

        Args:
            uvprojx_file: .uvprojx 文件路径
            uvoptx_file: .uvoptx 文件路径 (可选)

        Returns:
            KeilProjectConfig 配置对象

        Raises:
            FileNotFoundError: 文件不存在
            ET.ParseError: XML 格式错误
        """
        self.uvprojx_file = uvprojx_file
        if uvoptx_file:
            self.uvoptx_file = uvoptx_file

        # 加载 uvprojx
        if not os.path.exists(uvprojx_file):
            raise FileNotFoundError(f".uvprojx 文件不存在：{uvprojx_file}")

        tree = ET.parse(uvprojx_file)
        self.uvprojx_root = tree.getroot()

        # 解析配置
        self.config = self._parse_config_from_xml()

        # 加载 uvoptx (如果提供)
        if uvoptx_file and os.path.exists(uvoptx_file):
            tree = ET.parse(uvoptx_file)
            self.uvoptx_root = tree.getroot()
            self._parse_uvoptx_config()

        return self.config

    def _parse_config_from_xml(self) -> KeilProjectConfig:
        """从 uvprojx XML 解析配置"""
        config = KeilProjectConfig()

        # 获取项目名称
        target_elem = self.uvprojx_root.find('.//Target')
        if target_elem is not None:
            name_elem = target_elem.find('TargetName')
            if name_elem is not None and name_elem.text:
                config.project_name = name_elem.text

        # 解析文件组
        groups_elem = self.uvprojx_root.find('.//Groups')
        if groups_elem is not None:
            for i, group_elem in enumerate(groups_elem.findall('Group')):
                group = self._parse_group_from_xml(group_elem, i)
                if group:
                    config.groups.append(group)
                    if group.group_name.upper() == 'USER':
                        config.user_group = group

        return config

    def _parse_group_from_xml(self, group_elem: ET.Element, index: int) -> Optional[KeilGroup]:
        """从 XML 解析文件组"""
        name_elem = group_elem.find('GroupName')
        if name_elem is None or not name_elem.text:
            return None

        group_name = name_elem.text
        files = []

        files_elem = group_elem.find('Files')
        if files_elem is not None:
            for file_elem in files_elem.findall('File'):
                file = self._parse_file_from_xml(file_elem, group_name)
                if file:
                    files.append(file)

        return KeilGroup(group_name=group_name, files=files, group_index=index)

    def _parse_file_from_xml(self, file_elem: ET.Element, group_name: str) -> Optional[KeilFile]:
        """从 XML 解析文件节点"""
        name_elem = file_elem.find('FileName')
        path_elem = file_elem.find('FilePath')
        type_elem = file_elem.find('FileType')

        if name_elem is None or not name_elem.text:
            return None

        file_name = name_elem.text
        file_path = path_elem.text if path_elem is not None else file_name
        file_type = 1
        if type_elem is not None and type_elem.text:
            try:
                file_type = int(type_elem.text)
            except ValueError:
                pass

        return KeilFile(file_name=file_name, file_path=file_path, file_type=file_type, group_name=group_name)

    def _parse_uvoptx_config(self):
        """从 uvoptx XML 解析配置"""
        if self.uvoptx_root is None or self.config is None:
            return

        # 解析包含路径
        include_path_elem = self.uvoptx_root.find('.//IncludePath')
        if include_path_elem is not None:
            for s_elem in include_path_elem.findall('s'):
                if s_elem.text:
                    self.config.include_paths.append(s_elem.text.strip())

        # 解析预处理器定义
        preprocess_elem = self.uvoptx_root.find('.//Preprocess')
        if preprocess_elem is not None:
            for s_elem in preprocess_elem.findall('s'):
                if s_elem.text:
                    self.config.preprocessor_defines.append(s_elem.text.strip())

    def find_user_group(self) -> Optional[KeilGroup]:
        """
        查找 USER 组

        Returns:
            USER 组对象，未找到返回 None
        """
        if self.config is None:
            return None
        return self.config.user_group

    def add_sources_to_group(
        self,
        sources: List[SourceFile],
        group_name: str = "USER"
    ) -> ConversionResult:
        """
        添加源文件到指定组

        Args:
            sources: 源文件列表
            group_name: 目标组名

        Returns:
            ConversionResult 转换结果
        """
        self.result = ConversionResult()

        if self.uvprojx_root is None or self.config is None:
            self.result.errors.append("工程未加载")
            return self.result

        # 查找或创建目标组
        target_group = self._find_or_create_group(group_name)
        if target_group is None:
            self.result.errors.append(f"无法找到或创建组：{group_name}")
            return self.result

        # 获取现有文件路径 (用于去重)
        existing_paths = set()
        files_elem = target_group.find('Files')
        if files_elem is not None:
            for file_elem in files_elem.findall('File'):
                path_elem = file_elem.find('FilePath')
                if path_elem is not None and path_elem.text:
                    existing_paths.add(path_elem.text)

        # 添加新文件
        for source in sources:
            keil_path = cmake_to_keil_path(source.file_path)

            # 检查是否已存在
            if keil_path in existing_paths:
                continue

            # 创建新的 File 节点
            file_elem = self._create_file_element(
                file_name=source.file_name,
                file_path=keil_path,
                file_type=source.to_keil_file_type()
            )

            # 添加到 Files 节点
            # 如果 Files 节点不存在，创建一个
            if files_elem is None:
                files_elem = ET.SubElement(target_group, 'Files')

            files_elem.append(file_elem)
            self.result.added_files.append(keil_path)
            existing_paths.add(keil_path)

        return self.result

    def _find_or_create_group(self, group_name: str) -> Optional[ET.Element]:
        """查找或创建指定组"""
        groups_elem = self.uvprojx_root.find('.//Groups')
        if groups_elem is None:
            return None

        # 查找现有组
        for group_elem in groups_elem.findall('Group'):
            name_elem = group_elem.find('GroupName')
            if name_elem is not None and name_elem.text.upper() == group_name.upper():
                return group_elem

        # 创建新组 (如果需要)
        new_group = ET.SubElement(groups_elem, 'Group')
        name_elem = ET.SubElement(new_group, 'GroupName')
        name_elem.text = group_name
        files_elem = ET.SubElement(new_group, 'Files')

        return new_group

    def _create_file_element(
        self,
        file_name: str,
        file_path: str,
        file_type: int = 1
    ) -> ET.Element:
        """创建 File XML 元素"""
        file_elem = ET.Element('File')

        # 添加子节点
        name_elem = ET.SubElement(file_elem, 'FileName')
        name_elem.text = file_name

        path_elem = ET.SubElement(file_elem, 'FilePath')
        path_elem.text = file_path

        type_elem = ET.SubElement(file_elem, 'FileType')
        type_elem.text = str(file_type)

        return file_elem

    def update_include_paths(self, include_paths: List[str]) -> ConversionResult:
        """
        更新包含路径

        Args:
            include_paths: 新的包含路径列表

        Returns:
            ConversionResult 转换结果
        """
        self.result = ConversionResult()

        if self.uvoptx_root is None:
            self.result.errors.append(".uvoptx 文件未加载")
            return self.result

        # 查找或创建 IncludePath 节点
        include_path_elem = self.uvoptx_root.find('.//IncludePath')
        if include_path_elem is None:
            # 创建 IncludePath 节点
            optlx_elem = self.uvoptx_root.find('.//OPTLX')
            if optlx_elem is None:
                optlx_elem = ET.SubElement(self.uvoptx_root, 'OPTLX')
            include_path_elem = ET.SubElement(optlx_elem, 'IncludePath')

        # 清除现有路径
        include_path_elem.clear()

        # 添加新路径
        for path in include_paths:
            s_elem = ET.SubElement(include_path_elem, 's')
            s_elem.text = path

        self.result.updated_include_paths = include_paths

        return self.result

    def update_preprocessor_defines(self, defines: List[str]) -> ConversionResult:
        """
        更新预处理器定义

        Args:
            defines: 新的预处理器定义列表

        Returns:
            ConversionResult 转换结果
        """
        self.result = ConversionResult()

        if self.uvoptx_root is None:
            self.result.errors.append(".uvoptx 文件未加载")
            return self.result

        # 查找或创建 Preprocess 节点
        preprocess_elem = self.uvoptx_root.find('.//Preprocess')
        if preprocess_elem is None:
            # 创建 Preprocess 节点
            optlx_elem = self.uvoptx_root.find('.//OPTLX')
            if optlx_elem is None:
                optlx_elem = ET.SubElement(self.uvoptx_root, 'OPTLX')
            preprocess_elem = ET.SubElement(optlx_elem, 'Preprocess')

        # 清除现有定义
        preprocess_elem.clear()

        # 添加新定义
        for define in defines:
            s_elem = ET.SubElement(preprocess_elem, 's')
            s_elem.text = define

        self.result.updated_defines = defines

        return self.result

    def save_project(
        self,
        uvprojx_file: Optional[str] = None,
        uvoptx_file: Optional[str] = None,
        backup: bool = True
    ) -> List[str]:
        """
        保存工程文件

        Args:
            uvprojx_file: 输出文件路径 (默认为加载时的路径)
            uvoptx_file: 输出文件路径 (默认为加载时的路径)
            backup: 是否备份原文件

        Returns:
            备份文件列表
        """
        backup_files = []
        output_file = uvprojx_file or self.uvprojx_file
        output_optx_file = uvoptx_file or self.uvoptx_file

        # 备份原文件
        if backup:
            if os.path.exists(output_file):
                backup_path = output_file + '.bak'
                shutil.copy2(output_file, backup_path)
                backup_files.append(backup_path)

            if output_optx_file and os.path.exists(output_optx_file):
                backup_path = output_optx_file + '.bak'
                shutil.copy2(output_optx_file, backup_path)
                backup_files.append(backup_path)

        self.result.backup_files = backup_files

        # 保存 uvprojx
        if self.uvprojx_root is not None:
            self._write_xml(output_file, self.uvprojx_root)

        # 保存 uvoptx
        if self.uvoptx_root is not None and output_optx_file:
            self._write_xml(output_optx_file, self.uvoptx_root)

        return backup_files

    def _write_xml(self, file_path: str, root: ET.Element):
        """写入 XML 文件"""
        # 设置 XML 声明
        tree = ET.ElementTree(root)
        ET.indent(tree, space="  ")  # Python 3.9+

        # 写入文件
        tree.write(file_path, encoding='utf-8', xml_declaration=True)


# 便捷函数
def modify_keil_project(
    uvprojx_file: str,
    sources: List[SourceFile],
    include_paths: Optional[List[str]] = None,
    defines: Optional[List[str]] = None,
    backup: bool = True
) -> ConversionResult:
    """
    修改 Keil 工程的便捷函数

    Args:
        uvprojx_file: .uvprojx 文件路径
        sources: 源文件列表
        include_paths: 包含路径列表 (可选)
        defines: 预处理器定义列表 (可选)
        backup: 是否备份原文件

    Returns:
        ConversionResult 转换结果
    """
    modifier = KeilProjectModifier()
    modifier.load_project(uvprojx_file)
    modifier.add_sources_to_group(sources)

    if include_paths:
        modifier.update_include_paths(include_paths)

    if defines:
        modifier.update_preprocessor_defines(defines)

    modifier.save_project(backup=backup)

    return modifier.result
