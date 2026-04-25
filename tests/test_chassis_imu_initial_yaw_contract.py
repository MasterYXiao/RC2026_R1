"""
文 件 名: test_chassis_imu_initial_yaw_contract.py
作    者: Xuan
生成日期: 2026-04-08
功能描述: 约束底盘 IMU 首帧 yaw 必须保留原始姿态值，只在后续做跨 ±180° 的圈数展开
补    充: 防止上电后将首帧姿态强行归零，破坏世界系偏航语义
"""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CHASSIS_C = ROOT / "USER/APP/chassis/chassis.c"


def test_first_imu_yaw_frame_must_keep_raw_value():
    source = CHASSIS_C.read_text(encoding="utf-8")
    match = re.search(r"if \(yaw_initialized == 0U\)\s*\{.*?\n\s*\}", source, re.S)

    assert match is not None
    body = match.group(0)

    assert "continuous_yaw_deg = raw_yaw_deg;" in body
    assert "continuous_yaw_deg = 0.0f;" not in body


def test_subsequent_imu_yaw_frames_must_still_unwrap_across_180():
    source = CHASSIS_C.read_text(encoding="utf-8")
    match = re.search(r"void ChassisUpdateImuStateLegacy\(void\)\s*\{.*?\n\}", source, re.S)

    assert match is not None
    body = match.group(0)

    assert "delta_yaw_deg = raw_yaw_deg - last_raw_yaw_deg;" in body
    assert "if (delta_yaw_deg > 180.0f)" in body
    assert "delta_yaw_deg -= 360.0f;" in body
    assert "else if (delta_yaw_deg < -180.0f)" in body
    assert "delta_yaw_deg += 360.0f;" in body
