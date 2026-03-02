# HighZ Bootstrap Snapshot

Version: Snapshot-1.0
Purpose: Rebuild the repository from scratch around the Core Canon.

This file documents repository structure and bootstrap order.
It is not the optimization history log and not the core algorithm canon.

---

## 1. Required Repository Layout

Top-level:

- `includes/`
- `core/`
- `tools/`
- `tests/`
- `benchmarks/`
- `perfops/`
- `canon/`
- `bin/` (generated binaries)

Required root files:

- `AGENTS.md`
- `TECH_SPEC.md`
- `SNAPSHOT.md`
- `APPEND.md`
- `HISTORY.md`
- `ROADMAP.md`
- `Makefile`

---

## 2. Required Core Files

- `includes/highz.h`
- `core/compiler.c`
- `core/linker.c`
- `core/primitives.h`
- `core/primitives.c`
- `core/breadboard.c`

Core files implement the canonical simulation engine defined in `TECH_SPEC.md`.

---

## 3. Required Tooling and Validation Files

Tooling:

- `tools/iscas_parser.h`
- `tools/iscas_parser.c`
- `tools/verify_canon.ps1`
- `tools/install_hooks.ps1`

Validation and telemetry:

- `tests/primitive_validator.c`
- `tests/oscillator_test.c`
- `tests/benchmark.c`
- `tests/iscas_runner.c`
- `tests/bench_history.log`
- `tests/regression_report.md`
- `tests/bench_archive/baseline_core.md`

Perfops:

- `perfops/template.md`

Canonical enforcement assets:

- `canon/core_invariants.json`
- `canon/checksums.sha256`
- `.githooks/pre-commit`

---

## 4. Bootstrap Sequence

1. Create repository structure and required files.
2. Restore core engine files (`includes/`, `core/`).
3. Restore parser and validation tools.
4. Restore governance and canon files (`AGENTS.md`, `TECH_SPEC.md`, `canon/`).
5. Install hooks using `tools/install_hooks.ps1`.
6. Verify invariants using `tools/verify_canon.ps1`.

---

## 5. Scope Boundaries

1. `TECH_SPEC.md` defines immutable core behavior.
2. `SNAPSHOT.md` defines how to rebuild repository layout and order.
3. `APPEND.md` stages future updates to canon/snapshot.
4. `HISTORY.md` contains optimization chronology.
