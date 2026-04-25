# -*- coding: utf-8 -*-
"""
Keil .uvprojx 文件解析器模块

用于解析 Keil MDK-ARM 工程文件，提取项目结构、文件组和文件列表。
"""

import xml.etree.ElementTree as ET
from typing import List, Dict, Optional, Any
from ..models import KeilProjectConfig, KeilGroup, KeilFile, TargetConfig


class UVProjxParser:
    """
    Keil .uvprojx 文件解析器

    解析 Keil 工程文件，提取：
    - 项目名称
    - 设备型号
    - 文件组结构
    - 文件列表
    - Target 配置
    """

    # XML 命名空间 (uvprojx 通常没有命名空间)
    NAMESPACE = ''

    def __init__(self, uvprojx_file: str):
        """
        初始化 uvprojx 解析器

        Args:
            uvprojx_file: .uvprojx 文件路径
        """
        self.uvprojx_file = uvprojx_file
        self.root: Optional[ET.Element] = None
        self.config = KeilProjectConfig()

    def parse(self) -> KeilProjectConfig:
        """
        解析 .uvprojx 文件

        Returns:
            KeilProjectConfig 配置对象

        Raises:
            FileNotFoundError: 文件不存在
            ET.ParseError: XML 格式错误
        """
        import os
        if not os.path.exists(self.uvprojx_file):
            raise FileNotFoundError(f".uvprojx 文件不存在：{self.uvprojx_file}")

        # 解析 XML
        tree = ET.parse(self.uvprojx_file)
        self.root = tree.getroot()

        # 解析各项配置
        self._parse_project_name()
        self._parse_device_info()
        self._parse_compiler_version()
        self._parse_groups()
        self._find_user_group()
        self._parse_target_config()

        # 解析 TargetCommonOption 中的配置
        target_common = self.root.find('.//TargetCommonOption')
        if target_common is not None:
            self._extract_device_info(target_common)
            self._extract_output_config(target_common)
            self._extract_build_events(target_common)

        # 解析编译器、汇编器、链接器配置
        target_arm_ads = self.root.find('.//TargetArmAds')
        if target_arm_ads is not None:
            self._extract_compiler_config(target_arm_ads)
            self._extract_assembler_config(target_arm_ads)
            self._extract_linker_config(target_arm_ads)

        return self.config

    def _parse_project_name(self):
        """解析项目名称"""
        # 从 Target 名称获取
        target = self.root.find('.//Target')
        if target is not None:
            tn = target.find('TargetName')
            if tn is not None and tn.text:
                self.config.project_name = tn.text

    def _parse_device_info(self):
        """解析设备信息"""
        # 查找 Device 节点
        device = self.root.find('.//Device')
        if device is not None and device.text:
            self.config.device_name = device.text

    def _parse_compiler_version(self):
        """解析编译器版本"""
        # 查找 ARM 编译器配置
        armcc = self.root.find('.//pArmCC')
        if armcc is not None:
            # 获取编译器版本信息
            if armcc.text:
                self.config.compiler_version = armcc.text
            else:
                self.config.compiler_version = "Arm Compiler 6"
        else:
            self.config.compiler_version = "Unknown"

    def _parse_groups(self):
        """
        解析文件组结构

        解析 //Groups/Group 结构，提取所有组及其文件
        """
        groups_element = self.root.find('.//Groups')
        if groups_element is None:
            return

        group_index = 0
        for group_elem in groups_element.findall('Group'):
            group = self._parse_group(group_elem, group_index)
            if group:
                self.config.groups.append(group)
                group_index += 1

    def _parse_group(self, group_elem: ET.Element, index: int) -> Optional[KeilGroup]:
        """
        解析单个文件组

        Args:
            group_elem: Group XML 元素
            index: 组索引

        Returns:
            KeilGroup 对象
        """
        # 获取组名
        group_name_elem = group_elem.find('GroupName')
        if group_name_elem is None or not group_name_elem.text:
            return None

        group_name = group_name_elem.text

        # 获取文件列表
        files = []
        files_elem = group_elem.find('Files')
        if files_elem is not None:
            for file_elem in files_elem.findall('File'):
                file = self._parse_file(file_elem, group_name)
                if file:
                    files.append(file)

        return KeilGroup(
            group_name=group_name,
            files=files,
            group_index=index
        )

    def _parse_file(self, file_elem: ET.Element, group_name: str) -> Optional[KeilFile]:
        """
        解析单个文件节点

        Args:
            file_elem: File XML 元素
            group_name: 所属组名

        Returns:
            KeilFile 对象
        """
        # 获取文件名
        file_name_elem = file_elem.find('FileName')
        if file_name_elem is None or not file_name_elem.text:
            return None

        file_name = file_name_elem.text

        # 获取文件路径
        file_path_elem = file_elem.find('FilePath')
        file_path = file_path_elem.text if file_path_elem is not None else file_name

        # 获取文件类型
        file_type_elem = file_elem.find('FileType')
        file_type = 1  # 默认为 C 源文件
        if file_type_elem is not None and file_type_elem.text:
            try:
                file_type = int(file_type_elem.text)
            except ValueError:
                file_type = 1

        return KeilFile(
            file_name=file_name,
            file_path=file_path,
            file_type=file_type,
            group_name=group_name
        )

    def _find_user_group(self):
        """
        查找 USER 组

        遍历所有组，找到组名为 USER 的组
        """
        for group in self.config.groups:
            if group.group_name.upper() == 'USER':
                self.config.user_group = group
                break

    def _parse_target_config(self):
        """解析 Target 配置"""
        # 查找内存配置
        misc_elem = self.root.find('.//ArmAdsMisc')
        if misc_elem is not None:
            self._parse_memory_config(misc_elem)

        # 查找 FPU 配置
        fpu_elem = self.root.find('.//pFpu')
        if fpu_elem is not None and fpu_elem.text:
            self.config.target_config.fpu_config = fpu_elem.text

    def _parse_memory_config(self, misc_elem: ET.Element):
        """
        解析内存配置

        Args:
            misc_elem: ArmAdsMisc XML 元素
        """
        onchip_elem = misc_elem.find('OnChipMemories')
        if onchip_elem is None:
            return

        # 解析 IROM (Flash)
        irom_elem = onchip_elem.find('Irom')
        if irom_elem is not None:
            start_elem = irom_elem.find('Start')
            size_elem = irom_elem.find('Size')
            if start_elem is not None and start_elem.text:
                self.config.target_config.irom_start = start_elem.text
            if size_elem is not None and size_elem.text:
                self.config.target_config.irom_size = size_elem.text

        # 解析 IRAM (RAM)
        iram_elem = onchip_elem.find('Iram')
        if iram_elem is not None:
            start_elem = iram_elem.find('Start')
            size_elem = iram_elem.find('Size')
            if start_elem is not None and start_elem.text:
                self.config.target_config.iram_start = start_elem.text
            if size_elem is not None and size_elem.text:
                self.config.target_config.iram_size = size_elem.text

        # 解析 OCR_RVCT10 (IRAM2/CCM RAM)
        iram2_elem = onchip_elem.find('OCR_RVCT10')
        if iram2_elem is not None:
            start_elem = iram2_elem.find('StartAddress')
            size_elem = iram2_elem.find('Size')
            if start_elem is not None and start_elem.text:
                self.config.target_config.iram2_start = start_elem.text
            if size_elem is not None and size_elem.text:
                self.config.target_config.iram2_size = size_elem.text

    def _extract_device_info(self, target_common: ET.Element):
        """
        提取设备信息

        Args:
            target_common: TargetCommonOption XML 元素
        """
        # 供应商
        vendor = target_common.find('Vendor')
        if vendor is not None and vendor.text:
            self.config.vendor = vendor.text

        # Pack ID
        pack_id = target_common.find('PackID')
        if pack_id is not None and pack_id.text:
            self.config.pack_id = pack_id.text

        # Pack URL
        pack_url = target_common.find('PackURL')
        if pack_url is not None and pack_url.text:
            self.config.pack_url = pack_url.text

        # SVD 文件
        svd_file = target_common.find('SFDFile')
        if svd_file is not None and svd_file.text:
            self.config.svd_file = svd_file.text

    def _extract_output_config(self, target_common: ET.Element):
        """
        提取输出配置

        Args:
            target_common: TargetCommonOption XML 元素
        """
        # 输出目录
        output_dir = target_common.find('OutputDirectory')
        if output_dir is not None and output_dir.text:
            self.config.output_directory = output_dir.text

        # 输出文件名
        output_name = target_common.find('OutputName')
        if output_name is not None and output_name.text:
            self.config.output_name = output_name.text

        # 是否生成 Hex 文件
        create_hex = target_common.find('CreateHexFile')
        if create_hex is not None and create_hex.text:
            self.config.create_hex_file = create_hex.text == '1'

        # 调试信息
        debug_info = target_common.find('DebugInformation')
        if debug_info is not None and debug_info.text:
            self.config.debug_information = debug_info.text == '1'

        # 浏览信息
        browse_info = target_common.find('BrowseInformation')
        if browse_info is not None and browse_info.text:
            self.config.browse_information = browse_info.text == '1'

    def _extract_compiler_config(self, target_arm_ads: ET.Element):
        """
        提取编译器配置

        Args:
            target_arm_ads: TargetArmAds XML 元素
        """
        cads = target_arm_ads.find('Cads')
        if cads is None:
            return

        # 优化级别
        optim = cads.find('Optim')
        if optim is not None and optim.text:
            try:
                self.config.optimization_level = int(optim.text)
            except ValueError:
                self.config.optimization_level = 0

        # 警告级别
        wlevel = cads.find('wLevel')
        if wlevel is not None and wlevel.text:
            try:
                self.config.warning_level = int(wlevel.text)
            except ValueError:
                self.config.warning_level = 0

        # 是否使用 C99
        uc99 = cads.find('uC99')
        if uc99 is not None and uc99.text:
            self.config.use_c99 = uc99.text == '1'

        # 语言标准
        v6lang = cads.find('v6Lang')
        if v6lang is not None and v6lang.text:
            try:
                self.config.language_standard = int(v6lang.text)
            except ValueError:
                self.config.language_standard = 0

        # 短枚举
        vshorten = cads.find('vShortEn')
        if vshorten is not None and vshorten.text:
            self.config.short_enums = vshorten.text == '1'

        # 短宽字符
        vshortwch = cads.find('vShortWch')
        if vshortwch is not None and vshortwch.text:
            self.config.short_wchar = vshortwch.text == '1'

        # VariousControls 中的配置
        various_controls = cads.find('VariousControls')
        if various_controls is not None:
            # 其他控制选项
            misc_controls = various_controls.find('MiscControls')
            if misc_controls is not None and misc_controls.text:
                self.config.misc_controls = misc_controls.text

            # 包含路径 (分号分隔)
            include_path = various_controls.find('IncludePath')
            if include_path is not None and include_path.text:
                self.config.compiler_include_paths = [
                    p.strip() for p in include_path.text.split(';') if p.strip()
                ]

            # 预处理器定义 (逗号分隔)
            define = various_controls.find('Define')
            if define is not None and define.text:
                self.config.compiler_defines = [
                    d.strip() for d in define.text.split(',') if d.strip()
                ]

    def _extract_assembler_config(self, target_arm_ads: ET.Element):
        """
        提取汇编器配置

        Args:
            target_arm_ads: TargetArmAds XML 元素
        """
        aads = target_arm_ads.find('Aads')
        if aads is None:
            return

        # VariousControls 中的包含路径
        various_controls = aads.find('VariousControls')
        if various_controls is not None:
            include_path = various_controls.find('IncludePath')
            if include_path is not None and include_path.text:
                self.config.assembler_include_paths = [
                    p.strip() for p in include_path.text.split(';') if p.strip()
                ]

    def _extract_linker_config(self, target_arm_ads: ET.Element):
        """
        提取链接器配置

        Args:
            target_arm_ads: TargetArmAds XML 元素
        """
        ldads = target_arm_ads.find('LDads')
        if ldads is None:
            return

        # 分散加载文件
        scatter_file = ldads.find('ScatterFile')
        if scatter_file is not None and scatter_file.text:
            self.config.scatter_file = scatter_file.text

        # 包含的库
        include_libs = ldads.find('IncludeLibs')
        if include_libs is not None and include_libs.text:
            self.config.include_libs = include_libs.text

        # 库路径
        include_libs_path = ldads.find('IncludeLibsPath')
        if include_libs_path is not None and include_libs_path.text:
            self.config.include_libs_path = include_libs_path.text

        # 其他链接器选项
        misc = ldads.find('Misc')
        if misc is not None and misc.text:
            self.config.linker_misc = misc.text

    def _extract_build_events(self, target_common: ET.Element):
        """
        提取构建事件配置

        Args:
            target_common: TargetCommonOption XML 元素
        """
        # 编译前事件
        before_compile = target_common.find('BeforeCompile')
        if before_compile is not None:
            self.config.before_compile = self._parse_build_event(before_compile)

        # 构建前事件
        before_make = target_common.find('BeforeMake')
        if before_make is not None:
            self.config.before_make = self._parse_build_event(before_make)

        # 构建后事件
        after_make = target_common.find('AfterMake')
        if after_make is not None:
            self.config.after_make = self._parse_build_event(after_make)

    def _parse_build_event(self, event_elem: ET.Element) -> Dict[str, Any]:
        """
        解析单个构建事件

        Args:
            event_elem: 构建事件 XML 元素

        Returns:
            构建事件配置字典
        """
        result = {
            'run_user_prog1': False,
            'run_user_prog2': False,
            'user_prog1_name': '',
            'user_prog2_name': '',
            'user_prog1_dos16_mode': False,
            'user_prog2_dos16_mode': False,
        }

        # RunUserProg1
        run1 = event_elem.find('RunUserProg1')
        if run1 is not None and run1.text:
            result['run_user_prog1'] = run1.text == '1'

        # RunUserProg2
        run2 = event_elem.find('RunUserProg2')
        if run2 is not None and run2.text:
            result['run_user_prog2'] = run2.text == '1'

        # UserProg1Name
        prog1 = event_elem.find('UserProg1Name')
        if prog1 is not None and prog1.text:
            result['user_prog1_name'] = prog1.text

        # UserProg2Name
        prog2 = event_elem.find('UserProg2Name')
        if prog2 is not None and prog2.text:
            result['user_prog2_name'] = prog2.text

        # UserProg1Dos16Mode
        dos1 = event_elem.find('UserProg1Dos16Mode')
        if dos1 is not None and dos1.text:
            result['user_prog1_dos16_mode'] = dos1.text == '1'

        # UserProg2Dos16Mode
        dos2 = event_elem.find('UserProg2Dos16Mode')
        if dos2 is not None and dos2.text:
            result['user_prog2_dos16_mode'] = dos2.text == '1'

        return result

    def get_user_group(self) -> Optional[KeilGroup]:
        """
        获取 USER 组

        Returns:
            USER 组对象，未找到返回 None
        """
        return self.config.user_group

    def get_all_files(self) -> List[KeilFile]:
        """
        获取所有文件列表

        Returns:
            所有文件列表
        """
        files = []
        for group in self.config.groups:
            files.extend(group.files)
        return files

    def get_files_by_group(self, group_name: str) -> List[KeilFile]:
        """
        获取指定组的文件列表

        Args:
            group_name: 组名

        Returns:
            该组的文件列表
        """
        for group in self.config.groups:
            if group.group_name == group_name:
                return group.files
        return []


# 便捷函数
def parse_uvprojx_file(uvprojx_file: str) -> KeilProjectConfig:
    """
    解析 .uvprojx 文件的便捷函数

    Args:
        uvprojx_file: .uvprojx 文件路径

    Returns:
        KeilProjectConfig 配置对象
    """
    parser = UVProjxParser(uvprojx_file)
    return parser.parse()
