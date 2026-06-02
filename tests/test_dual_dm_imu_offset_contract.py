from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
KFS_CFG_H = ROOT / "USER/APP/kfs_cfg.h"
DUAL_DM_MOTOR_CTRL_C = ROOT / "USER/APP/dual_dm_motor_ctrl.c"
ROBOT_C = ROOT / "USER/APP/robot.c"
ROBOT_TASK_H = ROOT / "USER/APP/robot_task.h"


def test_kfs_cfg_exposes_imu_offset_compensation_macros():
    header = KFS_CFG_H.read_text(encoding="utf-8")

    assert "#define IMU_OFFSET" in header
    assert "#define KFS_IMU_ROLL_TO_MOTOR_RAD_PER_DEG" in header
    assert "#define MANUAL_OFFSET" in header
    assert "#define KFS_MANUAL_OFFSET_STEP_RAD" in header


def test_dual_dm_motor_ctrl_uses_roll_offset_when_enabled():
    source = DUAL_DM_MOTOR_CTRL_C.read_text(encoding="utf-8")

    assert '#include "IMU.h"' in source
    assert '#include "kfs_cfg.h"' in source
    assert "static float s_imuPitchOffsetRad = 0.0f;" in source
    assert "BMI088TryGetLatestFrame(&latest_frame)" in source
    assert "target_roll_deg - latest_frame.euler_data.roll" in source
    assert "KFS_IMU_ROLL_TO_MOTOR_RAD_PER_DEG" in source
    assert "motor_a_pos_rad += s_imuPitchOffsetRad;" in source
    assert "motor_b_pos_rad -= s_imuPitchOffsetRad;" in source
    assert "static float s_manualOffsetRad = 0.0f;" in source
    assert "motor_a_pos_rad += manual_offset_rad;" in source
    assert "motor_b_pos_rad -= manual_offset_rad;" in source
    assert "uint8_t DualDMMotorCtrlApplyManualOffset(float manual_offset_rad)" in source
    assert "void DualDMMotorCtrlSetDualPos(float motor_a_pos_rad," in source
    assert "s_imuPitchOffsetReady = 1U;" not in source


def test_kfs_cfg_exposes_manual_offset_uart_commands():
    header = KFS_CFG_H.read_text(encoding="utf-8")

    assert '#define KFS_UART_CMD_MANUAL_OFFSET_PLUS_STR   "RCC013R1"' in header
    assert '#define KFS_UART_CMD_MANUAL_OFFSET_MINUS_STR  "RCC023R1"' in header


def test_kfs_cfg_exposes_separate_init_and_end_roll_targets():
    header = KFS_CFG_H.read_text(encoding="utf-8")

    assert "#define KFS_IMU_INIT_TARGET_ROLL_DEG" in header
    assert "#define KFS_IMU_END_TARGET_ROLL_DEG" in header
    assert "#define KFS_IMU_TARGET_ROLL_DEG" not in header


def test_rscf_c_initializes_and_starts_bmi088_publish_chain():
    robot_source = ROBOT_C.read_text(encoding="utf-8")
    robot_task_header = ROBOT_TASK_H.read_text(encoding="utf-8")

    assert "SaberInit();" in robot_source
    assert "StartSaberImuTopicTask" in robot_task_header
    assert 'saberImuTopicTaskHandle = osThreadNew(StartSaberImuTopicTask' in robot_task_header
