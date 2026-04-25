---
name: speckit-workflow
description: Entry-point router for Speckit spec-driven development in this repository. Use when deciding which Speckit skill to run next across specify, clarify, plan, tasks, analyze, implement, checklist, and constitution.
---

# Speckit Workflow

## Overview

Use this skill to route work to the correct Speckit sub-skill based on current artifacts and intent.

## Routing

- Start from a new feature idea: use `$speckit-specify`.
- Reduce ambiguity in an existing spec: use `$speckit-clarify`.
- Produce design artifacts (`plan.md`, `research.md`, `data-model.md`, `contracts/`, `quickstart.md`): use `$speckit-plan`.
- Convert design to executable `tasks.md`: use `$speckit-tasks`.
- Run read-only cross-artifact quality checks: use `$speckit-analyze`.
- Execute `tasks.md` and implement in phases: use `$speckit-implement`.
- Generate requirement-writing quality checklists: use `$speckit-checklist`.
- Update constitutional rules and sync governance: use `$speckit-constitution`.

## Artifact-Aware Entry Points

- If no active feature branch/spec exists: run `$speckit-specify` first.
- If `spec.md` exists but has unclear scope/acceptance rules: run `$speckit-clarify`.
- If `spec.md` is stable and no `plan.md`: run `$speckit-plan`.
- If `plan.md` exists and no `tasks.md`: run `$speckit-tasks`.
- If `tasks.md` exists and you need quality checks before coding: run `$speckit-analyze`.
- If `tasks.md` is approved for execution: run `$speckit-implement`.

## Notes

- Execute repository workflow commands from repo root.
- Treat `.specify/scripts/bash/*.sh` and `.specify/templates/*.md` as source of truth.
- Treat `.specify/specs/<feature-id>/` as the only canonical spec artifact root.
- `speckit.taskstoissues` is intentionally excluded from this migration.

## References

- Excluded legacy prompt: `references/excluded_taskstoissues.md`
