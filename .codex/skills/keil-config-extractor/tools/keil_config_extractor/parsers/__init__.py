# parsers
"""
解析器模块

包含各种配置文件解析器：
- CMakeParser: CMakeLists.txt 解析
- UVProjxParser: Keil .uvprojx 文件解析
- UVOptxParser: Keil .uvoptx 文件解析
"""

from .cmake_parser import CMakeParser, parse_cmake_file
from .uvprojx_parser import UVProjxParser, parse_uvprojx_file
from .uvoptx_parser import UVOptxParser, parse_uvoptx_file

__all__ = [
    "CMakeParser",
    "UVProjxParser",
    "UVOptxParser",
    "parse_cmake_file",
    "parse_uvprojx_file",
    "parse_uvoptx_file",
]
