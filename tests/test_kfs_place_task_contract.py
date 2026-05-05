from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
KFS_PLACE_TASK_C = ROOT / "USER/APP/kfs_place_task.c"
KFS_PLACE_TASK_H = ROOT / "USER/APP/kfs_place_task.h"
KFS_UART_CMD_C = ROOT / "USER/APP/kfs_uart_cmd.c"
ROBOT_C = ROOT / "USER/APP/robot.c"


def _uncommented(source: str) -> str:
    return "\n".join(
        line for line in source.splitlines()
        if not line.lstrip().startswith("//")
    )


def test_kfs_place_task_public_api_exists():
    header = KFS_PLACE_TASK_H.read_text(encoding="utf-8")

    assert "void KfsPlaceTaskInit(void);" in header
    assert "void KfsPlaceTask(void);" in header
    assert "uint8_t KfsPlaceTaskTriggerFirstStart(void);" in header
    assert "uint8_t KfsPlaceTaskTriggerSecondStart(void);" in header
    assert "uint8_t KfsPlaceTaskTriggerRelease(void);" in header


def test_kfs_place_task_uses_expected_start_gates_and_finish_states():
    source = KFS_PLACE_TASK_C.read_text(encoding="utf-8")

    assert "KFS_TASK_FLOW_STATE_PICK_SECOND_KFS_DONE" in source
    assert "KFS_TASK_FLOW_STATE_PLACE_FIRST_KFS_DONE" in source
    assert "KFS_TASK_FLOW_STATE_PLACE_SECOND_KFS_DONE" in source
    assert "KfsPlaceTaskCanTriggerFirstStart" in source
    assert "KfsPlaceTaskCanTriggerSecondStart" in source
    assert "KfsPlaceTaskCanTriggerRelease" in source
    assert "KFS_PLACE_JOB_FIRST" in source
    assert "KFS_PLACE_JOB_SECOND" in source


def test_kfs_place_task_test_delay_mode_defaults_enabled():
    source = KFS_PLACE_TASK_C.read_text(encoding="utf-8")

    assert "#define KFS_PLACE_FIRST_TEST_MODE            1U" in source
    assert "#define KFS_PLACE_SECOND_TEST_MODE           1U" in source
    assert "#define KFS_PLACE_RELEASE_TEST_MODE          1U" in source
    assert "#define KFS_PLACE_TEST_SIGNAL_DELAY_MS       1000U" in source
    assert "#define KFS_PLACE_MID_ROTATE_DELAY_MS        1000U" in source
    assert "static TickType_t s_kfsPlaceIdleEntryTick = 0U;" in source
    assert "static TickType_t s_kfsPlaceStateEntryTick = 0U;" in source
    assert "KfsPlaceTaskDelayElapsed" in source


def test_kfs_place_task_delays_after_telescope_reaches_mid_before_rotate():
    source = KFS_PLACE_TASK_C.read_text(encoding="utf-8")

    assert "KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY" in source
    assert "KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME" in source
    assert "KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME" in source
    assert "KFS_PLACE_MID_ROTATE_DELAY_MS" in source

    mid_wait = source.index("case KFS_PLACE_STATE_WAIT_TELESCOPE_TO_MID:")
    mid_delay = source.index("KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY", mid_wait)
    move_mid_home = source.index("KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME", mid_delay)
    wait_mid_home = source.index("KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME", move_mid_home)
    rotate_move = source.index("KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT", wait_mid_home)
    delay_block = source[mid_delay:move_mid_home]
    move_home_block = source[move_mid_home:wait_mid_home]
    wait_home_block = source[wait_mid_home:rotate_move]

    assert "KfsPlaceTaskDelayElapsed(s_kfsPlaceStateEntryTick" in delay_block
    assert "KFS_PLACE_MID_ROTATE_DELAY_MS" in delay_block
    assert "MechanismMotorSetTelescopePositionRad(MECHANISM_TELESCOPE_MIN_POS_RAD)" in move_home_block
    assert "KfsPlaceTaskIsTelescopeAtTarget(MECHANISM_TELESCOPE_MIN_POS_RAD)" in wait_home_block


def test_kfs_place_task_test_delay_auto_advances_signal_waits():
    source = KFS_PLACE_TASK_C.read_text(encoding="utf-8")

    first_test_branch = source.index("KFS_PLACE_FIRST_TEST_MODE != 0U")
    first_auto_start = source.index("KfsPlaceTaskStartJob(KFS_PLACE_JOB_FIRST)", first_test_branch)
    first_block = source[first_test_branch:first_auto_start]
    assert "KFS_PLACE_TEST_SIGNAL_DELAY_MS" in first_block
    assert "KfsPlaceTaskDelayElapsed(s_kfsPlaceIdleEntryTick" in first_block

    second_test_branch = source.index("KFS_PLACE_SECOND_TEST_MODE != 0U")
    second_auto_start = source.index("KfsPlaceTaskStartJob(KFS_PLACE_JOB_SECOND)", second_test_branch)
    second_block = source[second_test_branch:second_auto_start]
    assert "KFS_PLACE_TEST_SIGNAL_DELAY_MS" in second_block
    assert "KfsPlaceTaskDelayElapsed(s_kfsPlaceIdleEntryTick" in second_block

    wait_release = source.index("case KFS_PLACE_STATE_WAIT_RELEASE:")
    vacuum_off = source.index("KFS_PLACE_STATE_VACUUM_OFF", wait_release)
    release_block = source[wait_release:vacuum_off]
    assert "KFS_PLACE_RELEASE_TEST_MODE != 0U" in release_block
    assert "KFS_PLACE_TEST_SIGNAL_DELAY_MS" in release_block
    assert "KfsPlaceTaskDelayElapsed(s_kfsPlaceStateEntryTick" in release_block


def test_kfs_place_task_contains_confirmed_sequence():
    source = KFS_PLACE_TASK_C.read_text(encoding="utf-8")

    sequence = [
        "KFS_PLACE_STATE_VACUUM_ON",
        "VacuumPumpOn();",
        "KFS_PLACE_STATE_MOVE_TELESCOPE_TO_MID",
        "KFS_PLACE_TELESCOPE_MID_POS_RAD",
        "KFS_PLACE_STATE_WAIT_TELESCOPE_MID_DELAY",
        "KFS_PLACE_MID_ROTATE_DELAY_MS",
        "KFS_PLACE_STATE_MOVE_TELESCOPE_MID_TO_HOME",
        "MECHANISM_TELESCOPE_MIN_POS_RAD",
        "KFS_PLACE_STATE_WAIT_TELESCOPE_MID_TO_HOME",
        "KFS_PLACE_STATE_MOVE_ROTATE_TO_INIT",
        "KFS_PLACE_ROTATE_INIT_POS_A_RAD",
        "KFS_PLACE_STATE_MOVE_TELESCOPE_TO_END",
        "MECHANISM_TELESCOPE_MAX_POS_RAD",
        "KFS_PLACE_STATE_WAIT_RELEASE",
        "xSemaphoreTake(s_kfsPlaceReleaseSemaphore, 0U)",
        "KFS_PLACE_STATE_VACUUM_OFF",
        "VacuumPumpOff();",
        "KFS_PLACE_STATE_MOVE_TELESCOPE_TO_HOME",
        "MECHANISM_TELESCOPE_MIN_POS_RAD",
        "KFS_PLACE_STATE_MOVE_ROTATE_TO_END",
        "KFS_PLACE_ROTATE_END_POS_A_RAD",
    ]

    last_pos = -1
    for token in sequence:
        pos = source.find(token, last_pos + 1)
        assert pos != -1, token
        last_pos = pos

    second_done_pos = source.index("KFS_PLACE_JOB_SECOND")
    rotate_restore_pos = source.index("KFS_PLACE_STATE_MOVE_ROTATE_TO_END")
    assert second_done_pos < rotate_restore_pos


def test_kfs_uart6_decodes_kfs_place_commands_from_task_context():
    source = KFS_UART_CMD_C.read_text(encoding="utf-8")
    process_pos = source.index("void KfsUartCmdProcess(void)")
    decode_pos = source.index("void KfsUartCmdDecode(const uint8_t *data, uint16_t len)")
    rx_callback = source[
        source.index("static void KfsUartCmdRxCallback"):
        source.index("static void KfsUartCmdPushBytesFromISR")
    ]

    assert '#include "kfs_place_task.h"' in source
    assert '"RC0011R1"' in source
    assert '"RC0012R1"' in source
    assert '"RC0013R1"' in source
    assert "KfsPlaceTaskTriggerFirstStart()" in source
    assert "KfsPlaceTaskTriggerSecondStart()" in source
    assert "KfsPlaceTaskTriggerRelease()" in source
    assert "KfsUartCmdDecode(&data, 1U)" in source[process_pos:decode_pos]
    assert "KfsPlaceTaskTriggerFirstStart()" not in rx_callback
    assert "KfsPlaceTaskTriggerSecondStart()" not in rx_callback
    assert "KfsPlaceTaskTriggerRelease()" not in rx_callback


def test_robot_initializes_and_ticks_kfs_place_task_after_uart_decode():
    source = ROBOT_C.read_text(encoding="utf-8")
    uncommented = _uncommented(source)

    assert '#include "kfs_place_task.h"' in source
    assert "KfsPlaceTaskInit();" in source
    assert "KfsPlaceTask();" in source
    assert source.index("KfsTaskInit();") < source.index("KfsPlaceTaskInit();")
    assert source.index("KfsPlaceTaskInit();") < source.index("KfsUartCmdInit();")
    assert uncommented.index("KfsUartCmdProcess();") < uncommented.index("KfsTask();")
    assert uncommented.index("KfsTask();") < uncommented.index("KfsPlaceTask();")
