# HighZ Strategic Roadmap

Version: Roadmap-1.0

This roadmap tracks optimization direction only.
Core behavior constraints are defined in `TECH_SPEC.md` and are not redefined here.

---

## 1. Operating Principles

1. Preserve core canon invariants.
2. Optimize by reducing total work before reducing per-work cost.
3. Track throughput, latency, memory, and determinism together.
4. Land changes with staging in `APPEND.md` when canon/snapshot impact exists.

---

## 2. Phase Track

### Phase 0: Baseline Lock
- Freeze stable metrics and regression references.

### Phase 1: Telemetry Accuracy
- Improve timing and logical telemetry fidelity.

### Phase 2: Data Locality
- Improve cache locality and memory layout efficiency.

### Phase 3: Branch Reduction and Bit-Vectoring
- Minimize branch overhead and maximize dirty-net skipping.

### Phase 4: Scheduling Hygiene
- Reduce duplicate gate scheduling and redundant evaluations.

### Phase 5: Combinational Fast-Path
- Detect sequential-free subgraphs and execute topologically where valid.
- Rollout is mode-gated and defaults to `FASTPATH_OFF`.
- `FASTPATH_ON_VERIFY` must compare against delta-reference behavior and hard-fail on mismatch.
- Use delta engine as correctness reference during rollout.
- Current implementation state: MVP scaffolding plus admission-control/pass4 utilization guards landed; verify-mode is clean, and performance tuning remains open before declaring Phase 5 complete.

### Phase 6: Temporal Timing Mode
- Add optional timing-wheel mode without changing delta-only semantics.

### Phase 7: Vectorization
- Explore packed multi-vector simulation and SIMD strategies.

---

## 3. Exit Criteria Per Phase

For each phase:
1. No canon invariant violations.
2. No logic regression versus validator suite.
3. Measured improvement or justified neutral result.
4. Documented outcome in `HISTORY.md`.
5. For mode-gated phases, default mode remains OFF until verify mode is clean on full sweep.
