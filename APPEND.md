# HighZ Staging Queue (APPEND)

Purpose: exclusive staging area for proposed updates to `TECH_SPEC.md` and `snapshot.md`.

Status codes:
- `PROPOSED`
- `APPROVED`
- `IMPLEMENTED`
- `REJECTED`

---

## Entry Template

- ID:
- Date:
- Target: `TECH_SPEC.md` | `snapshot.md` | both
- Type: Canon change | Snapshot change | Clarification
- Status:
- TENET_IMPACT: NONE | POTENTIAL | REQUIRES_CANON_CHANGE
- TENETS_AFFECTED: <list or NONE>
- AUTH_PATH: APPROVED | DO: CORE_EDIT | DO: CANON_CHANGE
- CORE_SCOPE_REQUIRED: YES | NO
- Proposal:
- Rationale:
- Implementation scope:
- Verification method:

---

## Active Entries

- ID: RGR-0001
- Date: 2026-03-02
- Target: both
- Type: Governance reset
- Status: IMPLEMENTED
- TENET_IMPACT: NONE
- TENETS_AFFECTED: NONE
- AUTH_PATH: APPROVED
- CORE_SCOPE_REQUIRED: NO
- Proposal: Re-separate canon, bootstrap snapshot, and historical narrative. Add machine-verifiable canon enforcement.
- Rationale: Prevent narrative drift and preserve non-negotiable engine tenets.
- Implementation scope: `AGENTS.md`, `TECH_SPEC.md`, `snapshot.md`, `HISTORY.md`, `ROADMAP.md`, `canon/*`, `tools/verify_canon.ps1`, `tools/install_hooks.ps1`, `.githooks/pre-commit`, `Makefile`.
- Verification method: static review plus `tools/verify_canon.ps1 -CheckHashes`.

- ID: RGR-0002
- Date: 2026-03-02
- Target: governance artifacts
- Type: Clarification
- Status: IMPLEMENTED
- TENET_IMPACT: NONE
- TENETS_AFFECTED: NONE
- AUTH_PATH: APPROVED
- CORE_SCOPE_REQUIRED: NO
- Proposal: Add mandatory Tenet Impact Notice and two-tier core authorization (`CORE_EDIT`, `CANON_CHANGE`) with hook enforcement.
- Rationale: Make authorization intent explicit before edits and prevent accidental core drift.
- Implementation scope: `AGENTS.md`, `APPEND.md`, `canon/core_invariants.json`, `tools/verify_canon.ps1`, `.githooks/*`, `tools/install_hooks.ps1`, `Makefile`, `docs/CHANGE_SCOPE.md`.
- Verification method: static review and verifier impact output check.

- ID: RGR-0003
- Date: 2026-03-02
- Target: execution + tooling
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: Phase 5 MVP combinational fast-path with link-time region topo metadata and runtime mode-gated execution (`OFF`, `ON_VERIFY`, `ON`).
- Rationale: Reduce combinational convergence work while preserving delta-engine correctness as the governing contract.
- Implementation scope: `includes/highz.h`, `core/compiler.c`, `core/linker.c`, `core/breadboard.c`, `tools/iscas_parser.c`, `tests/iscas_runner.c`, `ROADMAP.md`.
- Verification method: `FASTPATH_ON_VERIFY` dual-run output comparison with diagnostics at `tests/fastpath_verify_mismatch.log`.
- Notes: Activation is intentionally conservative in MVP (default `OFF`, high active-gate threshold) to avoid regressions before dedicated PERFOP tuning.

- ID: RGR-0004
- Date: 2026-03-02
- Target: execution fast-path tuning
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: Phase 5 tuning pass to reduce fast-path runtime overhead using idempotent region dirty queues and link-time precomputed boundary metadata.
- Rationale: Shift heavy eligibility/boundary logic to link-time and make runtime decision cost proportional to touched work.
- Implementation scope: `includes/highz.h`, `core/compiler.c`, `core/linker.c`, `core/breadboard.c`.
- Verification method: `--fastpath=verify` full ISCAS sweep (10/10 pass, zero mismatches) + `make verify_canon`.
- Notes: Activation guard reduced from 4096 to 3072. Runtime bookkeeping now uses stale-boundary recomputation to avoid per-net overhead when fast-path is inactive.

- ID: RGR-0005
- Date: 2026-03-02
- Target: execution fast-path tuning
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: Adaptive region engage (dense-region topo engage, sparse-region per-gate fallback) with idempotent region dirty queueing.
- Rationale: Avoid paying full-region topo cost when only a sparse subset of gates is scheduled in a delta.
- Implementation scope: `includes/highz.h`, `core/compiler.c`, `core/linker.c`, `core/breadboard.c`.
- Verification method: `--fastpath=verify` full ISCAS sweep + `make verify_canon`.
- Notes: Correctness is clean. Perf improved versus prior pass but remains slightly negative ON vs OFF on sentinel comb circuits (roughly low-single-digit percent), so Phase 5 remains tuning-in-progress.

- ID: RGR-0006
- Date: 2026-03-03
- Target: execution + tooling
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: `PHASE5_REBUILD_PASS1_CANON_SAFE_MVP` from `phase3_rebuild` baseline (link-time region detection/topo metadata, mode-gated runtime `OFF|ON_VERIFY|ON`, and verify harness).
- Rationale: Re-introduce Phase 5 on top of a clean Phase 3 baseline with strict correctness gating before any aggressive tuning.
- Implementation scope: `includes/highz.h`, `core/compiler.c`, `core/linker.c`, `core/breadboard.c`, `tools/iscas_parser.c`, `tests/iscas_runner.c`, `tests/latest_sweep.log`.
- Verification method: full `--fastpath=verify` ISCAS sweep (10/10 pass, zero mismatches) plus sentinel OFF vs ON checks (`c499`, `c880`, `c6288`) and `make verify_canon`.
- Notes: Verify parity is clean. Sentinel ON/OFF GEPS remained regressive (`c499 0.938x`, `c880 0.921x`, `c6288 0.942x`) because conservative engage conditions produced zero engaged deltas; next pass should target engagement/admission overhead without relaxing correctness.

- ID: RGR-0007
- Date: 2026-03-03
- Target: execution fast-path tuning
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: `PHASE5_TUNING_PASS2_ENGAGEMENT_DENSITY` (remove full-region engage blocker, precompute per-region engage minima, add pre-admission skips, and emit skip telemetry).
- Rationale: Increase real fast-path engagement while preserving verify parity and keeping fallback semantics canonical.
- Implementation scope: `includes/highz.h`, `core/compiler.c`, `core/linker.c`, `core/breadboard.c`, `tests/iscas_runner.c`, `tests/latest_sweep.log`.
- Verification method: `make all`, `make verify_canon`, full `--fastpath=verify` ISCAS sweep (10/10), plus sentinel OFF vs ON checks (`c499`, `c880`, `c6288`).
- Notes: Verify remained clean after restricting engaged-region topo execution to scheduled gates only. Engagement rose materially (`c499 99.96%`, `c880 8.64%`, `c6288 36.04%` engaged delta rates), but ON performance regressed versus OFF (`c499 0.895x`, `c880 0.883x`, `c6288 0.759x`). Outcome: correctness PASS, performance gate OPEN.

---

## Proposed (Open)

- None.
