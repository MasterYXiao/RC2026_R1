from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
KFS_CFG_H = ROOT / "USER/APP/kfs_cfg.h"
DUAL_DM_MOTOR_CTRL_C = ROOT / "USER/APP/dual_dm_motor_ctrl.c"


def test_kfs_cfg_exposes_imu_offset_compensation_macros():
    header = KFS_CFG_H.read_text(encoding="utf-8")

    assert "#define IMU_OFFSET" in header
    assert "#define KFS_IMU_PITCH_TO_MOTOR_RAD_PER_DEG" in header


def test_dual_dm_motor_ctrl_uses_boot_pitch_offset_when_enabled():
    source = DUAL_DM_MOTOR_CTRL_C.read_text(encoding="utf-8")

    assert '#include "IMU.h"' in source
    assert '#include "kfs_cfg.h"' in source
    assert "static float s_imuPitchOffsetRad = 0.0f;" in source
    assert "BMI088TryGetLatestFrame(&latest_frame)" in source
    assert "target_pitch_deg - latest_frame.euler_data.pitch" in source
    assert "KFS_IMU_PITCH_TO_MOTOR_RAD_PER_DEG" in source
    assert "motor_a_pos_rad += s_imuPitchOffsetRad;" in source
    assert "motor_b_pos_rad -= s_imuPitchOffsetRad;" in source
    assert "s_imuPitchOffsetReady = 1U;" not in source


def test_kfs_cfg_exposes_separate_init_and_end_pitch_targets():
    header = KFS_CFG_H.read_text(encoding="utf-8")

    assert "#define KFS_IMU_INIT_TARGET_PITCH_DEG" in header
    assert "#define KFS_IMU_END_TARGET_PITCH_DEG" in header
    assert "#define KFS_IMU_TARGET_PITCH_DEG" not in header
