#!/usr/bin/env python3
# -*- coding: utf-8 -*-
"""
STM32CubeMX HAL代码标记验证工具

功能:
1. 验证USER CODE BEGIN/END标记对的完整性
2. 查询文件中可修改的代码区域
3. 批量验证目录下的所有HAL文件

用法:
    python validate_hal_markers.py --file <文件路径> --validate
    python validate_hal_markers.py --file <文件路径> --query
    python validate_hal_markers.py --dir <目录路径> --validate
"""

import argparse
import os
import re
import sys
from dataclasses import dataclass
from pathlib import Path
from typing import List, Optional, Tuple


@dataclass
class MarkerRegion:
    """标记区域数据类"""
    identifier: str
    begin_line: int
    end_line: int
    begin_content: str = ""
    end_content: str = ""


@dataclass
class ValidationResult:
    """验证结果数据类"""
    is_valid: bool
    errors: List[str]
    warnings: List[str]
    markers: List[MarkerRegion]


BEGIN_PATTERN = re.compile(r'/\*\s*USER CODE BEGIN\s+([\w\s]+?)\s*\*/')
END_PATTERN = re.compile(r'/\*\s*USER CODE END\s+([\w\s]+?)\s*\*/')


def parse_file_markers(file_path: str) -> Tuple[List[MarkerRegion], List[str]]:
    """
    解析文件中的所有USER CODE标记
    
    Args:
        file_path: 文件路径
        
    Returns:
        (标记区域列表, 错误信息列表)
    """
    markers = []
    errors = []
    begin_stack = []
    
    try:
        with open(file_path, 'r', encoding='utf-8', errors='replace') as f:
            lines = f.readlines()
    except FileNotFoundError:
        return [], [f"文件不存在: {file_path}"]
    except Exception as e:
        return [], [f"读取文件失败: {e}"]
    
    for line_num, line in enumerate(lines, start=1):
        begin_match = BEGIN_PATTERN.search(line)
        end_match = END_PATTERN.search(line)
        
        if begin_match:
            identifier = begin_match.group(1)
            begin_stack.append((identifier, line_num, line.strip()))
            
        if end_match:
            identifier = end_match.group(1)
            
            if not begin_stack:
                errors.append(f"第 {line_num} 行: 发现未匹配的 USER CODE END ({identifier})")
                continue
            
            last_begin_id, last_begin_line, last_begin_content = begin_stack[-1]
            
            if last_begin_id != identifier:
                errors.append(
                    f"第 {line_num} 行: 标记不匹配 - "
                    f"期望 END({last_begin_id}) 但发现 END({identifier})"
                )
                continue
            
            begin_stack.pop()
            markers.append(MarkerRegion(
                identifier=identifier,
                begin_line=last_begin_line,
                end_line=line_num,
                begin_content=last_begin_content,
                end_content=line.strip()
            ))
    
    for identifier, line_num, _ in begin_stack:
        errors.append(f"第 {line_num} 行: 缺少对应的 USER CODE END ({identifier})")
    
    markers.sort(key=lambda m: m.begin_line)
    
    return markers, errors


def validate_file(file_path: str) -> ValidationResult:
    """
    验证单个文件的标记完整性
    
    Args:
        file_path: 文件路径
        
    Returns:
        ValidationResult对象
    """
    errors = []
    warnings = []
    
    markers, parse_errors = parse_file_markers(file_path)
    errors.extend(parse_errors)
    
    identifiers = [m.identifier for m in markers]
    seen = set()
    for ident in identifiers:
        if ident in seen:
            warnings.append(f"发现重复的标记标识符: {ident}")
        seen.add(ident)
    
    is_valid = len(errors) == 0
    
    return ValidationResult(
        is_valid=is_valid,
        errors=errors,
        warnings=warnings,
        markers=markers
    )


def query_modifiable_regions(file_path: str) -> None:
    """
    查询并列出文件中可修改的代码区域
    
    Args:
        file_path: 文件路径
    """
    result = validate_file(file_path)
    
    print(f"\n文件: {file_path}")
    print("=" * 60)
    
    if result.errors:
        print("\n[ERROR] 文件存在标记错误，请先修复:")
        for error in result.errors:
            print(f"  - {error}")
        return
    
    if not result.markers:
        print("\n[WARNING] 未发现任何 USER CODE 标记区域")
        return
    
    print(f"\n可修改区域列表 (共 {len(result.markers)} 个):")
    print("-" * 60)
    
    for i, marker in enumerate(result.markers, start=1):
        line_range = f"行 {marker.begin_line}-{marker.end_line}"
        print(f"  [{i:2d}] {marker.identifier:<20} ({line_range})")
    
    if result.warnings:
        print("\n[WARNING] 警告:")
        for warning in result.warnings:
            print(f"  - {warning}")


def validate_and_report(file_path: str) -> bool:
    """
    验证文件并输出报告
    
    Args:
        file_path: 文件路径
        
    Returns:
        验证是否通过
    """
    result = validate_file(file_path)
    
    print(f"\n文件: {file_path}")
    print("=" * 60)
    
    if result.is_valid:
        print("\n[OK] 标记验证通过")
        print(f"     - 扫描到 {len(result.markers)} 对标记")
        print("     - 所有标记对完整且对齐正确")
    else:
        print("\n[ERROR] 标记验证失败")
        for error in result.errors:
            print(f"     - {error}")
    
    if result.warnings:
        print("\n[WARNING] 警告:")
        for warning in result.warnings:
            print(f"     - {warning}")
    
    return result.is_valid


def validate_directory(dir_path: str) -> Tuple[int, int]:
    """
    批量验证目录下的所有C/H文件
    
    Args:
        dir_path: 目录路径
        
    Returns:
        (通过文件数, 失败文件数)
    """
    dir_path = Path(dir_path)
    
    if not dir_path.exists():
        print(f"[ERROR] 目录不存在: {dir_path}")
        return 0, 0
    
    c_files = list(dir_path.glob("**/*.c")) + list(dir_path.glob("**/*.h"))
    
    if not c_files:
        print(f"[WARNING] 目录下未找到C/H文件: {dir_path}")
        return 0, 0
    
    print(f"\n批量验证目录: {dir_path}")
    print(f"扫描到 {len(c_files)} 个文件")
    print("=" * 60)
    
    passed = 0
    failed = 0
    
    for file_path in sorted(c_files):
        result = validate_file(str(file_path))
        
        status = "[OK]" if result.is_valid else "[FAIL]"
        rel_path = file_path.relative_to(dir_path)
        
        if result.is_valid:
            passed += 1
            print(f"  {status} {rel_path} ({len(result.markers)} 标记)")
        else:
            failed += 1
            print(f"  {status} {rel_path}")
            for error in result.errors:
                print(f"         - {error}")
    
    print("\n" + "=" * 60)
    print(f"验证完成: 通过 {passed} 个, 失败 {failed} 个")
    
    return passed, failed


def get_marker_region_content(file_path: str, identifier: str) -> Optional[str]:
    """
    获取指定标记区域的内容
    
    Args:
        file_path: 文件路径
        identifier: 标记标识符
        
    Returns:
        区域内容字符串，如果不存在则返回None
    """
    markers, _ = parse_file_markers(file_path)
    
    for marker in markers:
        if marker.identifier == identifier:
            try:
                with open(file_path, 'r', encoding='utf-8') as f:
                    lines = f.readlines()
                
                content_lines = lines[marker.begin_line:marker.end_line - 1]
                return ''.join(content_lines).strip()
            except Exception:
                return None
    
    return None


def main():
    parser = argparse.ArgumentParser(
        description='STM32CubeMX HAL代码标记验证工具',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
示例:
  %(prog)s --file main.c --validate    验证单个文件
  %(prog)s --file main.c --query       查询可修改区域
  %(prog)s --dir Core/Src --validate   批量验证目录
        """
    )
    
    parser.add_argument(
        '--file', '-f',
        type=str,
        help='要验证的单个文件路径'
    )
    
    parser.add_argument(
        '--dir', '-d',
        type=str,
        help='要批量验证的目录路径'
    )
    
    parser.add_argument(
        '--validate', '-v',
        action='store_true',
        help='执行验证操作'
    )
    
    parser.add_argument(
        '--query', '-q',
        action='store_true',
        help='查询可修改区域'
    )
    
    args = parser.parse_args()
    
    if not args.file and not args.dir:
        parser.print_help()
        sys.exit(1)
    
    if args.file:
        if args.query:
            query_modifiable_regions(args.file)
        elif args.validate:
            success = validate_and_report(args.file)
            sys.exit(0 if success else 1)
        else:
            parser.print_help()
            sys.exit(1)
    
    if args.dir:
        if args.validate:
            _, failed = validate_directory(args.dir)
            sys.exit(0 if failed == 0 else 1)
        else:
            parser.print_help()
            sys.exit(1)


if __name__ == '__main__':
    main()
