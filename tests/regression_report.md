# HighZ Regression Report - March 2026

## 1. Unit Tests (Primitive Validation)
- **Status**: [PASS]
- **Details**: All 107 primitive gate tests passed successfully.
- **Binary**: `bin/validator.exe`

## 2. Integration Tests (Sequential Logic & Delta Cycle)
- **Status**: [PASS]
- **Details**:
    - `oscillator_test` confirmed stable state transitions across 10 delta cycles.
    - `benchmark` confirmed register-transfer functionality with a mean delta time of 85.00 ns.
- **Binaries**: `bin/oscillator.exe`, `bin/benchmark.exe`

## 3. Benchmark Determinism
- **Status**: [PASS]
- **Details**: Verified using `s27.bench`. Structural metrics and Event Density remained constant across successive runs with the same seed (`srand(42)`).
- **Observations**: Minor jitter observed in GEPS and ICF due to wall-clock variance, consistent with expected behavior.

## Summary
The HighZ Logic Engine core is **FULLY COMPLIANT** with the V6 baseline specification. No regression detected.

## Full-Spectrum Sweep (March 1, 2026)
- **Status**: [PASS]
- **Time**: 04:21:00
- **Summary**:
	- **Unit Tests**: [PASS] - 107/107 primitives verified (Validator).
	- **Sequential Logic**: [PASS] - Stable feedback and RT-transfer confirmed (Oscillator/Benchmark).
	- **Telemetry Isolation**: [PASS] - Memory safety and sample buffer isolation verified (ISCAS Runner).

## Full-Spectrum Sweep (March 1, 2026 - 22:37)
- **Status**: [PASS]
- **Time**: 22:37:00
- **Summary**:
	- **Unit Tests**: [PASS] - 107/107 primitives verified (Validator).
	- **Sequential Logic**: [PASS] - Stable feedback confirmed (Oscillator).
	- **ISCAS Sweep**: [PASS] - 10/10 benchmarks completed with Phase 3 Bit-Vectoring optimization.

## Full-Spectrum Sweep (March 3, 2026 - Phase3 Rebuild Baseline Lock)
- **Status**: [PASS]
- **Summary**:
	- **Build**: [PASS] - `make all` completed in clean `phase3_rebuild` worktree.
	- **Canon Audit**: [PASS] - `make verify_canon` passed.
	- **Unit/Integration**: [PASS] - `validator`, `oscillator`, and `benchmark` passed.
	- **ISCAS Sweep (OFF)**: [PASS] - 10/10 circuits captured to baseline archive matrix.
	- **Aggregate vs Zero-Impact Baseline**: AvgComb GEPS `+25.06%`, AvgSeq GEPS `+5.73%`, Global GEPS `+13.22%`.
	- **Artifacts**: `tests/bench_archive/phase3_rebuild_baseline_raw.log`, `tests/bench_archive/phase3_rebuild_baseline_matrix.csv`, `perfops/PERFOP_030226_2336.md`.

## Full-Spectrum Sweep (March 3, 2026 - Phase5 Rebuild Pass1 Canon-Safe MVP)
- **Status**: [PASS WITH TUNING OPEN]
- **Summary**:
	- **Phase 5 Rebuild Pass1**: [PASS] - link-time combinational region metadata and mode-gated runtime path landed (`OFF`, `ON_VERIFY`, `ON`).
	- **Verify Mode**: [PASS] - `--fastpath=verify` matched delta-reference outputs across 10/10 ISCAS benchmarks (zero mismatches).
	- **Canon Audit**: [PASS] - `make verify_canon` reported no invariant violations.
	- **Sentinel Perf (OFF vs ON)**: [OPEN] - `c499` `0.938x`, `c880` `0.921x`, `c6288` `0.942x`.
	- **Runtime Finding**: fast-path engagement remained `0` deltas on sentinels under current conservative engage conditions, so ON paid admission/bookkeeping overhead with no topo-eval payoff.
	- **Next Action**: pursue Pass2 admission/engagement tuning on this branch while keeping `FASTPATH_OFF` default and verify mode mandatory for every tuning pass.

## Full-Spectrum Sweep (March 3, 2026 - Phase5 Rebuild Pass2 Engagement Density)
- **Status**: [PASS WITH PERFORMANCE REGRESSION]
- **Summary**:
	- **Phase 5 Pass2**: [PASS] - removed full-region engage blocker, precomputed per-region engage minima, added global pre-admission skip, and added skip-reason telemetry.
	- **Verify Mode**: [PASS] - `--fastpath=verify` matched delta-reference outputs across 10/10 ISCAS benchmarks (zero mismatches).
	- **Canon Audit**: [PASS] - `make verify_canon` reported no invariant violations.
	- **Sentinel Perf (OFF vs ON)**: [REGRESSIVE] - `c499` `0.895x`, `c880` `0.883x`, `c6288` `0.759x`.
	- **Runtime Finding**: engagement is now active (`engaged_deltas`: `c499=9598`, `c880=6515`, `c6288=304533`), but additional fast-path bookkeeping and low-value engagement overwhelm any gain.
	- **Next Action**: gate fast-path by expected payoff before region scans (higher-cost admission/backoff) or rollback this pass.
