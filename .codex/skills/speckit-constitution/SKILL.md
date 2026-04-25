---
name: speckit-constitution
description: Update the project constitution template instance and propagate governance changes to dependent templates. Use when principles, governance policy, or constitutional constraints must be amended.
---

# Speckit Constitution

## Overview

Amend `.specify/memory/constitution.md` by filling placeholders, applying semantic version bumps, and validating downstream template alignment.

## Workflow

1. Load `.specify/memory/constitution.md`; if absent, initialize from `.specify/templates/constitution-template.md`.
2. Detect all unresolved placeholder tokens (`[ALL_CAPS_IDENTIFIER]`).
3. Fill values from user input first, then repository context when possible.
4. Apply governance date/version policy:
- Keep or infer ratification date
- Set last amended date on changes
- Bump version by semantic impact (MAJOR/MINOR/PATCH)
5. Update constitution body with explicit, testable principles and governance rules.
6. Run consistency propagation checks against:
- `.specify/templates/plan-template.md`
- `.specify/templates/spec-template.md`
- `.specify/templates/tasks-template.md`
- runtime guidance references where relevant
7. Prepend a Sync Impact Report as HTML comment with version delta, changed sections, and follow-up items.
8. Validate no unexplained placeholders remain and date/version formatting is correct.
9. Write file and report summary including suggested commit message.

## Hard Rules

- Operate on existing constitution file, do not create ad-hoc format.
- Keep heading structure stable.
- Flag deferred placeholders explicitly with a clear deferred marker.

## References

- Legacy prompt details: `references/legacy_prompt.md`
