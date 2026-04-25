# -*- coding: utf-8 -*-
"""
Keil .uvoptx 文件解析器模块

用于解析 Keil MDK-ARM 选项文件，提取包含路径、预处理器定义等配置。
"""

import xml.etree.ElementTree as ET
from typing import List, Dict, Optional, Any
from dataclasses import dataclass, field


@dataclass
class DebuggerConfig:
    """
    调试器配置数据类

    Attributes:
        name: 驱动名称 (如 CMSIS_AGDI, JL2CM3, ST-LINKIII-KEIL_SWO)
        dll: DLL 路径
        settings: SetRegEntry 设置项 (key-value 字典)
    """
    name: str = ""
    dll: str = ""
    settings: Dict[str, str] = field(default_factory=dict)


@dataclass
class KeilOptionConfig:
    """
    Keil 选项配置数据类

    包含从 .uvoptx 文件提取的所有配置信息。

    Attributes:
        # 基本配置
        include_paths: 包含路径列表
        preprocessor_defines: 预处理器定义列表

        # Target Options (from Target/TargetOption)
        clock_frequency: 时钟频率 (CLKADS node)
        is_current_target: 是否为当前目标 (OPTFL/IsCurrentTarget node)

        # Debugger Configuration (from DebugOpt)
        use_simulator: 是否使用模拟器 (uSim node)
        use_target: 是否使用目标设备 (uTrg node)
        debugger_selection: 调试器选择 (nTsel node: 0=Simulator, 1=ULINK, 2=JTAG, 3=CMSIS-DAP, etc.)
        debug_driver: 调试驱动路径 (pMon node)

        # Target Driver Registry (from TargetDriverDllRegistry)
        debugger_configs: 调试器配置列表

        # Hex File Options (from OPTHX)
        hex_selection: Hex 文件选择 (HexSelection node)
        hex_offset: Hex 偏移量 (HexOffset node)

        # Listing Options (from OPTLEX and ListingPage)
        page_width: 页面宽度 (PageWidth node)
        page_length: 页面长度 (PageLength node)
        tab_stop: Tab 停止位 (TabStop node)
        listing_path: 列表文件路径 (ListingPath node)
        create_c_listing: 是否创建 C 列表文件 (CreateCListing node)
        create_asm_listing: 是否创建汇编列表文件 (CreateAListing node)
        create_linker_listing: 是否创建链接器列表文件 (CreateLListing node)

        # Trace Options (from OPTTT)
        run_sim: 运行模拟器 (RunSim node)
        run_target: 运行目标设备 (RunTarget node)
    """
    # 基本配置
    include_paths: List[str] = field(default_factory=list)
    preprocessor_defines: List[str] = field(default_factory=list)

    # Target Options
    clock_frequency: Optional[int] = None
    is_current_target: Optional[int] = None

    # Debugger Configuration
    use_simulator: Optional[int] = None
    use_target: Optional[int] = None
    debugger_selection: Optional[int] = None
    debug_driver: Optional[str] = None

    # Target Driver Registry
    debugger_configs: List[DebuggerConfig] = field(default_factory=list)

    # Hex File Options
    hex_selection: Optional[int] = None
    hex_offset: Optional[int] = None

    # Listing Options
    page_width: Optional[int] = None
    page_length: Optional[int] = None
    tab_stop: Optional[int] = None
    listing_path: Optional[str] = None
    create_c_listing: Optional[int] = None
    create_asm_listing: Optional[int] = None
    create_linker_listing: Optional[int] = None

    # Trace Options
    run_sim: Optional[int] = None
    run_target: Optional[int] = None

    def to_dict(self) -> Dict[str, Any]:
        """转换为字典格式"""
        return {
            'include_paths': self.include_paths,
            'preprocessor_defines': self.preprocessor_defines,
            'clock_frequency': self.clock_frequency,
            'is_current_target': self.is_current_target,
            'use_simulator': self.use_simulator,
            'use_target': self.use_target,
            'debugger_selection': self.debugger_selection,
            'debug_driver': self.debug_driver,
            'debugger_configs': [
                {
                    'name': cfg.name,
                    'dll': cfg.dll,
                    'settings': cfg.settings
                } for cfg in self.debugger_configs
            ],
            'hex_selection': self.hex_selection,
            'hex_offset': self.hex_offset,
            'page_width': self.page_width,
            'page_length': self.page_length,
            'tab_stop': self.tab_stop,
            'listing_path': self.listing_path,
            'create_c_listing': self.create_c_listing,
            'create_asm_listing': self.create_asm_listing,
            'create_linker_listing': self.create_linker_listing,
            'run_sim': self.run_sim,
            'run_target': self.run_target,
        }


class UVOptxParser:
    """
    Keil .uvoptx 文件解析器

    解析 Keil 选项文件，提取：
    - 包含路径 (IncludePath)
    - 预处理器定义 (Preprocess)
    - Target Options (时钟频率、当前目标等)
    - 调试器配置
    - Hex 文件选项
    - 列表选项
    - 跟踪选项
    - 其他选项
    """

    def __init__(self, uvoptx_file: str):
        """
        初始化 uvoptx 解析器

        Args:
            uvoptx_file: .uvoptx 文件路径
        """
        self.uvoptx_file = uvoptx_file
        self.root: Optional[ET.Element] = None
        self.config: KeilOptionConfig = KeilOptionConfig()

    def parse(self) -> KeilOptionConfig:
        """
        解析 .uvoptx 文件

        Returns:
            KeilOptionConfig 包含所有提取的配置

        Raises:
            FileNotFoundError: 文件不存在
            ET.ParseError: XML 格式错误
        """
        import os
        if not os.path.exists(self.uvoptx_file):
            raise FileNotFoundError(f".uvoptx 文件不存在：{self.uvoptx_file}")

        # 解析 XML
        tree = ET.parse(self.uvoptx_file)
        self.root = tree.getroot()

        # 解析各项配置
        self._parse_include_paths()
        self._parse_preprocessor_defines()
        self._parse_target_options()
        self._parse_debugger_configuration()
        self._parse_target_driver_registry()
        self._parse_hex_options()
        self._parse_listing_options()
        self._parse_trace_options()

        return self.config

    def _parse_include_paths(self):
        """
        解析包含路径

        查找 //OPTLX/IncludePath/s 节点
        """
        include_path_elem = self.root.find('.//IncludePath')
        if include_path_elem is None:
            return

        for s_elem in include_path_elem.findall('s'):
            if s_elem.text:
                path = s_elem.text.strip()
                if path and path not in self.config.include_paths:
                    self.config.include_paths.append(path)

    def _parse_preprocessor_defines(self):
        """
        解析预处理器定义

        查找 //OPTLX/Preprocess/s 节点
        """
        preprocess_elem = self.root.find('.//Preprocess')
        if preprocess_elem is None:
            return

        for s_elem in preprocess_elem.findall('s'):
            if s_elem.text:
                define = s_elem.text.strip()
                if define and define not in self.config.preprocessor_defines:
                    self.config.preprocessor_defines.append(define)

    def _parse_target_options(self):
        """
        解析 Target Options

        从 Target/TargetOption 提取：
        - clock_frequency (CLKADS node)
        - is_current_target (OPTFL/IsCurrentTarget node)
        """
        target_option = self.root.find('.//TargetOption')
        if target_option is None:
            return

        # 解析时钟频率
        clkads = target_option.find('CLKADS')
        if clkads is not None and clkads.text:
            try:
                self.config.clock_frequency = int(clkads.text.strip())
            except ValueError:
                pass

        # 解析是否为当前目标
        optfl = target_option.find('OPTFL')
        if optfl is not None:
            is_current = optfl.find('IsCurrentTarget')
            if is_current is not None and is_current.text:
                try:
                    self.config.is_current_target = int(is_current.text.strip())
                except ValueError:
                    pass

    def _parse_debugger_configuration(self):
        """
        解析调试器配置

        从 DebugOpt 提取：
        - use_simulator (uSim node)
        - use_target (uTrg node)
        - debugger_selection (nTsel node)
        - debug_driver (pMon node)
        """
        debug_opt = self.root.find('.//DebugOpt')
        if debug_opt is None:
            return

        # 是否使用模拟器
        usim = debug_opt.find('uSim')
        if usim is not None and usim.text:
            try:
                self.config.use_simulator = int(usim.text.strip())
            except ValueError:
                pass

        # 是否使用目标设备
        utrg = debug_opt.find('uTrg')
        if utrg is not None and utrg.text:
            try:
                self.config.use_target = int(utrg.text.strip())
            except ValueError:
                pass

        # 调试器选择 (0=Simulator, 1=ULINK, 2=JTAG, 3=CMSIS-DAP, etc.)
        ntsel = debug_opt.find('nTsel')
        if ntsel is not None and ntsel.text:
            try:
                self.config.debugger_selection = int(ntsel.text.strip())
            except ValueError:
                pass

        # 调试驱动路径
        pmon = debug_opt.find('pMon')
        if pmon is not None and pmon.text:
            self.config.debug_driver = pmon.text.strip()

    def _parse_target_driver_registry(self):
        """
        解析目标驱动注册表

        从 TargetDriverDllRegistry 提取所有 SetRegEntry 节点，
        每个条目包含驱动名称和设置。
        """
        registry = self.root.find('.//TargetDriverDllRegistry')
        if registry is None:
            return

        for entry in registry.findall('SetRegEntry'):
            config = DebuggerConfig()

            # 获取 Key (驱动名称)
            key_elem = entry.find('Key')
            if key_elem is not None and key_elem.text:
                config.name = key_elem.text.strip()

            # 获取 Name (设置值)
            name_elem = entry.find('Name')
            if name_elem is not None and name_elem.text:
                config.settings['Name'] = name_elem.text.strip()

            # 获取 Number
            number_elem = entry.find('Number')
            if number_elem is not None and number_elem.text:
                config.settings['Number'] = number_elem.text.strip()

            # 根据驱动名称推断 DLL 路径
            dll_map = {
                'CMSIS_AGDI': 'BIN/CMSIS_AGDI.dll',
                'JL2CM3': 'BIN/JL2CM3.dll',
                'ST-LINKIII-KEIL_SWO': 'BIN/ST-LINKIII-KEIL_SWO.dll',
                'UL2CM3': 'BIN/UL2CM3.dll',
                'DLGUARM': '',
                'DLGTARM': '',
                'ARMRTXEVENTFLAGS': '',
                'ARMDBGFLAGS': '',
            }
            config.dll = dll_map.get(config.name, '')

            if config.name:
                self.config.debugger_configs.append(config)

    def _parse_hex_options(self):
        """
        解析 Hex 文件选项

        从 OPTHX 提取：
        - hex_selection (HexSelection node)
        - hex_offset (HexOffset node)
        """
        opthx = self.root.find('.//OPTHX')
        if opthx is None:
            return

        # Hex 选择
        hex_selection = opthx.find('HexSelection')
        if hex_selection is not None and hex_selection.text:
            try:
                self.config.hex_selection = int(hex_selection.text.strip())
            except ValueError:
                pass

        # Hex 偏移量
        hex_offset = opthx.find('HexOffset')
        if hex_offset is not None and hex_offset.text:
            try:
                self.config.hex_offset = int(hex_offset.text.strip())
            except ValueError:
                pass

    def _parse_listing_options(self):
        """
        解析列表选项

        从 OPTLEX 和 ListingPage 提取：
        - page_width (PageWidth node)
        - page_length (PageLength node)
        - tab_stop (TabStop node)
        - listing_path (ListingPath node)
        - create_c_listing (CreateCListing node)
        - create_asm_listing (CreateAListing node)
        - create_linker_listing (CreateLListing node)
        """
        # 从 OPTLEX 解析
        optlex = self.root.find('.//OPTLEX')
        if optlex is not None:
            # 页面宽度
            page_width = optlex.find('PageWidth')
            if page_width is not None and page_width.text:
                try:
                    self.config.page_width = int(page_width.text.strip())
                except ValueError:
                    pass

            # 页面长度
            page_length = optlex.find('PageLength')
            if page_length is not None and page_length.text:
                try:
                    self.config.page_length = int(page_length.text.strip())
                except ValueError:
                    pass

            # Tab 停止位
            tab_stop = optlex.find('TabStop')
            if tab_stop is not None and tab_stop.text:
                try:
                    self.config.tab_stop = int(tab_stop.text.strip())
                except ValueError:
                    pass

            # 列表路径
            listing_path = optlex.find('ListingPath')
            if listing_path is not None and listing_path.text:
                self.config.listing_path = listing_path.text.strip()

        # 从 ListingPage 解析
        listing_page = self.root.find('.//ListingPage')
        if listing_page is not None:
            # 创建 C 列表文件
            create_c = listing_page.find('CreateCListing')
            if create_c is not None and create_c.text:
                try:
                    self.config.create_c_listing = int(create_c.text.strip())
                except ValueError:
                    pass

            # 创建汇编列表文件
            create_a = listing_page.find('CreateAListing')
            if create_a is not None and create_a.text:
                try:
                    self.config.create_asm_listing = int(create_a.text.strip())
                except ValueError:
                    pass

            # 创建链接器列表文件
            create_l = listing_page.find('CreateLListing')
            if create_l is not None and create_l.text:
                try:
                    self.config.create_linker_listing = int(create_l.text.strip())
                except ValueError:
                    pass

    def _parse_trace_options(self):
        """
        解析跟踪选项

        从 OPTTT 提取：
        - run_sim (RunSim node)
        - run_target (RunTarget node)
        """
        opttt = self.root.find('.//OPTTT')
        if opttt is None:
            return

        # 运行模拟器
        run_sim = opttt.find('RunSim')
        if run_sim is not None and run_sim.text:
            try:
                self.config.run_sim = int(run_sim.text.strip())
            except ValueError:
                pass

        # 运行目标设备
        run_target = opttt.find('RunTarget')
        if run_target is not None and run_target.text:
            try:
                self.config.run_target = int(run_target.text.strip())
            except ValueError:
                pass

    # ==================== 便捷方法 ====================

    def get_include_paths(self) -> List[str]:
        """获取包含路径列表"""
        return self.config.include_paths

    def get_preprocessor_defines(self) -> List[str]:
        """获取预处理器定义列表"""
        return self.config.preprocessor_defines

    def get_config(self) -> KeilOptionConfig:
        """获取完整配置对象"""
        return self.config

    def get_debugger_selection_name(self) -> Optional[str]:
        """
        获取调试器选择的名称

        Returns:
            调试器名称，如果未设置则返回 None
        """
        selection_map = {
            0: "Simulator",
            1: "ULINK",
            2: "JTAG",
            3: "CMSIS-DAP",
        }
        if self.config.debugger_selection is not None:
            return selection_map.get(self.config.debugger_selection, f"Unknown({self.config.debugger_selection})")
        return None

    def add_include_path(self, path: str) -> bool:
        """
        添加包含路径

        Args:
            path: 要添加的路径

        Returns:
            True 表示添加成功，False 表示已存在
        """
        if path not in self.config.include_paths:
            self.config.include_paths.append(path)
            return True
        return False

    def add_preprocessor_define(self, define: str) -> bool:
        """
        添加预处理器定义

        Args:
            define: 要添加的定义

        Returns:
            True 表示添加成功，False 表示已存在
        """
        if define not in self.config.preprocessor_defines:
            self.config.preprocessor_defines.append(define)
            return True
        return False

    def remove_include_path(self, path: str) -> bool:
        """
        删除包含路径

        Args:
            path: 要删除的路径

        Returns:
            True 表示删除成功，False 表示路径不存在
        """
        if path in self.config.include_paths:
            self.config.include_paths.remove(path)
            return True
        return False

    def remove_preprocessor_define(self, define: str) -> bool:
        """
        删除预处理器定义

        Args:
            define: 要删除的定义

        Returns:
            True 表示删除成功，False 表示定义不存在
        """
        if define in self.config.preprocessor_defines:
            self.config.preprocessor_defines.remove(define)
            return True
        return False


# 便捷函数
def parse_uvoptx_file(uvoptx_file: str) -> KeilOptionConfig:
    """
    解析 .uvoptx 文件的便捷函数

    Args:
        uvoptx_file: .uvoptx 文件路径

    Returns:
        KeilOptionConfig 包含所有提取的配置
    """
    parser = UVOptxParser(uvoptx_file)
    return parser.parse()


def parse_uvoptx_file_to_dict(uvoptx_file: str) -> Dict[str, Any]:
    """
    解析 .uvoptx 文件并返回字典格式

    Args:
        uvoptx_file: .uvoptx 文件路径

    Returns:
        包含所有配置的字典
    """
    parser = UVOptxParser(uvoptx_file)
    config = parser.parse()
    return config.to_dict()
