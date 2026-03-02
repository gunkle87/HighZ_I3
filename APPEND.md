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
- Date: 2026-03-02
- Target: execution fast-path tuning
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: Phase 5 tuning pass 3 admission control (link-time region admissibility metadata, circuit-level auto-disable, and O(1) runtime admission checks).
- Rationale: Prevent negative fast-path engagement on low-coverage or high-overhead topologies while preserving verify-mode correctness and canon contracts.
- Implementation scope: `includes/highz.h`, `core/linker.c`, `core/breadboard.c`, `tests/iscas_runner.c`.
- Verification method: `--fastpath=verify` full ISCAS sweep (10/10 pass, zero mismatches) + median-of-5 OFF vs ON checks on `c499` and `c6288` + `make verify_canon`.
- Notes: Final tuned thresholds are `MIN_REGION_SIZE=32`, `MAX_BOUNDARY_RATIO=5%`, `MIN_ADMISSIBLE_COVERAGE=40%`, `MIN_ADMISSIBLE_REGION_COUNT=4`, `FASTPATH_MIN_ACTIVE_GATES=64`. Reported medians were non-regressive (`c499` ON/OFF `1.003x`, `c6288` ON/OFF `1.006x`) with auto-disable governing unsuitable circuits.

- ID: RGR-0007
- Date: 2026-03-02
- Target: execution fast-path tuning
- Type: Optimization pass
- Status: IMPLEMENTED
- TENET_IMPACT: POTENTIAL
- TENETS_AFFECTED: NONE
- AUTH_PATH: DO: CORE_EDIT
- CORE_SCOPE_REQUIRED: YES
- Proposal: Phase 5 tuning pass 4 utilization-admission kickoff (region-level admission updates, runtime O(1) engage precheck, and fast-path engagement telemetry).
- Rationale: Reduce admission overhead when engagement is impossible and make tuning decisions traceable from runtime engagement counters.
- Implementation scope: `includes/highz.h`, `core/linker.c`, `core/breadboard.c`, `tests/iscas_runner.c`, `ROADMAP.md`.
- Verification method: `--fastpath=verify` full ISCAS sweep + median-of-5 OFF vs ON checks on `c499` and `c6288` + `make verify_canon`.
- Notes: Pass4 kickoff prioritizes correctness and non-catastrophic behavior. Current guard set keeps sentinel circuits in safe fallback paths (`c499` and `c6288` both auto-disabled under current admission constraints), with engagement telemetry in place for next tuning iteration.

---

## Proposed (Open)

- None.
