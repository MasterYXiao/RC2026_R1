---
name: speckit-tasks
description: Generate actionable dependency-ordered tasks.md from spec and plan artifacts. Use when plan.md exists and implementation work must be decomposed into independently testable user-story phases.
---

# Speckit Tasks

## Overview

Create executable `tasks.md` grouped by user story, preserving dependency order and independent testability.

## Workflow

1. Run `.specify/scripts/bash/check-prerequisites.sh --json`.
2. Parse `FEATURE_DIR` and `AVAILABLE_DOCS`.
3. Load required artifacts:
- `plan.md`
- `spec.md`
4. Load optional artifacts when present:
- `data-model.md`
- `contracts/`
- `research.md`
- `quickstart.md`
5. Generate tasks in priority order by user story (P1, P2, P3...).
6. Follow strict task line format:
- `- [ ] T### [P?] [US#?] Description with file path`
7. Create phases:
- Phase 1 Setup
- Phase 2 Foundational blocking prerequisites
- Phase 3+ per user story
- Final polish/cross-cutting phase
8. Include dependency graph, parallel opportunities, and MVP-first strategy.
9. Write to `tasks.md` using `.specify/templates/tasks-template.md` structure.
10. Report counts per story, total tasks, and readiness for `$speckit-analyze` or `$speckit-implement`.

## Hard Rules

- Tests are optional unless explicitly requested.
- Every user story phase must be independently testable.
- Do not emit malformed task checklist lines.

## References

- Legacy prompt details: `references/legacy_prompt.md`
