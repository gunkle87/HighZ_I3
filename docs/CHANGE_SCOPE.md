# HighZ Change Scope Guide

Purpose: define explicit authorization paths before any state-changing edit.

## 1. Mandatory Pre-Edit Notice

Every proposal that changes files must begin with:

```text
TENET_IMPACT: NONE | POTENTIAL | REQUIRES_CANON_CHANGE
TENETS_AFFECTED: <list or NONE>
AUTH_PATH: APPROVED | DO: CANON_CHANGE
```

Interpretation:
- `NONE`: no core impact expected.
- `POTENTIAL`: guarded core file touched; non-tenet implementation work.
- `REQUIRES_CANON_CHANGE`: tenet/canon files touched.

## 2. Authorization Matrix

- Non-core edits:
  - Required: `APPROVED`
- Guarded core edits (`core/compiler.c`, `core/linker.c`, `core/primitives.h`, or other non-tenet `core/*.c|*.h`):
  - Required: `DO: CORE_EDIT` + `APPROVED`
  - Hook override env: `HIGHZ_ALLOW_CORE_EDIT=1`
- Canon/tenet edits (`includes/highz.h`, `core/breadboard.c`, `core/primitives.c`, `TECH_SPEC.md`, `snapshot.md`, `canon/*`):
  - Required: `DO: CANON_CHANGE` + `APPROVED`
  - Hook override env: `HIGHZ_ALLOW_CANON_EDIT=1`

## 3. Operator Examples

### 3.1 Guarded Core Implementation Work

```text
DO: CORE_EDIT
APPROVED
Scope: update parser integration in core/linker.c without modifying core tenets.
```

### 3.2 Canon/Tenet-Level Change

```text
DO: CANON_CHANGE
APPROVED
Scope: canonical contract change requiring TECH_SPEC and tenet file updates.
```

## 4. Hook Behavior Summary

- Pre-commit and pre-push block unauthorized core/canon changes.
- Hooks call `tools/verify_canon.ps1`, which reports:
  - `TENET_IMPACT`
  - `TENETS_AFFECTED`
  - `AUTH_PATH`

## 5. Intent

The goal is not to block implementation work. The goal is to force explicit intent and preserve core tenets unless canon-change authority is deliberately granted.
