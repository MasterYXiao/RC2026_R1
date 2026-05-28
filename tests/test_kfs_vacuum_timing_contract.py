from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
KFS_TASK_C = ROOT / "USER/APP/kfs_task.c"


def _extract_case_block(source: str, case_label: str) -> str:
    marker = f"case {case_label}:"
    start = source.index(marker)
    rest = source[start:]

    next_case = rest.find("\n    case ", len(marker))
    default_case = rest.find("\n    default:", len(marker))

    end_candidates = [idx for idx in (next_case, default_case) if idx != -1]
    end = min(end_candidates) if end_candidates else len(rest)
    return rest[:end]


def test_kfs_vacuum_starts_when_telescope_moves_to_end():
    source = KFS_TASK_C.read_text(encoding="utf-8")

    move_block = _extract_case_block(source, "KFS_STATE_MOVE_TELESCOPE_TO_END")
    wait_block = _extract_case_block(source, "KFS_STATE_WAIT_TELESCOPE_TO_END")

    assert "VacuumPumpOn();" in move_block
    assert "KfsTaskSetState(KFS_STATE_WAIT_TELESCOPE_TO_END);" in move_block
    assert "KfsTaskSetState(KFS_STATE_WAIT_VACUUM_ATTACHED);" in wait_block
    assert "KFS_STATE_VACUUM_ON" not in source
