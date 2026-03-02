# HighZ Engine: Strategic Roadmap

This document outlines the multi-phase trajectory for transforming the HighZ engine from a "street-legal" correct implementation into a "Formula 1" high-performance logic simulator. 

## 1. The Performance Philosophy: A Balanced Scorecard

Optimization at this scale is a multi-objective challenge. We do not chase a single metric (like GEPS) at the expense of others. Instead, we use a **Balanced Scorecard** to tune the "ship":

### **Core Performance Metrics**
* **Throughput (GEPS & EPS):** Total simulation work (Gates * Events) per second, measured across both sparse (low density) and heavy-toggle designs.
* **Latency (Time-To-Result):** The duration from netlist ingestion and memory elaboration to the first physical waveform generation.
* **Memory Footprint:** Precise accounting of bytes-per-gate and peak runtime memory (RSS), ensuring the engine remains cache-friendly.

### **Quality & Robustness Metrics**
* **Scalability:** Ensuring $O(D)$ complexity scales linearly from thousands to millions of gates.
* **Event-Density Sensitivity:** Minimizing engine overhead during design-idle phases while maintaining stability during high-activity bursts.
* **Determinism:** Guaranteeing bit-perfect, time-consistent results every run.

---

## 2. Chronological Optimization Phases

### **Phase 0: Lock the Baseline**
**Goal:** Establish an immutable reference point for performance and semantics.
* **Actions:** Freeze golden metrics in `tests/bench_archive/baseline_core.md`. Implement a strict regression gate where any functional deviation results in a hard failure.
* **Metrics:** Per-circuit GEPS, ICF, and latency percentiles (p50/p95/p99).

### **Phase 1: Timing Resolution & Logical Telemetry**
**Goal:** Refine measurement accuracy without changing engine behavior.
* **Actions:** Migrate to high-resolution cycle counters. Track "logical latency" (delta cycles, gate evals, resolved nets) separately from "CPU latency" (microseconds, ICF).
* **Win:** Distinguish between speedups gained from **fewer evaluations** versus **cheaper evaluations**.

### **Phase 2: Data Locality (The "Sports Car" Foundation)**
**Goal:** Minimize cache misses by transforming the engine into a data pipeline.
* **Actions:** Implement **Structure of Arrays (SoA)** optimization. Group Melt-phase data into tightly packed, cache-line aligned blocks (64 bytes).
* **Tactics:** Separate hot arrays (`gate_type`, `gate_out_net`) from cold configuration data to prevent instruction cache pollution.

### **Phase 3: Branchless Execution & Bit-Vectoring**
**Goal:** Keep the CPU execution pipeline full by eliminating branch mispredictions.
* **Actions:** Refactor the Melt-phase to be entirely branch-free using bit-masking and lookup tables. 
* **Tactics:** Replace the `bool` dirty array with a **Bit-vector**. Use a single `uint64_t` comparison to skip 64 idle nets in a single CPU cycle.

### **Phase 4: Work Reduction & Scheduling Hygiene**
**Goal:** Achieve the same results with fewer total gate evaluations.
* **Actions:** Implement strict duplicate scheduling prevention. Compress the `adj_array` to ensure `net_adj_counts` are tight.
* **Tactics:** Guarantee a gate is evaluated at most once per delta step using a short-lived "last_touch" bitmask.

### **Phase 5: Combinational Fast-Path**
**Goal:** Accelerate purely combinational subgraphs using topological ordering.
* **Actions:** Detect sequential-free regions at link-time and compute a topological sort.
* **Tactics:** Evaluate pure combinational regions in a single pass, bypassing the delta engine for these regions while using the current engine as the "golden" truth source.

### **Phase 6: Temporal Timing & Waveform Accuracy**
**Goal:** Add propagation delays without compromising the deterministic baseline.
* **Actions:** Introduce a **Timing Wheel** (delay queue) as an orthogonal dimension to the current model.
* **Tactics:** Support "Mode A" (Delta-only) and "Mode B" (Delta + Timing) to ensure backward compatibility with the Phase 0 manifest.

### **Phase 7: Vectorization & Parallelism**
**Goal:** The "Moonshot"—use SIMD and bit-packing to simulate multiple vectors simultaneously.
* **Actions:** Pack 64 net states into machine words (`uint64_t`) and apply dual-rail math across many nets in a single operation.
* **Win:** Significant throughput multiplier for vectorized verification workloads.
