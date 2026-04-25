---
name: speckit-implement
description: Execute tasks.md in dependency-respecting phases and track completion. Use when tasks.md is approved and you need end-to-end implementation with checklist gating and progress updates.
---

# Speckit Implement

## Overview

Execute implementation from `tasks.md` while enforcing checklist gates, dependency order, and task completion tracking.

## Workflow

1. Run `.specify/scripts/bash/check-prerequisites.sh --json --require-tasks --include-tasks`.
2. If `FEATURE_DIR/checklists/` exists, compute completion table:
- total
- completed
- incomplete
3. If any checklist is incomplete, ask whether to proceed; stop on negative response.
4. Load implementation context:
- required: `tasks.md`, `plan.md`
- optional: `data-model.md`, `contracts/`, `research.md`, `quickstart.md`
5. Verify/setup ignore files based on repository/tooling context.
6. Parse tasks and execute phase by phase with dependency handling.
7. Respect `[P]` markers for parallelizable work where safe.
8. Mark completed tasks as `[X]` in `tasks.md`.
9. Halt on non-parallel blocking failures and provide error context.
10. Validate final state against spec + plan + tests, then report summary.

## Hard Rules

- Do not skip checklist gate handling.
- Do not ignore dependency ordering.
- Keep task file status synchronized with executed work.

## References

- Legacy prompt details: `references/legacy_prompt.md`
