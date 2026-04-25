# -*- coding: utf-8 -*-
"""
数据模型模块

定义 Keil MDK 工程转换工具使用的所有数据结构。
包含 CMake 配置、Keil 工程配置、转换结果等数据类。
"""

from dataclasses import dataclass, field
from enum import Enum
from typing import List, Optional, Dict, Any
from datetime import datetime


class SourceFileType(Enum):
    """源文件类型枚举"""
    C_SOURCE = "c"           # C 源文件 (.c)
    CPP_SOURCE = "cpp"       # C++ 源文件 (.cpp)
    ASM_SOURCE = "s"         # 汇编源文件 (.s)
    HEADER = "h"             # 头文件 (.h/.hpp)


# CMake 到 Keil 文件类型映射
CMAKE_TO_KEIL_FILETYPE_MAP = {
    SourceFileType.C_SOURCE: 1,    # 1 = C 源文件
    SourceFileType.CPP_SOURCE: 2,  # 2 = C++ 源文件
    SourceFileType.ASM_SOURCE: 5,  # 5 = 汇编源文件
}


@dataclass
class SourceFile:
    """
    源文件信息数据类

    Attributes:
        file_name: 文件名 (含扩展名)
        file_path: 相对项目根目录的路径
        file_type: 文件类型 (C/C++/ASM)
        directory: 所属目录 (APP/Modules/BSP)
        layer: 所属层级 (APP/Modules/BSP)
    """
    file_name: str
    file_path: str
    file_type: SourceFileType
    directory: str = ""
    layer: str = ""

    def to_keil_file_type(self) -> int:
        """转换为 Keil 文件类型代码"""
        return CMAKE_TO_KEIL_FILETYPE_MAP.get(self.file_type, 1)


@dataclass
class CMakeProjectConfig:
    """
    CMake 项目配置数据类

    Attributes:
        project_name: 项目名称
        cmake_version: CMake 最低版本要求
        c_standard: C 语言标准
        build_type: 构建类型 (Debug/Release)
        sources: 源文件列表
        include_paths: 头文件包含路径
        compile_definitions: 编译定义 (预处理器宏)
        subdirectories: 子目录列表
        user_sources: USER 目录源文件 (子集)
        user_include_paths: USER 目录包含路径 (子集)
    """
    project_name: str = ""
    cmake_version: str = ""
    c_standard: str = "11"
    build_type: str = "Debug"
    sources: List[SourceFile] = field(default_factory=list)
    include_paths: List[str] = field(default_factory=list)
    compile_definitions: List[str] = field(default_factory=list)
    subdirectories: List[str] = field(default_factory=list)
    user_sources: List[SourceFile] = field(default_factory=list)
    user_include_paths: List[str] = field(default_factory=list)

    def validate(self) -> List[str]:
        """
        验证 CMake 配置

        Returns:
            错误信息列表，空列表表示验证通过
        """
        errors = []

        if not self.project_name:
            errors.append("项目名称不能为空")

        if not self.sources:
            errors.append("没有源文件")

        if not self.user_sources:
            errors.append("没有找到 USER 目录源文件")

        return errors


@dataclass
class KeilFile:
    """
    Keil 工程文件数据类

    Attributes:
        file_name: 文件名
        file_path: 相对路径 (Keil 格式)
        file_type: 文件类型代码 (1=C, 2=C++, 5=ASM)
        group_name: 所属组名
    """
    file_name: str
    file_path: str
    file_type: int
    group_name: str = ""


@dataclass
class KeilGroup:
    """
    Keil 文件组数据类

    Attributes:
        group_name: 组名 (如 USER, Core, BSP 等)
        files: 组内文件列表
        group_index: 组索引 (在 Groups 中的位置)
    """
    group_name: str
    files: List[KeilFile] = field(default_factory=list)
    group_index: int = 0


@dataclass
class TargetConfig:
    """
    Target 配置数据类

    Attributes:
        irom_start: Flash 起始地址
        irom_size: Flash 大小
        iram_start: RAM 起始地址
        iram_size: RAM 大小
        iram2_start: IRAM2/CCM RAM 起始地址
        iram2_size: IRAM2/CCM RAM 大小
        fpu_config: FPU 配置
    """
    irom_start: str = "0x08000000"
    irom_size: str = "0x100000"
    iram_start: str = "0x20000000"
    iram_size: str = "0x80000"
    iram2_start: str = ""
    iram2_size: str = ""
    fpu_config: str = "1"


@dataclass
class KeilProjectConfig:
    """
    Keil 工程配置数据类

    Attributes:
        project_name: 项目名称
        device_name: 设备型号
        compiler_version: 编译器版本
        groups: 文件组列表
        user_group: USER 组引用
        include_paths: 包含路径 (.uvoptx)
        preprocessor_defines: 预处理器定义 (.uvoptx)
        target_config: Target 配置

        # 设备信息
        vendor: str = ""  # 供应商
        pack_id: str = ""  # Pack ID
        pack_url: str = ""  # Pack URL
        svd_file: str = ""  # SVD 文件路径

        # 输出配置
        output_directory: str = ""  # 输出目录
        output_name: str = ""  # 输出文件名
        create_hex_file: bool = False  # 是否生成 Hex 文件
        debug_information: bool = False  # 是否包含调试信息
        browse_information: bool = False  # 是否生成浏览信息

        # 编译器配置
        optimization_level: int = 0  # 优化级别
        warning_level: int = 0  # 警告级别
        use_c99: bool = False  # 是否使用 C99
        language_standard: int = 0  # 语言标准
        short_enums: bool = False  # 是否使用短枚举
        short_wchar: bool = False  # 是否使用短宽字符
        misc_controls: str = ""  # 其他控制选项
        compiler_include_paths: List[str] = field(default_factory=list)  # 编译器包含路径
        compiler_defines: List[str] = field(default_factory=list)  # 编译器预处理器定义

        # 汇编器配置
        assembler_include_paths: List[str] = field(default_factory=list)  # 汇编器包含路径

        # 链接器配置
        scatter_file: str = ""  # 分散加载文件
        include_libs: str = ""  # 包含的库
        include_libs_path: str = ""  # 库路径
        linker_misc: str = ""  # 链接器其他选项

        # 构建事件
        before_compile: Dict[str, Any] = field(default_factory=dict)  # 编译前事件
        before_make: Dict[str, Any] = field(default_factory=dict)  # 构建前事件
        after_make: Dict[str, Any] = field(default_factory=dict)  # 构建后事件
    """
    project_name: str = ""
    device_name: str = ""
    compiler_version: str = ""
    groups: List[KeilGroup] = field(default_factory=list)
    user_group: Optional[KeilGroup] = None
    include_paths: List[str] = field(default_factory=list)
    preprocessor_defines: List[str] = field(default_factory=list)
    target_config: TargetConfig = field(default_factory=TargetConfig)

    # 设备信息
    vendor: str = ""
    pack_id: str = ""
    pack_url: str = ""
    svd_file: str = ""

    # 输出配置
    output_directory: str = ""
    output_name: str = ""
    create_hex_file: bool = False
    debug_information: bool = False
    browse_information: bool = False

    # 编译器配置
    optimization_level: int = 0
    warning_level: int = 0
    use_c99: bool = False
    language_standard: int = 0
    short_enums: bool = False
    short_wchar: bool = False
    misc_controls: str = ""
    compiler_include_paths: List[str] = field(default_factory=list)
    compiler_defines: List[str] = field(default_factory=list)

    # 汇编器配置
    assembler_include_paths: List[str] = field(default_factory=list)

    # 链接器配置
    scatter_file: str = ""
    include_libs: str = ""
    include_libs_path: str = ""
    linker_misc: str = ""

    # 构建事件
    before_compile: Dict[str, Any] = field(default_factory=dict)
    before_make: Dict[str, Any] = field(default_factory=dict)
    after_make: Dict[str, Any] = field(default_factory=dict)

    def validate(self) -> List[str]:
        """
        验证 Keil 配置

        Returns:
            错误信息列表，空列表表示验证通过
        """
        errors = []

        if not self.project_name:
            errors.append("项目名称不能为空")

        if not self.user_group:
            errors.append("没有找到 USER 组")

        return errors


@dataclass
class ConversionResult:
    """
    转换结果数据类

    Attributes:
        success: 是否成功
        added_files: 添加的文件列表
        removed_files: 删除的文件列表
        updated_include_paths: 更新的包含路径
        updated_defines: 更新的预处理器定义
        backup_files: 备份文件列表
        warnings: 警告信息
        errors: 错误信息
    """
    success: bool = False
    added_files: List[str] = field(default_factory=list)
    removed_files: List[str] = field(default_factory=list)
    updated_include_paths: List[str] = field(default_factory=list)
    updated_defines: List[str] = field(default_factory=list)
    backup_files: List[str] = field(default_factory=list)
    warnings: List[str] = field(default_factory=list)
    errors: List[str] = field(default_factory=list)

    def report(self) -> str:
        """
        生成转换报告

        Returns:
            格式化的转换报告文本
        """
        lines = [
            "===================================",
            "Keil MDK 工程转换报告",
            "===================================",
            f"转换时间：{datetime.now().strftime('%Y-%m-%d %H:%M:%S')}",
            "",
            "【转换状态】",
            f"状态：{'成功' if self.success else '失败'}",
            "",
            "【源文件统计】",
            f"- 添加文件数：{len(self.added_files)}",
            f"- 删除文件数：{len(self.removed_files)}",
            "",
            "【配置更新】",
            f"- 更新包含路径数：{len(self.updated_include_paths)}",
            f"- 更新预处理器定义数：{len(self.updated_defines)}",
            "",
            "【备份文件】",
        ]

        if self.backup_files:
            for f in self.backup_files:
                lines.append(f"- {f}")
        else:
            lines.append("- 无")

        if self.warnings:
            lines.append("")
            lines.append("【警告】")
            for w in self.warnings:
                lines.append(f"- {w}")

        if self.errors:
            lines.append("")
            lines.append("【错误】")
            for e in self.errors:
                lines.append(f"- {e}")

        lines.append("===================================")

        return "\n".join(lines)


@dataclass
class ConversionConfig:
    """
    转换配置数据类

    Attributes:
        cmake_file: CMakeLists.txt 路径
        uvprojx_file: .uvprojx 文件路径
        uvoptx_file: .uvoptx 文件路径
        output_dir: 输出目录
        backup: 是否备份原文件
        dry_run: 是否仅模拟运行
        user_group_only: 是否仅修改 USER 组
    """
    cmake_file: str = "CMakeLists.txt"
    uvprojx_file: str = "MDK-ARM/RSCF_A.uvprojx"
    uvoptx_file: str = "MDK-ARM/RSCF_A.uvoptx"
    output_dir: str = "output"
    backup: bool = True
    dry_run: bool = False
    user_group_only: bool = True
