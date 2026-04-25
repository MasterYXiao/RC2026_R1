# -*- coding: utf-8 -*-
"""
Keil MDK 工程转换工具 CLI 入口

使用方法:
    python -m keil_config_extractor.cli --cmake-file CMakeLists.txt

或直接从 scripts 目录运行:
    python keil_project_converter.py --cmake-file ../../CMakeLists.txt
"""

import sys
import os

# 添加当前目录到路径
current_dir = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, os.path.dirname(current_dir))

from keil_config_extractor.keil_project_converter import main

if __name__ == '__main__':
    sys.exit(main())
