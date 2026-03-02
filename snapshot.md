# HighZ Engine: Architectural Manifest (SNAPSHOT)

This comprehensive snapshot serves as the **Bootstrapping Manifest** for the HighZ Logic Engine as of February 2026. It defines the project's physical organization and the structural layout of the simulation environment.

---

### **1. Directory & File Structure**

The engine is modularized to separate physical definitions, memory allocation, and the execution pipeline.

* **`includes/highz.h`**: The "Source of Truth." Contains all structural definitions (structs), state enums, and lane bitmasks.
* **`core/compiler.c`**: The memory architect. Handles the allocation and lifecycle of the `Breadboard` and its associated matrices.
* **`core/linker.c`**: The function binder. Maps high-level gate types to their specific C evaluation primitives.
* **`core/primitives.h`**: The logic laboratory header. Contains the core bit-packing helpers and forward declarations for logic primitives.
* **`core/primitives.c`**: The gate execution engine. Implements the Dual-Rail evaluation logic for all supported gates and sequential elements.
* **`core/breadboard.c`**: The execution heart. Contains the simulation engine and the `step_delta` three-phase simulation loop.

---

### **2. Integration & Ingestion Tools**

These components facilitate the transition from theoretical netlists to executable engine state.

* **`tools/iscas_parser.c/h`**: A high-performance ingestion utility designed to translate ISCAS-85/89 standard benchmark files into HighZ-compatible netlists. It handles the mapping of gate strings (e.g., `G123 = NAND(G1, G2)`) into internal gate matrices and pin arrays.
* **`Makefile`**: The centralized build system that orchestrates the compilation of the core engine and the linking of various test binaries. It ensures that `core/` objects are compiled with consistent flags before being linked to the diagnostic tools in `tests/`.

---

### **3. Diagnostic & Validation Suite**

Located in the `tests/` directory, these utilities verify that the core remains bit-perfect while measuring its physical limits.

* **`primitive_validator.c`**: An automated unit tester that sweeps every logic primitive against its truth table.
* **`iscas_runner.c`**: The primary telemetry engine. It manages a 10,000-sample buffer to capture per-vector timing and generates statistical distribution models.
* **`oscillator_test.c`**: A functional stress test that verifies sequential stability by simulating high-frequency feedback loops.

---

### **4. Telemetry & Reporting Infrastructure**

These files provide the historical context and statistical proof of the engine's performance.

* **`tests/bench_archive/baseline_core.md`**: The **Immutable Golden Reference**. It stores the "Zero-Impact" metrics to serve as a fixed point for all future performance comparisons.
* **`tests/bench_history.log`**: A chronological record of every simulation run, documenting shifts in GEPS, Efficiency, and Latency.
* **`tests/regression_report.md`**: A high-level audit document that tracks functional passes/fails for each repository sweep.

---

### **5. Breadboard Core Data Structures**

The `Breadboard` struct manages the entire simulation graph via the following physical matrices:

* **`net_matrix`**: The "Mailbag" for 4-bit drive accumulation (packed 2 nets per byte).
* **`net_matrix_physical`**: The persistent 3-bit settled states.
* **`gate_matrix`**: Array of `Gate` objects containing type, output net, and input offsets.
* **`pin_array`**: A massive linear array containing the IDs of nets connected to gate inputs.
* **`adj_array`**: The "Event Map." Lists which gates are affected by which net changes.
* **`net_adj_offsets/counts`**: Index pointers to quickly navigate the `adj_array`.
* **`current_stack` / `next_stack`**: Double-buffered event queues for the Delta-Cycle.

---

The repository follows this modular structure with 100% logic integrity across all primitive tests.
