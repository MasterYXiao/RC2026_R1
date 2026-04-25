"""
文 件 名: test_dji_manual_feedback_contract.py
作    者: Codex
生成日期: 2026-04-09
功能描述: 约束 DJI 反馈换算遵循当前已核定的手册口径
"""

import re
from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
DJI_MOTOR_C = ROOT / "USER/Modules/motor/DJImotor/dji_motor.c"


def test_dji_torque_constant_defaults_follow_motor_manual():
    source = DJI_MOTOR_C.read_text(encoding="utf-8")

    assert "case M3508:" in source
    assert "return 0.3f / 1000.0f;" in source
    assert "case M2006:" in source
    assert "return 0.18f / 1000.0f;" in source
    assert "case GM6020:" in source
    assert "return 0.0f;" in source
    assert "return 0.000741f;" in source


def test_dji_temperature_decode_follows_controller_manual_layout():
    source = DJI_MOTOR_C.read_text(encoding="utf-8")

    assert "static uint8_t DJIMotorDecodeTemperature" in source
    assert "case M3508:" in source and "return rx_buff[6];" in source
    assert "case GM6020:" in source and "return rx_buff[7];" in source
    assert "case M2006:" in source and "return 0U;" in source


def test_gm6020_raw_torque_current_mode_uses_safe_limit():
    source = DJI_MOTOR_C.read_text(encoding="utf-8")

    assert "#define DJI_GM6020_RAW_CURRENT_SAFE_LIMIT    (25000.0f)" in source
    assert "return DJIMotorFloorToInt16WithLimit(control_output, DJI_GM6020_RAW_CURRENT_SAFE_LIMIT);" in source
    assert "if ((motor_setting->close_loop_type & CURRENT_LOOP) && (DJIMotorUsesRawTorqueCurrent(motor) == 0U))" in source
    assert "cur_ma = 0.0f;" in source


def test_dji_speed_ref_limit_uses_rotor_limit_and_actual_ratio():
    source = DJI_MOTOR_C.read_text(encoding="utf-8")
    match = re.search(r"if \(\(motor_setting->close_loop_type & SPEED_LOOP\).*?\n\}", source, re.S)

    assert "#define DJI_M3508_MAX_ROTOR_SPEED_RPM        (9000.0f)" in source
    assert "#define DJI_M2006_MAX_ROTOR_SPEED_RPM        (16000.0f)" in source
    assert "static float DJIMotorGetRotorSpeedLimitRadps" in source
    assert "static float DJIMotorGetOutputSpeedLimitRadps" in source
    assert "return UnitRotorToOutputVelRadps(rotor_limit_radps, motor->phy_cfg.ratio);" in source
    assert "pid_ref = DJIMotorClampSpeedRef(motor, pid_ref);" in source
    assert match is not None
    assert "pid_ref = DJIMotorClampSpeedRef(motor, pid_ref);" in match.group(0)
    assert "pid_ref = PIDCalculate(&motor_controller->speed_PID, pid_measure, pid_ref);" in match.group(0)
