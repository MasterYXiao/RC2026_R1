#!/usr/bin/env python3
"""
MCU 代码部署脚本

该脚本根据 robot_def.h 中的开发板类型宏定义，自动调用代码生成器
并将生成的代码部署到 USER 目录对应位置。

用法:
    python deploy.py
    python deploy.py --skip-generate  # 跳过代码生成，仅部署
    python deploy.py --dry-run        # 预览模式，不实际复制文件

作者: 协议架构师
日期: 2026-02-20
版本: 1.0.0
"""

import re
import shutil
import subprocess
import sys
import argparse
from pathlib import Path
from typing import Dict, List, Tuple
import logging

logging.basicConfig(
    level=logging.INFO,
    format='%(asctime)s - %(levelname)s - %(message)s'
)
logger = logging.getLogger(__name__)

BOARD_TYPE_MAP = {
    'ONE_BOARD': 'MCU_ONE',
    'CHASSIS_BOARD': 'MCU_CHASSIS',
    'GIMBAL_BOARD': 'MCU_ARM',
    'MCU_CHASSIS': 'MCU_CHASSIS',
    'MCU_ARM': 'MCU_ARM',
}

REQUIRED_APP_FILES = {
    'data_def.c',
    'data_def.h',
    'robot_interface.c',
    'robot_interface.h',
}

ROS2_SYNC_DIRS = (
    'msg',
    'srv',
    'action',
    'include',
    'src',
    'launch',
    'config',
    'test',
    'docs/generated',
    'stm32_firmware',
)

ROS2_SYNC_FILES = (
    'CMakeLists.txt',
    'package.xml',
)

REQUIRED_COMM_MANAGER_FILES = {
    'comm_manager/core/comm_manager.c',
    'comm_manager/core/comm_manager.h',
    'comm_manager/core/protocol.c',
    'comm_manager/core/protocol.h',
}

REQUIRED_TRANSPORT_FILES = {
    'comm_manager/transports/transport_can.c',
    'comm_manager/transports/transport_can.h',
    'comm_manager/transports/transport_interface.h',
    'comm_manager/transports/transport_uart.c',
    'comm_manager/transports/transport_uart.h',
    'comm_manager/transports/transport_usb.c',
    'comm_manager/transports/transport_usb.h',
}

POST_COPY_REWRITES = {
    '../Modules/comm_manager/core/comm_manager.h': '../Modules/comm_manager/core/comm_manager.h',
}

POST_COPY_REMOVAL_BLOCKS = [
    (
        '/******************************** 字节序说明 ************************************/\n\n'
        '/* 协议统一使用小端序，STM32和PC均为小端序机器，无需转换 */\n'
    ),
    (
        '/**********************************************************************\n'
        '  * @ 函数名  ： heartbeat_serialize\n'
        '  * @ 功能说明： 序列化 心跳包 结构体\n'
        '  * @ 参数    ： data: 结构体指针, buf: 输出缓冲区\n'
        '  * @ 返回值  ： 序列化后的字节长度\n'
        '  ********************************************************************/\n'
        'uint16_t heartbeat_serialize(const heartbeat_t* data, uint8_t* buf)\n'
        '{\n'
        '    uint16_t idx = 0;\n'
        '    buf[idx++] = data->heartbeat_id;\n'
        '    return idx;\n'
        '}\n\n'
        '/**********************************************************************\n'
        '  * @ 函数名  ： heartbeat_deserialize\n'
        '  * @ 功能说明： 反序列化 心跳包 数据\n'
        '  * @ 参数    ： buf: 输入缓冲区, data: 结构体指针\n'
        '  * @ 返回值  ： 反序列化的字节长度\n'
        '  ********************************************************************/\n'
        'uint16_t heartbeat_deserialize(const uint8_t* buf, heartbeat_t* data)\n'
        '{\n'
        '    uint16_t idx = 0;\n'
        '    data->heartbeat_id = buf[idx++];\n'
        '    return idx;\n'
        '}\n\n'
    ),
]

MIN_FILE_CONTENT_PATTERNS = {
    '.c': [r'#include'],
    '.h': [r'#ifndef', r'#define', r'#endif'],
}


class DeployError(Exception):
    """部署错误异常"""
    pass


class BoardTypeParseError(DeployError):
    """开发板类型解析错误"""
    pass


class CodeGenerationError(DeployError):
    """代码生成错误"""
    pass


class FileValidationError(DeployError):
    """文件验证错误"""
    pass


def get_project_root() -> Path:
    """获取项目根目录"""
    script_dir = Path(__file__).parent
    return script_dir.parent


def parse_board_type(robot_def_path: Path) -> str:
    """
    从 robot_def.h 中解析开发板类型宏定义

    Args:
        robot_def_path: robot_def.h 文件路径

    Returns:
        str: MCU 类型名称（如 MCU_ONE, MCU_CHASSIS, MCU_ARM）

    Raises:
        BoardTypeParseError: 解析失败时抛出
    """
    if not robot_def_path.exists():
        raise BoardTypeParseError(f"未找到 robot_def.h 文件: {robot_def_path}")

    try:
        with open(robot_def_path, 'r', encoding='utf-8') as f:
            content = f.read()
    except Exception as e:
        raise BoardTypeParseError(f"读取 robot_def.h 失败: {e}")

    found_types = []

    for macro_name, mcu_type in BOARD_TYPE_MAP.items():
        pattern = rf'^\s*#define\s+{macro_name}\b'
        if re.search(pattern, content, re.MULTILINE):
            line_start = content.rfind('\n', 0, re.search(pattern, content, re.MULTILINE).start()) + 1
            matched_line = content[line_start:content.find('\n', line_start) if content.find('\n', line_start) != -1 else len(content)]
            stripped_line = matched_line.lstrip()
            if stripped_line.startswith('//'):
                continue
            found_types.append((macro_name, mcu_type))

    unique_found_types = []
    seen_macros = set()
    for macro_name, mcu_type in found_types:
        if macro_name not in seen_macros:
            unique_found_types.append((macro_name, mcu_type))
            seen_macros.add(macro_name)

    if len(unique_found_types) == 0:
        raise BoardTypeParseError(
            f"未在 {robot_def_path} 中找到有效的开发板类型定义。\n"
            f"支持的宏定义: {', '.join(BOARD_TYPE_MAP.keys())}\n"
            "请在 robot_def.h 中定义其中一个宏。"
        )

    if len(unique_found_types) > 1:
        type_names = [t[0] for t in unique_found_types]
        raise BoardTypeParseError(
            f"检测到多个开发板类型定义: {', '.join(type_names)}\n"
            "只能定义一个开发板类型，请注释掉其他定义。"
        )

    macro_name, mcu_type = unique_found_types[0]
    logger.info(f"检测到开发板类型: {macro_name} -> {mcu_type}")
    return mcu_type


def build_file_mappings(source_mcu_dir: Path, user_dir: Path) -> List[Tuple[Path, Path, str]]:
    """构建源文件到目标文件的显式映射表"""
    source_app_dir = source_mcu_dir / "APP"
    source_modules_dir = source_mcu_dir / "Modules"

    if not source_app_dir.exists():
        raise DeployError(f"未找到 APP 目录: {source_app_dir}")

    if not source_modules_dir.exists():
        raise DeployError(f"未找到 Modules 目录: {source_modules_dir}")

    mappings: List[Tuple[Path, Path, str]] = []

    for source_file in sorted(source_app_dir.glob("*")):
        if not source_file.is_file():
            continue

        if source_file.suffix not in {'.c', '.h'}:
            logger.warning(f"忽略 APP 非代码文件: {source_file}")
            continue

        target_file = user_dir / "APP" / source_file.name
        mappings.append((source_file, target_file, 'APP'))

    app_relative_files = {
        str(source.relative_to(source_app_dir)).replace('\\', '/')
        for source, _, category in mappings
        if category == 'APP'
    }
    missing_app_files = sorted(REQUIRED_APP_FILES - app_relative_files)
    if missing_app_files:
        raise DeployError(
            f"APP 目录缺少必需文件: {', '.join(missing_app_files)}"
        )

    for relative_posix in sorted(REQUIRED_COMM_MANAGER_FILES):
        source_file = source_modules_dir / Path(relative_posix)
        mappings.append((
            source_file,
            user_dir / 'Modules' / Path(relative_posix),
            'Modules',
        ))

    for relative_posix in sorted(REQUIRED_TRANSPORT_FILES):
        source_file = source_modules_dir / Path(relative_posix)
        mappings.append((
            source_file,
            user_dir / 'Modules' / Path(relative_posix),
            'Modules',
        ))

    allowed_module_sources = set(REQUIRED_COMM_MANAGER_FILES)
    allowed_module_sources.update(REQUIRED_TRANSPORT_FILES)

    for source_file in sorted(source_modules_dir.glob('**/*')):
        if not source_file.is_file():
            continue

        if source_file.suffix not in {'.c', '.h'}:
            logger.warning(f"忽略 Modules 非代码文件: {source_file}")
            continue

        relative_posix = str(source_file.relative_to(source_modules_dir)).replace('\\', '/')
        if relative_posix not in allowed_module_sources:
            raise DeployError(f"发现无法映射的模块文件: {relative_posix}")

    return mappings


def rewrite_deployed_file(target_file: Path) -> bool:
    """按 USER 目录结构修正生成代码中的 include 路径"""
    if target_file.suffix not in {'.c', '.h'}:
        return False

    original_content = target_file.read_text(encoding='utf-8')
    rewritten_content = original_content

    for block in POST_COPY_REMOVAL_BLOCKS:
        rewritten_content = rewritten_content.replace(block, '')

    for old_text, new_text in POST_COPY_REWRITES.items():
        rewritten_content = rewritten_content.replace(old_text, new_text)

    if rewritten_content == original_content:
        return False

    target_file.write_text(rewritten_content, encoding='utf-8')
    logger.info(f"已修正 include 路径: {target_file}")
    return True


def copy_mapped_files(
    file_mappings: List[Tuple[Path, Path, str]],
    dry_run: bool = False
) -> Tuple[Dict[str, int], List[str]]:
    """按照显式映射复制文件"""
    success_counts = {'APP': 0, 'Modules': 0}
    skipped_files: List[str] = []

    for source_file, target_file, category in file_mappings:
        is_valid, reason = validate_file(source_file)

        if not is_valid:
            error_message = f"{source_file} ({reason})"
            skipped_files.append(error_message)
            raise FileValidationError(f"文件校验失败: {error_message}")

        if dry_run:
            logger.info(f"[预览] 将复制: {source_file} -> {target_file}")
            success_counts[category] += 1
            continue

        try:
            target_file.parent.mkdir(parents=True, exist_ok=True)
            shutil.copy2(source_file, target_file)
            rewrite_deployed_file(target_file)
            logger.info(f"已复制: {source_file} -> {target_file}")
            success_counts[category] += 1
        except Exception as e:
            error_message = f"{source_file} -> {target_file} (复制失败: {e})"
            skipped_files.append(error_message)
            raise DeployError(error_message) from e

    return success_counts, skipped_files


def run_generator(generator_dir: Path, protocol_file: str, output_dir: str) -> bool:
    """
    调用代码生成器生成 STM32 固件代码
    
    Args:
        generator_dir: generator.py 所在目录
        protocol_file: 协议定义文件路径
        output_dir: 输出目录路径
        
    Returns:
        bool: 生成成功返回 True
        
    Raises:
        CodeGenerationError: 生成失败时抛出
    """
    generator_script = generator_dir / "generator.py"
    
    if not generator_script.exists():
        raise CodeGenerationError(f"未找到代码生成器: {generator_script}")
    
    cmd = [
        sys.executable,
        str(generator_script),
        "--input", protocol_file,
        "--output-dir", output_dir,
    ]
    
    logger.info(f"调用代码生成器: {' '.join(cmd)}")
    
    try:
        result = subprocess.run(
            cmd,
            cwd=str(generator_dir),
            capture_output=True,
            text=True,
            encoding='utf-8'
        )
        
        if result.returncode != 0:
            error_msg = result.stderr or result.stdout or "未知错误"
            raise CodeGenerationError(f"代码生成失败:\n{error_msg}")
        
        logger.info("代码生成成功")
        return True
        
    except subprocess.SubprocessError as e:
        raise CodeGenerationError(f"执行代码生成器时出错: {e}")


def sync_ros2_package_outputs(mcu_comm_dir: Path, dry_run: bool = False) -> Dict[str, int]:
    """
    同步根包 mcu_comm 的受管输出到 ros2_package。

    Args:
        mcu_comm_dir: mcu_comm 根目录
        dry_run: 是否仅预览

    Returns:
        Dict[str, int]: 同步统计
    """
    ros2_package_dir = mcu_comm_dir / "ros2_package"
    synced_dirs = 0
    synced_files = 0

    if not ros2_package_dir.exists():
        raise DeployError(f"未找到 ros2_package 目录: {ros2_package_dir}")

    for relative_dir in ROS2_SYNC_DIRS:
        source_dir = mcu_comm_dir / relative_dir
        target_dir = ros2_package_dir / relative_dir
        if not source_dir.exists():
            continue
        if dry_run:
            logger.info(f"[预览] 将同步目录: {source_dir} -> {target_dir}")
            synced_dirs += 1
            continue
        target_dir.parent.mkdir(parents=True, exist_ok=True)
        shutil.copytree(source_dir, target_dir, dirs_exist_ok=True)
        logger.info(f"已同步目录: {source_dir} -> {target_dir}")
        synced_dirs += 1

    for relative_file in ROS2_SYNC_FILES:
        source_file = mcu_comm_dir / relative_file
        target_file = ros2_package_dir / relative_file
        if not source_file.exists():
            continue
        if dry_run:
            logger.info(f"[预览] 将同步文件: {source_file} -> {target_file}")
            synced_files += 1
            continue
        target_file.parent.mkdir(parents=True, exist_ok=True)
        shutil.copy2(source_file, target_file)
        logger.info(f"已同步文件: {source_file} -> {target_file}")
        synced_files += 1

    return {
        'ros2_dirs': synced_dirs,
        'ros2_files': synced_files,
    }


def validate_file(file_path: Path) -> Tuple[bool, str]:
    """
    验证文件有效性
    
    Args:
        file_path: 文件路径
        
    Returns:
        Tuple[bool, str]: (是否有效, 原因说明)
    """
    if not file_path.exists():
        return False, "文件不存在"
    
    if file_path.stat().st_size == 0:
        return False, "文件为空"
    
    suffix = file_path.suffix.lower()
    if suffix in MIN_FILE_CONTENT_PATTERNS:
        try:
            with open(file_path, 'r', encoding='utf-8') as f:
                content = f.read()
            
            for pattern in MIN_FILE_CONTENT_PATTERNS[suffix]:
                if not re.search(pattern, content):
                    return False, f"文件缺少必要内容 (pattern: {pattern})"
                    
        except Exception as e:
            return False, f"读取文件失败: {e}"
    
    return True, "有效"


def copy_files(
    source_dir: Path,
    target_dir: Path,
    files: List[str],
    dry_run: bool = False
) -> Tuple[int, int, List[str]]:
    """
    复制文件到目标目录
    
    Args:
        source_dir: 源目录
        target_dir: 目标目录
        files: 文件名列表
        dry_run: 预览模式，不实际复制
        
    Returns:
        Tuple[int, int, List[str]]: (成功数量, 跳过数量, 跳过的文件列表)
    """
    success_count = 0
    skip_count = 0
    skipped_files = []
    
    if not dry_run:
        target_dir.mkdir(parents=True, exist_ok=True)
    
    for filename in files:
        source_file = source_dir / filename
        target_file = target_dir / filename
        
        is_valid, reason = validate_file(source_file)
        
        if not is_valid:
            logger.warning(f"跳过文件 {filename}: {reason}")
            skip_count += 1
            skipped_files.append(f"{filename} ({reason})")
            continue
        
        if dry_run:
            logger.info(f"[预览] 将复制: {source_file} -> {target_file}")
            success_count += 1
        else:
            try:
                shutil.copy2(source_file, target_file)
                logger.info(f"已复制: {filename}")
                success_count += 1
            except Exception as e:
                logger.error(f"复制失败 {filename}: {e}")
                skip_count += 1
                skipped_files.append(f"{filename} (复制失败: {e})")
    
    return success_count, skip_count, skipped_files


def deploy(
    mcu_type: str,
    project_root: Path,
    skip_generate: bool = False,
    dry_run: bool = False
) -> Dict:
    """
    执行部署操作

    Args:
        mcu_type: MCU 类型
        project_root: 项目根目录
        skip_generate: 是否跳过代码生成
        dry_run: 预览模式

    Returns:
        Dict: 部署结果统计
    """
    mcu_comm_dir = project_root / "mcu_comm"
    generator_dir = mcu_comm_dir / "protocol_generator"
    firmware_dir = mcu_comm_dir / "stm32_firmware"
    user_dir = project_root / "USER"

    source_mcu_dir = firmware_dir / mcu_type
    if not source_mcu_dir.exists():
        raise DeployError(f"未找到 MCU 固件目录: {source_mcu_dir}")

    if not skip_generate:
        run_generator(
            generator_dir=generator_dir,
            protocol_file="protocol_definition.json",
            output_dir=".."
        )

    file_mappings = build_file_mappings(source_mcu_dir, user_dir)
    success_counts, skipped_files = copy_mapped_files(file_mappings, dry_run)
    ros2_sync_stats = sync_ros2_package_outputs(mcu_comm_dir, dry_run)

    stats = {
        'app_success': success_counts['APP'],
        'app_skip': 0,
        'comm_success': success_counts['Modules'],
        'comm_skip': 0,
        'ros2_dirs': ros2_sync_stats['ros2_dirs'],
        'ros2_files': ros2_sync_stats['ros2_files'],
        'skipped_files': skipped_files,
    }

    return stats


def print_summary(stats: Dict, dry_run: bool = False):
    """打印部署摘要"""
    total_success = stats['app_success'] + stats['comm_success'] + stats.get('ros2_dirs', 0) + stats.get('ros2_files', 0)
    total_skip = stats['app_skip'] + stats['comm_skip']
    
    mode = "[预览模式] " if dry_run else ""
    
    print("\n" + "=" * 60)
    print(f"{mode}部署完成摘要")
    print("=" * 60)
    print(f"APP 目录: 成功 {stats['app_success']} 个, 跳过 {stats['app_skip']} 个")
    print(f"comm_manager 目录: 成功 {stats['comm_success']} 个, 跳过 {stats['comm_skip']} 个")
    print(f"ros2_package 目录同步: 目录 {stats.get('ros2_dirs', 0)} 个, 文件 {stats.get('ros2_files', 0)} 个")
    print(f"总计: 成功 {total_success} 个, 跳过 {total_skip} 个")
    
    if stats['skipped_files']:
        print("\n跳过的文件:")
        for f in stats['skipped_files']:
            print(f"  - {f}")
    
    print("=" * 60)
    
    if total_success > 0 and total_skip == 0:
        logger.info("所有文件部署成功!")
    elif total_success > 0:
        logger.warning(f"部分文件部署成功，有 {total_skip} 个文件被跳过")
    else:
        logger.error("没有文件被成功部署")


def main():
    """主函数"""
    parser = argparse.ArgumentParser(
        description='MCU 代码部署脚本 - 根据开发板类型自动部署生成的代码',
        formatter_class=argparse.RawDescriptionHelpFormatter,
        epilog="""
示例:
    python deploy.py                    # 完整部署流程
    python deploy.py --skip-generate    # 跳过代码生成，仅部署
    python deploy.py --dry-run          # 预览模式，不实际复制文件
    python deploy.py --verbose          # 详细输出模式
        """
    )
    
    parser.add_argument(
        '--skip-generate',
        action='store_true',
        help='跳过代码生成步骤，仅执行文件部署'
    )
    
    parser.add_argument(
        '--dry-run',
        action='store_true',
        help='预览模式，显示将要执行的操作但不实际复制文件'
    )
    
    parser.add_argument(
        '-v', '--verbose',
        action='store_true',
        help='启用详细日志输出'
    )
    
    args = parser.parse_args()
    
    if args.verbose:
        logging.getLogger().setLevel(logging.DEBUG)
    
    project_root = get_project_root()
    robot_def_path = project_root / "USER" / "APP" / "robot_def.h"
    
    try:
        mcu_type = parse_board_type(robot_def_path)
        
        stats = deploy(
            mcu_type=mcu_type,
            project_root=project_root,
            skip_generate=args.skip_generate,
            dry_run=args.dry_run
        )
        
        print_summary(stats, args.dry_run)
        
        if stats['app_success'] + stats['comm_success'] == 0:
            sys.exit(1)
        
        sys.exit(0)
        
    except BoardTypeParseError as e:
        logger.error(f"开发板类型解析错误: {e}")
        sys.exit(1)
    except CodeGenerationError as e:
        logger.error(f"代码生成错误: {e}")
        sys.exit(1)
    except DeployError as e:
        logger.error(f"部署错误: {e}")
        sys.exit(1)
    except Exception as e:
        logger.exception(f"未知错误: {e}")
        sys.exit(1)


if __name__ == '__main__':
    main()
