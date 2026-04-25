# -*- coding: utf-8 -*-
"""
JSON 配置生成器模块

用于将 Keil 配置生成为 JSON 格式，便于查看和调试。
"""

import json
from typing import Dict, Any, Optional
from ..models import (
    CMakeProjectConfig,
    KeilProjectConfig,
    ConversionResult,
    SourceFileType,
)


class JSONGenerator:
    """
    JSON 配置生成器

    将 CMake 和 Keil 配置转换为 JSON 格式
    """

    def __init__(self):
        """初始化 JSON 生成器"""
        pass

    def generate(
        self,
        cmake_config: Optional[CMakeProjectConfig] = None,
        keil_config: Optional[KeilProjectConfig] = None,
        conversion_result: Optional[ConversionResult] = None,
    ) -> Dict[str, Any]:
        """
        生成 JSON 配置

        Args:
            cmake_config: CMake 配置 (可选)
            keil_config: Keil 配置 (可选)
            conversion_result: 转换结果 (可选)

        Returns:
            JSON 字典
        """
        result = {}

        if cmake_config:
            result['cmake'] = self._cmake_to_dict(cmake_config)

        if keil_config:
            result['keil'] = self._keil_to_dict(keil_config)

        if conversion_result:
            result['conversion'] = self._result_to_dict(conversion_result)

        return result

    def _cmake_to_dict(self, config: CMakeProjectConfig) -> Dict[str, Any]:
        """将 CMake 配置转换为字典"""
        return {
            'project_name': config.project_name,
            'cmake_version': config.cmake_version,
            'c_standard': config.c_standard,
            'build_type': config.build_type,
            'sources': [
                {
                    'file_name': s.file_name,
                    'file_path': s.file_path,
                    'file_type': s.file_type.value,
                    'directory': s.directory,
                    'layer': s.layer,
                }
                for s in config.sources
            ],
            'include_paths': config.include_paths,
            'compile_definitions': config.compile_definitions,
            'user_sources': [
                {
                    'file_name': s.file_name,
                    'file_path': s.file_path,
                    'file_type': s.file_type.value,
                    'directory': s.directory,
                    'layer': s.layer,
                }
                for s in config.user_sources
            ],
            'user_include_paths': config.user_include_paths,
        }

    def _keil_to_dict(self, config: KeilProjectConfig) -> Dict[str, Any]:
        """将 Keil 配置转换为字典"""
        return {
            'project_name': config.project_name,
            'device_name': config.device_name,
            'compiler_version': config.compiler_version,
            'groups': [
                {
                    'group_name': g.group_name,
                    'group_index': g.group_index,
                    'files': [
                        {
                            'file_name': f.file_name,
                            'file_path': f.file_path,
                            'file_type': f.file_type,
                        }
                        for f in g.files
                    ]
                }
                for g in config.groups
            ],
            'user_group': {
                'group_name': config.user_group.group_name,
                'files': [
                    {
                        'file_name': f.file_name,
                        'file_path': f.file_path,
                        'file_type': f.file_type,
                    }
                    for f in config.user_group.files
                ]
            } if config.user_group else None,
            'include_paths': config.include_paths,
            'preprocessor_defines': config.preprocessor_defines,
            'target_config': {
                'irom_start': config.target_config.irom_start,
                'irom_size': config.target_config.irom_size,
                'iram_start': config.target_config.iram_start,
                'iram_size': config.target_config.iram_size,
                'fpu_config': config.target_config.fpu_config,
            }
        }

    def _result_to_dict(self, result: ConversionResult) -> Dict[str, Any]:
        """将转换结果转换为字典"""
        return {
            'success': result.success,
            'added_files': result.added_files,
            'removed_files': result.removed_files,
            'updated_include_paths': result.updated_include_paths,
            'updated_defines': result.updated_defines,
            'backup_files': result.backup_files,
            'warnings': result.warnings,
            'errors': result.errors,
        }

    def to_json(self, data: Dict[str, Any], indent: int = 2) -> str:
        """
        将字典转换为 JSON 字符串

        Args:
            data: 数据字典
            indent: 缩进空格数

        Returns:
            JSON 字符串
        """
        return json.dumps(data, indent=indent, ensure_ascii=False)

    def save_to_file(self, data: Dict[str, Any], file_path: str, indent: int = 2):
        """
        保存 JSON 到文件

        Args:
            data: 数据字典
            file_path: 文件路径
            indent: 缩进空格数
        """
        with open(file_path, 'w', encoding='utf-8') as f:
            f.write(self.to_json(data, indent))


# 便捷函数
def generate_json_config(
    cmake_config: Optional[CMakeProjectConfig] = None,
    keil_config: Optional[KeilProjectConfig] = None,
    output_file: Optional[str] = None,
) -> str:
    """
    生成 JSON 配置的便捷函数

    Args:
        cmake_config: CMake 配置 (可选)
        keil_config: Keil 配置 (可选)
        output_file: 输出文件路径 (可选)

    Returns:
        JSON 字符串
    """
    generator = JSONGenerator()
    data = generator.generate(cmake_config=cmake_config, keil_config=keil_config)

    if output_file:
        generator.save_to_file(data, output_file)
        return f"Saved to {output_file}"

    return generator.to_json(data)
