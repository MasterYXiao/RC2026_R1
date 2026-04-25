"""
文 件 名: test_chassis_mecanum_refactor_contract.py
作    者: Codex
生成日期: 2026-04-09
功能描述: 约束底盘重构后只保留 5 文件收口，并直接使用 chassis_parameter_struct + M3508 麦轮实现
补    充: 防止 Context/Ops/Adapter/Task 分层在后续再次回流
"""

from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
CHASSIS_DIR = ROOT / "USER/APP/chassis"
CHASSIS_C = CHASSIS_DIR / "chassis.c"
CHASSIS_H = CHASSIS_DIR / "chassis.h"
MECANUM_C = CHASSIS_DIR / "chassis_mecanum_o.c"
MECANUM_H = CHASSIS_DIR / "chassis_mecanum_o.h"
ROBOT_CMD_C = ROOT / "USER/APP/cmd/robot_cmd.c"


def test_chassis_directory_must_only_keep_requested_files():
    allowed = {
        "chassis.c",
        "chassis.h",
        "chassis_def.h",
        "chassis_mecanum_o.c",
        "chassis_mecanum_o.h",
    }
    actual = {path.name for path in CHASSIS_DIR.iterdir() if path.is_file()}

    assert actual == allowed
    assert not (CHASSIS_DIR / "motor_adapter").exists()


def test_chassis_header_must_not_keep_context_or_ops_layer():
    source = CHASSIS_H.read_text(encoding="utf-8")

    assert "typedef struct ChassisContext" not in source
    assert "ChassisContext_t" not in source
    assert "ChassisOps_t" not in source
    assert "ChassisMotorAdapterRuntime_t" not in source
    assert '#include "motor_adapter/chassis_motor_adapter.h"' not in source
    assert "extern chassis_parameter_struct chassis_parameter;" in source


def test_chassis_source_must_inline_odom_task_not_include_old_split_files():
    source = CHASSIS_C.read_text(encoding="utf-8")

    assert '#include "chassis_task.h"' not in source
    assert '#include "chassis_ops.h"' not in source
    assert "void ChassisOdomTask(void)" in source
    assert "ChassisContext" not in source
    assert "ChassisGetMapOdomSnapshot" not in source
    assert "ChassisGetOdomSnapshotPair" not in source


def test_chassis_source_must_keep_frame_switch_and_speed_direction_resolution():
    source = CHASSIS_C.read_text(encoding="utf-8")

    assert "CHASSIS_VELOCITY_FRAME_WORLD" in source
    assert "CHASSIS_VELOCITY_FRAME_BODY" in source
    assert "ctrl->speed_mps" in source
    assert "ctrl->direction_cdeg" in source
    assert "ctrl->yaw_rate_radps" in source
    assert "cosf(" in source
    assert "sinf(" in source


def test_chassis_source_must_not_read_system_status_feedback_bits_as_control_input():
    source = CHASSIS_C.read_text(encoding="utf-8")
    header = CHASSIS_H.read_text(encoding="utf-8")

    assert "g_system_status.status_bytes" not in source
    assert "chassis_get_system_status_bits" not in source
    assert "Chassis_Set.heading_mode" in source
    assert "uint8_t heading_mode;" in header


def test_robot_cmd_motion_status_must_publish_from_chassis_parameter_mirror():
    source = ROBOT_CMD_C.read_text(encoding="utf-8")
    match = re.search(r"static void RobotCmdRefreshMotionStatus\(void\)\s*\{.*?\n\}", source, re.S)

    assert match is not None
    body = match.group(0)

    assert "chassis_parameter.ctrl_mode" in body
    assert "chassis_parameter.Chassis_Set.heading_mode" in body
    assert "chassis_parameter.Chassis_Set.velocity_frame" in body


def test_mecanum_source_must_use_direct_m3508_init_and_direct_feedback():
    source = MECANUM_C.read_text(encoding="utf-8")

    assert "DJIMotorInit(&cfg)" in source
    assert "cfg.motor_type = M3508;" in source
    assert "cfg.can_init_config.tx_id = (uint32_t)(i + 1U);" in source
    assert "DJIMotorSetRef(" in source
    assert "motor_adapter" not in source
    assert "ChassisContext" not in source
    assert "fb.out.pos_rad" in source
    assert "fb.out.vel_radps" in source
    assert "s_chassis_mecanum_position_base_deg" not in source


def test_mecanum_source_must_compute_body_odom_from_forward_kinematics():
    source = MECANUM_C.read_text(encoding="utf-8")

    assert "ChassisModelMecanumOForwardKinematics(delta_m[IDX_FL]" in source
    assert "ChassisModelMecanumOForwardKinematics(wheel_speed_mps[IDX_FL]" in source
    assert "body_dx" in source
    assert "body_dy" in source
    assert "body_vx" in source
    assert "body_vy" in source


def test_mecanum_inverse_formula_contract_keeps_current_o_model_mapping():
    source = MECANUM_C.read_text(encoding="utf-8")
    match = re.search(r"void ChassisModelMecanumOInverseKinematics\(.*?\n\}", source, re.S)

    assert match is not None
    body = re.sub(r"\s+", "", match.group(0))

    assert "w_term=DEG_TO_RAD(yaw_rate_degps)*(Rx+Ry);" in body
    assert "out_wheel->left_front_wheel=vx-vy-w_term;" in body
    assert "out_wheel->right_front_wheel=vx+vy+w_term;" in body
    assert "out_wheel->left_rear_wheel=vx+vy-w_term;" in body
    assert "out_wheel->right_rear_wheel=vx-vy+w_term;" in body
