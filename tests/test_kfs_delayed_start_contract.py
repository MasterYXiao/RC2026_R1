from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
ROBOT_C = ROOT / "USER/APP/robot.c"


def test_kfs_task_must_be_delayed_two_seconds_after_robot_task_start():
    source = ROBOT_C.read_text(encoding="utf-8")

    assert "#define ROBOT_KFS_START_DELAY_MS            2000U" in source
    assert "static uint32_t s_robot_task_start_ms = 0U;" in source
    assert "if (s_robot_task_start_ms == 0U)" in source
    assert "(uint32_t)(DWT_GetTimeline_ms() - s_robot_task_start_ms) >= ROBOT_KFS_START_DELAY_MS" in source
    assert "KfsTask();" in source
