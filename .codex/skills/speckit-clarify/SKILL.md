---
name: speckit-clarify
description: Resolve high-impact ambiguities in an existing feature specification and write accepted clarifications back into spec.md. Use after specify and before plan when spec intent is underspecified.
---

# Speckit Clarify

## Overview

Ask focused clarification questions and integrate accepted answers directly into `spec.md` with minimal, testable edits.

## Workflow

1. Run `.specify/scripts/bash/check-prerequisites.sh --json --paths-only` once.
2. Parse and validate at least:
- `FEATURE_DIR`
- `FEATURE_SPEC`
3. Load the current spec and assess ambiguity using these categories:
- Functional scope/behavior
- Domain/data model
- Interaction and UX flow
- Non-functional attributes
- Integration/dependencies
- Edge/failure handling
- Constraints/tradeoffs
- Terminology consistency
- Completion signals
4. Build an internal prioritized queue of high-impact questions (max 5).
5. Ask exactly one question at a time.
- Prefer multiple-choice with a recommendation.
- Accept `yes/recommended/suggested` as endorsement of the proposed answer.
6. After each accepted answer, update spec incrementally:
- Add/update `## Clarifications` and `### Session YYYY-MM-DD` if needed.
- Add one bullet per accepted Q/A.
- Update affected requirement sections to remove contradictions.
- Save file after each accepted answer.
7. After each write, validate:
- No duplicate clarification bullets
- No unresolved contradiction tied to answered question
- Markdown structure remains valid
8. Stop when critical ambiguities are resolved, user says stop, or 5 questions reached.
9. Report question count, sections touched, and whether to proceed to `$speckit-plan`.

## Hard Rules

- Do not ask low-impact stylistic questions.
- Do not exceed 5 asked questions.
- If spec is missing, direct user to `$speckit-specify`.

## References

- Legacy prompt details: `references/legacy_prompt.md`
