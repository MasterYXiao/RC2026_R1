---
name: speckit-plan
description: Generate implementation design artifacts from an approved spec using .specify plan workflow. Use when spec.md is ready and you need plan.md, research.md, model/contracts, and quickstart outputs.
---

# Speckit Plan

## Overview

Produce technical planning artifacts and constitution-gated design decisions before task generation.

## Workflow

1. Run `.specify/scripts/bash/setup-plan.sh --json` from repo root.
2. Parse output fields:
- `FEATURE_SPEC`
- `IMPL_PLAN`
- `SPECS_DIR`
- `BRANCH`
3. Load context:
- `FEATURE_SPEC`
- `.specify/memory/constitution.md`
- `.specify/templates/plan-template.md`
4. Fill `plan.md` sections with explicit decisions; mark unknowns as `NEEDS CLARIFICATION` in technical context.
5. Complete constitution check and gate decisions before design work.
6. Phase 0: write `research.md` and resolve all `NEEDS CLARIFICATION` items.
7. Phase 1: produce:
- `data-model.md`
- `contracts/` artifacts (when external interface exists)
- `quickstart.md`
8. Update agent context via `.specify/scripts/bash/update-agent-context.sh codex`.
9. Re-check constitution alignment after design outputs.
10. Stop at planning output boundary and recommend next step `$speckit-tasks`.

## Hard Rules

- Use absolute paths from script outputs.
- Error out on unresolved critical clarifications.
- Do not skip constitution checks.

## References

- Legacy prompt details: `references/legacy_prompt.md`
