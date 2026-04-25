# -*- coding: utf-8 -*-
"""
路径转换工具模块

提供 CMake 路径和 Keil 路径之间的转换功能。
"""

import os
from pathlib import Path
from typing import List


def cmake_to_keil_path(cmake_path: str, base_dir: str = "MDK-ARM") -> str:
    """
    将 CMake 路径转换为 Keil 路径格式

    CMake 路径是相对于项目根目录的，使用正斜杠 (/)
    Keil 路径是相对于 MDK-ARM 目录的，使用反斜杠 (\\)

    Args:
        cmake_path: CMake 路径 (相对于项目根目录)
        base_dir: Keil 工程目录名 (默认为 MDK-ARM)

    Returns:
        Keil 路径格式 (相对于 MDK-ARM 目录)

    Example:
        >>> cmake_to_keil_path("USER/APP/main.c")
        '..\\USER\\APP\\main.c'
        >>> cmake_to_keil_path("Core/Src/gpio.c")
        '..\\Core\\Src\\gpio.c'
    """
    # 移除可能存在的前导 ./
    cmake_path = cmake_path.lstrip('./')

    # 将正斜杠转换为反斜杠
    keil_path = cmake_path.replace('/', os.sep)

    # 添加 ..\ 前缀 (因为 MDK-ARM 是子目录)
    keil_path = ".." + os.sep + keil_path

    return keil_path


def keil_to_cmake_path(keil_path: str, base_dir: str = "MDK-ARM") -> str:
    """
    将 Keil 路径转换为 CMake 路径格式

    Args:
        keil_path: Keil 路径 (相对于 MDK-ARM 目录)
        base_dir: Keil 工程目录名 (默认为 MDK-ARM)

    Returns:
        CMake 路径格式 (相对于项目根目录，使用正斜杠)

    Example:
        >>> keil_to_cmake_path("..\\USER\\APP\\main.c")
        'USER/APP/main.c'
        >>> keil_to_cmake_path("../Core/Src/gpio.c")
        'Core/Src/gpio.c'
    """
    # 移除 ..\ 或 ../ 前缀
    path = keil_path
    if path.startswith('..' + os.sep):
        path = path[3:]
    elif path.startswith('../'):
        path = path[3:]

    # 将反斜杠转换为正斜杠
    cmake_path = path.replace(os.sep, '/')

    return cmake_path


def normalize_path(path: str) -> str:
    """
    规范化路径格式

    Args:
        path: 输入路径

    Returns:
        规范化后的路径 (使用正斜杠，无前导 ./)
    """
    # 将反斜杠转换为正斜杠
    normalized = path.replace(os.sep, '/')

    # 移除前导 ./
    normalized = normalized.lstrip('./')

    return normalized


def normalize_paths(paths: List[str]) -> List[str]:
    """
    批量规范化路径列表

    Args:
        paths: 路径列表

    Returns:
        规范化后的路径列表
    """
    return [normalize_path(p) for p in paths]


def get_relative_path(file_path: str, base_path: str) -> str:
    """
    获取相对于基准路径的相对路径

    Args:
        file_path: 文件路径
        base_path: 基准路径

    Returns:
        相对路径
    """
    # 使用 pathlib 计算相对路径
    try:
        file = Path(file_path)
        base = Path(base_path)
        return str(file.relative_to(base))
    except ValueError:
        # 如果无法计算相对路径，返回原路径
        return file_path


def is_user_file(file_path: str) -> bool:
    """
    判断文件是否为 USER 目录文件

    Args:
        file_path: 文件路径

    Returns:
        True 表示是 USER 目录文件
    """
    normalized = normalize_path(file_path).lower()
    return normalized.startswith('user/') or '/user/' in normalized


def filter_user_files(file_paths: List[str]) -> List[str]:
    """
    从文件列表中过滤出 USER 目录文件

    Args:
        file_paths: 文件路径列表

    Returns:
        USER 目录文件列表
    """
    return [p for p in file_paths if is_user_file(p)]


def get_file_extension(file_path: str) -> str:
    """
    获取文件扩展名 (小写，不带点)

    Args:
        file_path: 文件路径

    Returns:
        文件扩展名
    """
    _, ext = os.path.splitext(file_path)
    return ext.lower().lstrip('.')


def is_source_file(file_path: str) -> bool:
    """
    判断是否为源文件 (.c, .cpp, .cc, .s)

    Args:
        file_path: 文件路径

    Returns:
        True 表示是源文件
    """
    ext = get_file_extension(file_path)
    return ext in ('c', 'cpp', 'cc', 's', 'S')


def is_header_file(file_path: str) -> bool:
    """
    判断是否为头文件 (.h, .hpp)

    Args:
        file_path: 文件路径

    Returns:
        True 表示是头文件
    """
    ext = get_file_extension(file_path)
    return ext in ('h', 'hpp', 'hh', 'hxx')


def get_layer_from_path(file_path: str) -> str:
    """
    从路径中获取层级信息

    Args:
        file_path: 文件路径

    Returns:
        层级名称 (APP/Modules/BSP/Core 等)
    """
    normalized = normalize_path(file_path).lower()

    if normalized.startswith('user/app/') or '/user/app/' in normalized:
        return 'APP'
    elif normalized.startswith('user/modules/') or '/user/modules/' in normalized:
        return 'Modules'
    elif normalized.startswith('user/bsp/') or '/user/bsp/' in normalized:
        return 'BSP'
    elif normalized.startswith('core/') or '/core/' in normalized:
        return 'Core'
    elif normalized.startswith('drivers/') or '/drivers/' in normalized:
        return 'Drivers'
    elif normalized.startswith('middlewares/') or '/middlewares/' in normalized:
        return 'Middlewares'

    return ''


def get_directory_from_path(file_path: str) -> str:
    """
    从路径中获取目录

    Args:
        file_path: 文件路径

    Returns:
        目录路径
    """
    return os.path.dirname(file_path)
