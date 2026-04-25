"""
文 件 名: test_chassis_drive_target_units_contract.py
作    者: Xuan
生成日期: 2026-04-08
功能描述: 约束底盘驱动轮目标速度必须使用输出轴单位，不能把减速比重复乘进速度环参考
补    充: 防止 0.5m/s 指令被放大到接近 M3508 最大转速
"""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
CHASSIS_MECANUM_O_C = ROOT / "USER/APP/chassis/chassis_mecanum_o.c"


def test_mecanum_o_drive_speed_helper_must_not_multiply_wheel_ratio():
    source = CHASSIS_MECANUM_O_C.read_text(encoding="utf-8")
    match = re.search(r"float ChassisModelMecanumOWheelLinearSpeedToMotorRpm\(.*?\n\}", source, re.S)

    assert match is not None
    body = match.group(0)

    assert "WHEEL_MOTOR_RATIO" not in body
