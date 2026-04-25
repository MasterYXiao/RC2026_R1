# keil_config_extractor
"""
Keil MDK 工程配置提取器

从 CMakeLists.txt 提取配置并转换到 Keil MDK 工程。
支持解析 .uvprojx 和 .uvoptx 文件，自动添加源文件到 USER 组。
"""

__version__ = "1.0.0"
__author__ = "NCU_Roboteam"

from .parsers.cmake_parser import CMakeParser
from .parsers.uvprojx_parser import UVProjxParser
from .parsers.uvoptx_parser import UVOptxParser
from .generators.keil_project_modifier import KeilProjectModifier
from .models import (
    CMakeProjectConfig,
    SourceFile,
    SourceFileType,
    KeilProjectConfig,
    KeilGroup,
    KeilFile,
    ConversionResult,
    ConversionConfig,
)

__all__ = [
    "CMakeParser",
    "UVProjxParser",
    "UVOptxParser",
    "KeilProjectModifier",
    "CMakeProjectConfig",
    "SourceFile",
    "SourceFileType",
    "KeilProjectConfig",
    "KeilGroup",
    "KeilFile",
    "ConversionResult",
    "ConversionConfig",
]
