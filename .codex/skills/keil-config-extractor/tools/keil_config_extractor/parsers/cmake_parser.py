# -*- coding: utf-8 -*-
"""
CMakeLists.txt 解析器模块

用于解析 CMake 项目配置文件，提取源文件、包含路径和预处理器定义。
"""

import re
import os
from pathlib import Path
from typing import List, Dict, Optional
from ..models import CMakeProjectConfig, SourceFile, SourceFileType


class CMakeParser:
    """
    CMake 解析器类

    从 CMakeLists.txt 文件中提取项目配置信息，包括：
    - 项目名称和版本
    - 源文件列表
    - 头文件包含路径
    - 预处理器定义
    """

    def __init__(self, cmake_file: str):
        """
        初始化 CMake 解析器

        Args:
            cmake_file: CMakeLists.txt 文件路径
        """
        self.cmake_file = cmake_file
        self.content = ""
        self.config = CMakeProjectConfig()

    def parse(self) -> CMakeProjectConfig:
        """
        解析 CMakeLists.txt 文件

        Returns:
            CMakeProjectConfig 配置对象

        Raises:
            FileNotFoundError: 文件不存在
            ValueError: 文件格式错误
        """
        # 读取文件内容
        if not os.path.exists(self.cmake_file):
            raise FileNotFoundError(f"CMakeLists.txt 文件不存在：{self.cmake_file}")

        with open(self.cmake_file, 'r', encoding='utf-8') as f:
            self.content = f.read()

        # 解析各项配置
        self._parse_project_name()
        self._parse_cmake_version()
        self._parse_c_standard()
        self._parse_target_sources()
        self._parse_include_directories()
        self._parse_compile_definitions()
        self._parse_subdirectories()
        self._extract_user_sources()

        return self.config

    def _parse_project_name(self):
        """解析项目名称"""
        # 匹配 project(...) 或 PROJECT(...)
        pattern = r'(?:project|PROJECT)\s*\(\s*([A-Za-z_][A-Za-z0-9_]*|\$\{[A-Za-z_][A-Za-z0-9_]*\})'
        match = re.search(pattern, self.content)
        if match:
            name = match.group(1)
            # 检查是否是变量引用 ${VAR_NAME}
            if name.startswith('${') and name.endswith('}'):
                var_name = name[2:-1]  # 提取变量名
                # 查找 set(VAR_NAME value) 定义
                set_pattern = rf'set\s*\(\s*{var_name}\s+([A-Za-z_][A-Za-z0-9_]*)'
                set_match = re.search(set_pattern, self.content)
                if set_match:
                    self.config.project_name = set_match.group(1)
            else:
                self.config.project_name = name

    def _parse_cmake_version(self):
        """解析 CMake 最低版本要求"""
        # 匹配 cmake_minimum_required(VERSION x.xx)
        pattern = r'cmake_minimum_required\s*\(\s*VERSION\s+([0-9.]+)'
        match = re.search(pattern, self.content)
        if match:
            self.config.cmake_version = match.group(1)

    def _parse_c_standard(self):
        """解析 C 语言标准"""
        # 匹配 CMAKE_C_STANDARD
        pattern = r'CMAKE_C_STANDARD\s+([0-9]+)'
        match = re.search(pattern, self.content)
        if match:
            self.config.c_standard = match.group(1)

    def _parse_target_sources(self):
        """
        解析 target_sources() 命令

        支持多行格式：
        target_sources(${PROJECT_NAME} PRIVATE
            src/file1.c
            src/file2.c
        )
        """
        # 匹配 target_sources 命令
        pattern = r'target_sources\s*\(\s*\$\{?[A-Za-z_]+\}?\s+(?:PRIVATE|PUBLIC|INTERFACE)\s+(.*?)\)'
        matches = re.findall(pattern, self.content, re.DOTALL)

        for match in matches:
            # 检查是否包含变量引用
            if '${' in match or '$' in match:
                # 处理变量引用的源文件
                self._parse_variable_sources(match)
            else:
                # 直接提取文件列表
                files = self._extract_file_list(match)
                for file_path in files:
                    source_file = self._create_source_file(file_path)
                    if source_file:
                        self.config.sources.append(source_file)

        # 额外处理 file(GLOB_RECURSE ...) 模式的源文件
        self._parse_glob_sources()

    def _parse_variable_sources(self, text: str):
        """
        解析包含变量的源文件列表

        Args:
            text: 包含变量引用的文本
        """
        # 提取变量名 (如 USER_SOURCES)
        var_pattern = r'\$\{?([A-Za-z_][A-Za-z0-9_]*)\}?'
        var_matches = re.findall(var_pattern, text)

        for var_name in var_matches:
            # 如果是已知源文件变量
            if 'SOURCE' in var_name.upper() or 'FILE' in var_name.upper():
                # 尝试从上下文中提取实际文件
                # 查找 set(VAR_NAME ...) 定义
                set_pattern = rf'set\s*\(\s*{var_name}\s+(.*?)\)'
                set_matches = re.findall(set_pattern, self.content, re.DOTALL)
                for set_match in set_matches:
                    # 如果是 file(GLOB_RECURSE ...) 调用
                    if 'file(GLOB' in set_match or 'file (GLOB' in set_match:
                        # 提取 GLOB 模式
                        glob_pattern = r'file\s*\(\s*GLOB(?:_RECURSE)?\s+[A-Za-z_]+\s+(.*?)\)'
                        glob_matches = re.findall(glob_pattern, set_match, re.DOTALL)
                        for glob_match in glob_matches:
                            # 清理路径模式
                            glob_match = glob_match.strip().strip('"').strip("'")
                            # 替换 ${CMAKE_CURRENT_SOURCE_DIR} 为当前目录
                            cmake_dir = os.path.dirname(self.cmake_file)
                            glob_path = glob_match.replace('${CMAKE_CURRENT_SOURCE_DIR}', cmake_dir)
                            # 使用 glob 获取实际文件
                            import glob as glob_module
                            actual_files = glob_module.glob(glob_path)
                            for file_path in actual_files:
                                # 转换为相对路径
                                rel_path = os.path.relpath(file_path, os.path.dirname(cmake_dir))
                                # 规范化路径
                                rel_path = rel_path.replace('\\', '/')
                                source_file = self._create_source_file(rel_path)
                                if source_file:
                                    self.config.sources.append(source_file)

    def _parse_glob_sources(self):
        """
        解析 file(GLOB_RECURSE ...) 命令定义的源文件

        查找所有 file(GLOB_RECURSE ... SOURCES *.c) 模式的定义
        """
        import glob as glob_module

        # 匹配 file(GLOB_RECURSE VAR_NAME pattern)
        pattern = r'file\s*\(\s*GLOB(?:_RECURSE)?\s+([A-Za-z_]+)\s+(.*?)\)'
        matches = re.findall(pattern, self.content, re.DOTALL | re.IGNORECASE)

        cmake_dir = os.path.dirname(os.path.abspath(self.cmake_file))
        project_root = os.path.dirname(cmake_dir)

        for var_name, glob_match in matches:
            # 只处理 *SOURCES* 或 *FILES* 变量
            if 'SOURCE' not in var_name.upper() and 'FILE' not in var_name.upper():
                continue

            # 清理路径模式 - 移除引号和多余内容
            glob_path = glob_match.strip()
            # 处理带引号的路径
            if glob_path.startswith('"'):
                # 处理 "path/*.c" 格式
                end_quote = glob_path.find('"', 1)
                if end_quote > 0:
                    glob_path = glob_path[1:end_quote]
            elif glob_path.startswith("'"):
                # 处理 'path/*.c' 格式
                end_quote = glob_path.find("'", 1)
                if end_quote > 0:
                    glob_path = glob_path[1:end_quote]

            # 替换 ${CMAKE_CURRENT_SOURCE_DIR} 为 cmake_dir
            glob_path = glob_path.replace('${CMAKE_CURRENT_SOURCE_DIR}', cmake_dir)
            # 也处理不带空格的格式
            glob_path = glob_path.replace('$CMAKE_CURRENT_SOURCE_DIR', cmake_dir)

            # 使用 glob 获取实际文件
            try:
                actual_files = glob_module.glob(glob_path)
                for file_path in actual_files:
                    # 转换为相对路径 (相对于项目根目录)
                    rel_path = os.path.relpath(file_path, project_root)
                    # 规范化路径
                    rel_path = rel_path.replace('\\', '/')
                    source_file = self._create_source_file(rel_path)
                    if source_file:
                        self.config.sources.append(source_file)
            except Exception:
                pass  # 忽略 glob 错误

    def _extract_file_list(self, text: str) -> List[str]:
        """
        从文本中提取文件列表

        Args:
            text: 包含文件路径的文本

        Returns:
            文件路径列表
        """
        files = []
        # 按行分割
        lines = text.strip().split('\n')

        for line in lines:
            line = line.strip()
            # 跳过空行和注释
            if not line or line.startswith('#'):
                continue
            # 移除变量引用
            if line.startswith('$'):
                continue
            # 提取文件路径
            file_path = line.strip()
            if file_path:
                files.append(file_path)

        return files

    def _create_source_file(self, file_path: str) -> Optional[SourceFile]:
        """
        从文件路径创建 SourceFile 对象

        Args:
            file_path: 文件路径

        Returns:
            SourceFile 对象，如果不是源文件则返回 None
        """
        # 获取文件名
        file_name = os.path.basename(file_path)
        # 获取扩展名
        _, ext = os.path.splitext(file_name)
        ext = ext.lower().lstrip('.')

        # 判断文件类型
        if ext == 'c':
            file_type = SourceFileType.C_SOURCE
        elif ext in ('cpp', 'cc'):
            file_type = SourceFileType.CPP_SOURCE
        elif ext == 's':
            file_type = SourceFileType.ASM_SOURCE
        elif ext in ('h', 'hpp'):
            file_type = SourceFileType.HEADER
        else:
            return None

        # 获取目录
        directory = os.path.dirname(file_path)

        # 获取层级 (从路径判断)
        layer = self._get_layer_from_path(file_path)

        return SourceFile(
            file_name=file_name,
            file_path=file_path,
            file_type=file_type,
            directory=directory,
            layer=layer
        )

    def _get_layer_from_path(self, file_path: str) -> str:
        """
        从路径中获取层级信息

        Args:
            file_path: 文件路径

        Returns:
            层级名称 (APP/Modules/BSP/Core 等)
        """
        path_lower = file_path.lower().replace('\\', '/')
        if '/user/app/' in path_lower or path_lower.startswith('user/app/'):
            return 'APP'
        elif '/user/modules/' in path_lower or path_lower.startswith('user/modules/'):
            return 'Modules'
        elif '/user/bsp/' in path_lower or path_lower.startswith('user/bsp/'):
            return 'BSP'
        elif '/core/' in path_lower or path_lower.startswith('core/'):
            return 'Core'
        elif '/drivers/' in path_lower or path_lower.startswith('drivers/'):
            return 'Drivers'
        elif '/middlewares/' in path_lower or path_lower.startswith('middlewares/'):
            return 'Middlewares'
        return ''

    def _parse_include_directories(self):
        """
        解析包含路径

        支持 target_include_directories() 和 include_directories()
        """
        # 匹配 target_include_directories
        pattern = r'target_include_directories\s*\(\s*\$\{?[A-Za-z_]+\}?\s+(?:PRIVATE|PUBLIC|INTERFACE)?\s*(.*?)\)'
        matches = re.findall(pattern, self.content, re.DOTALL)

        for match in matches:
            paths = self._extract_path_list(match)
            self.config.include_paths.extend(paths)

        # 去重
        self.config.include_paths = list(set(self.config.include_paths))

    def _extract_path_list(self, text: str) -> List[str]:
        """
        从文本中提取路径列表

        Args:
            text: 包含路径的文本

        Returns:
            路径列表
        """
        paths = []
        lines = text.strip().split('\n')

        for line in lines:
            line = line.strip()
            # 跳过空行和注释
            if not line or line.startswith('#'):
                continue
            # 移除变量引用
            if line.startswith('$'):
                continue
            path = line.strip()
            if path and not path.startswith(')'):
                paths.append(path)

        return paths

    def _parse_compile_definitions(self):
        """
        解析预处理器定义

        支持 target_compile_definitions()
        """
        # 匹配 target_compile_definitions
        pattern = r'target_compile_definitions\s*\(\s*\$\{?[A-Za-z_]+\}?\s+(?:PRIVATE|PUBLIC|INTERFACE)?\s+(.*?)\)'
        match = re.search(pattern, self.content, re.DOTALL)

        if match:
            text = match.group(1)
            lines = text.strip().split('\n')
            for line in lines:
                line = line.strip()
                if not line or line.startswith('#') or line.startswith('$') or line.startswith(')'):
                    continue
                self.config.compile_definitions.append(line)

    def _parse_subdirectories(self):
        """
        解析子目录

        匹配 add_subdirectory()
        """
        pattern = r'add_subdirectory\s*\(\s*([^)]+)\)'
        matches = re.findall(pattern, self.content)

        for match in matches:
            subdir = match.strip()
            if subdir and not subdir.startswith('$'):
                self.config.subdirectories.append(subdir)

    def _extract_user_sources(self):
        """
        提取 USER 目录源文件

        从所有源文件中过滤出 USER 目录下的文件
        """
        for source in self.config.sources:
            if self._is_user_source(source.file_path):
                self.config.user_sources.append(source)

    def _is_user_source(self, file_path: str) -> bool:
        """
        判断是否为 USER 目录源文件

        Args:
            file_path: 文件路径

        Returns:
            True 表示是 USER 目录源文件
        """
        path_lower = file_path.lower().replace('\\', '/')
        return path_lower.startswith('user/') or '/user/' in path_lower

    def extract_user_sources(self) -> List[SourceFile]:
        """
        获取 USER 目录源文件列表

        Returns:
            USER 源文件列表
        """
        return self.config.user_sources

    def extract_include_paths(self) -> List[str]:
        """
        获取包含路径列表

        Returns:
            包含路径列表
        """
        return self.config.include_paths

    def extract_compile_definitions(self) -> List[str]:
        """
        获取预处理器定义列表

        Returns:
            预处理器定义列表
        """
        return self.config.compile_definitions


# 便捷函数
def parse_cmake_file(cmake_file: str) -> CMakeProjectConfig:
    """
    解析 CMakeLists.txt 文件的便捷函数

    Args:
        cmake_file: CMakeLists.txt 文件路径

    Returns:
        CMakeProjectConfig 配置对象
    """
    parser = CMakeParser(cmake_file)
    return parser.parse()
