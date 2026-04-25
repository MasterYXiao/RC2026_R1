---
name: speckit-checklist
description: Create domain-focused requirement-quality checklists (not implementation test plans) for the active feature. Use when you need to validate requirement completeness, clarity, consistency, and measurability.
---

# Speckit Checklist

## Overview

Generate checklists that test the quality of written requirements, not runtime implementation behavior.

## Workflow

1. Run `.specify/scripts/bash/check-prerequisites.sh --json`.
2. Parse `FEATURE_DIR` and available docs.
3. Clarify intent with up to 3 high-impact questions; optionally add up to 2 targeted follow-ups when needed.
4. Derive checklist theme, audience, depth, and focus from user input and feature context.
5. Load relevant sections from `spec.md`, and optionally `plan.md`/`tasks.md`.
6. Create `FEATURE_DIR/checklists/` if missing.
7. Generate or append checklist file named by domain (for example `ux.md`, `security.md`, `api.md`).
8. Use `.specify/templates/checklist-template.md` structure.
9. Write items as requirement-quality questions tagged with quality dimensions and traceability markers.
10. Report file path, item count, and focus summary.

## Hard Rules

- Items must evaluate requirement writing quality only.
- Avoid implementation-verification wording.
- Keep traceability coverage high (target >=80% items with refs/markers).

## References

- Legacy prompt details: `references/legacy_prompt.md`
