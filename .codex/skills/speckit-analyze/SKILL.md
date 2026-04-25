---
name: speckit-analyze
description: Perform read-only consistency and quality analysis across spec.md, plan.md, and tasks.md. Use after tasks generation and before implementation to detect coverage gaps and constitution conflicts.
---

# Speckit Analyze

## Overview

Run non-destructive analysis to detect contradictions, ambiguity, missing coverage, and constitution violations.

## Workflow

1. Run `.specify/scripts/bash/check-prerequisites.sh --json --require-tasks --include-tasks` once.
2. Resolve absolute artifact paths:
- `spec.md`
- `plan.md`
- `tasks.md`
- `.specify/memory/constitution.md`
3. Load minimal relevant sections from each artifact.
4. Build internal models:
- Requirements inventory
- User-story/action inventory
- Task-to-requirement coverage map
- Constitution principle set
5. Run detection passes:
- Duplication
- Ambiguity/placeholders
- Underspecification
- Constitution alignment
- Coverage gaps
- Cross-file inconsistency
6. Assign severity (CRITICAL/HIGH/MEDIUM/LOW).
7. Produce a Markdown report only; do not modify files.
8. Include coverage summary, metrics, and explicit next actions.
9. Offer remediation proposal, but apply nothing unless explicitly requested.

## Hard Rules

- This skill is read-only.
- Constitution MUST-level conflicts are always CRITICAL.
- If required artifacts are missing, stop and redirect to prerequisite skills.

## References

- Legacy prompt details: `references/legacy_prompt.md`
