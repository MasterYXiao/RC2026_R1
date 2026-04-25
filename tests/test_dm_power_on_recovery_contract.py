from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
MECHANISM_MOTOR_C = ROOT / "USER/APP/mechanism_motor.c"


def test_dm_offline_motors_must_retry_enable_after_power_on():
    source = MECHANISM_MOTOR_C.read_text(encoding="utf-8")

    assert "#define MECHANISM_DM_ENABLE_RETRY_MS" in source
    assert "static uint32_t s_dm_enable_retry_ms[MECHANISM_DM4340_COUNT] = {0U};" in source
    assert "static void MechanismMotorRetryDmEnable(void)" in source
    assert "DMMotorDevEnable(s_dm_motor[i]);" in source
    assert "MechanismMotorRetryDmEnable();" in source
