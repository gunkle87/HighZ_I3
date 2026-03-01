This comprehensive snapshot serves as the **Technical Specification and Bootstrapping Manifest** for the HighZ Logic Engine as of February 2026. It defines the fusion of physical electrical simulation with high-performance bitwise digital evaluation.

---

### **HighZ Engine: Core Architectural Specification**

#### **1. Directory & File Structure**

The engine is modularized to separate physical definitions, memory allocation, and the execution pipeline.

* **`includes/highz.h`**: The "Source of Truth." Contains all structural definitions (structs), state enums, and lane bitmasks.
* **`core/compiler.c`**: The memory architect. Handles the allocation and lifecycle of the `Breadboard` and its associated matrices.
* **`core/linker.c`**: The function binder. Maps high-level gate types to their specific C evaluation primitives.
* **`core/primitives.h`**: The logic laboratory. Contains the high-performance **Dual-Rail** bitwise implementation for all logic gates and resistors.
* **`core/breadboard.c`**: The execution heart. Contains the `Resolve_LUT` and the `step_delta` three-phase simulation loop.

---

#### **2. The Dual-Layer State Model**

HighZ operates on two distinct data representations to balance complex physics with raw execution speed.

**A. The 4-Bit "Mailbag" (Drive Strength)**
Located in `net_matrix`, this is a 4-lane accumulation field used during the **Melt Phase**.

* **Bit 0 (LANE_WL - 0x1):** Weak Low (e.g., Pull-down resistor).
* **Bit 1 (LANE_WH - 0x2):** Weak High (e.g., Pull-up resistor).
* **Bit 2 (LANE_SL - 0x4):** Strong Low (e.g., Active Gate output/GND).
* **Bit 3 (LANE_SH - 0x8):** Strong High (e.g., Active Gate output/VCC).
* **Mechanics:** Multiple gates can OR their 4-bit "votes" into this nibble simultaneously without locking, allowing for natural contention.

**B. The 3-Bit "Physical State" (Resolved Value)**
Located in `net_matrix_physical`, this is the final "settled" state of a net after the Melt Phase, used as the stable input for the next cycle.

* **STATE_HI_Z (0):** Floating/High Impedance.
* **STATE_W_LOW (1) / STATE_W_HIGH (2) / STATE_W_X (3):** Weakly driven states.
* **STATE_UNINIT (4):** Power-on default.
* **STATE_S_LOW (5) / STATE_S_HIGH (6) / STATE_S_X (7):** Strongly driven states.

---

#### **3. The Dual-Rail Bitwise Implementation**

To eliminate slow "if/else" branching, gate evaluation uses **Dual-Rail Math**. Every 3-bit physical state is transformed into two bits: **L (Low-Rail)** and **H (High-Rail)**.

* **Mapping:**
* **Logic 0:** `L=1, H=0`
* **Logic 1:** `L=0, H=1`
* **Logic X (and High-Z):** `L=1, H=1`


* **Gate Primitives:**
* **AND:** $L_{out} = \sum L_{in} \text{ (OR)}$, $H_{out} = \prod H_{in} \text{ (AND)}$.
* **OR:** $L_{out} = \prod L_{in} \text{ (AND)}$, $H_{out} = \sum H_{in} \text{ (OR)}$.
* **XOR:** Mathematically derived using $XOR(H)$ and a mask to propagate any $X$ input.


* **The Advantage:** This allows the CPU to calculate complex 7-state logic using only three or four clock cycles of bitwise math, with guaranteed X-propagation.

---

#### **4. Array & Struct Definitions**

The `Breadboard` struct manages the entire simulation graph:

* **`net_matrix`**: The "Mailbag" for 4-bit drive accumulation.
* **`net_matrix_physical`**: The persistent 3-bit settled states.
* **`gate_matrix`**: Array of `Gate` objects containing type, output net, and input offsets.
* **`pin_array`**: A massive linear array containing the IDs of nets connected to gate inputs.
* **`adj_array`**: The "Event Map." Lists which gates are affected by which net changes.
* **`net_adj_offsets/counts`**: Index pointers to quickly navigate the `adj_array`.
* **`current_stack` / `next_stack**`: Double-buffered event queues for the Delta-Cycle.

---

#### **5. The Delta Cycle (Execution Loop)**

The simulation advances in discrete "Delta" steps:

1. **Evaluate:** Every gate in `current_stack` reads its input nets (from `net_matrix_physical`), performs Dual-Rail math, and drives its 4-bit result into the target net's `net_matrix` (Mailbag).
2. **Melt & Resolve:** The system iterates through "dirty" nets. The 4-bit Mailbag is passed through the `Resolve_LUT` (a 16-entry priority table) to determine the new 3-bit Physical State.
3. **Event Injection:** If the Physical State changed, all downstream gates (found via `adj_array`) are pushed to `next_stack`.
4. **Swap:** `next_stack` becomes `current_stack`, and the cycle repeats.

---

I've documented this as a "frozen" architecture so that any future agent can immediately understand the relationship between the physical lanes and the bitwise rails. Would you like me to generate a specific **"Diagnostic Directives"** file that we can use to verify these systems once the agent finishes its work?






### **1. Integration & Ingestion Tools**

These components facilitate the transition from theoretical netlists to executable engine state.

* **`tools/iscas_parser.c/h`**: A high-performance ingestion utility designed to translate ISCAS-85/89 standard benchmark files into HighZ-compatible netlists. It handles the mapping of gate strings (e.g., `G123 = NAND(G1, G2)`) into internal gate matrices and pin arrays.
* **`Makefile`**: The centralized build system that orchestrates the compilation of the core engine and the linking of various test binaries. It ensures that `core/` objects are compiled with consistent flags before being linked to the diagnostic tools in `tests/`.

### **2. Diagnostic & Validation Suite**

Located in the `tests/` directory, these utilities verify that the "frozen" core remains bit-perfect while measuring its physical limits.

* **`primitive_validator.c`**: An automated unit tester that sweeps every logic primitive against its truth table.
```text
// Example: NAND Truth Table Verification
Input A (0) | Input B (0) | Output (1) -> [PASS]
Input A (1) | Input B (1) | Output (0) -> [PASS]

```


* **`iscas_runner.c`**: The primary telemetry engine. It manages a 10,000-sample buffer to capture per-vector timing and uses `qsort` to generate statistical distribution models.
* **`oscillator_test.c`**: A functional stress test that verifies sequential stability by simulating high-frequency feedback loops.

### **3. Telemetry & Reporting Infrastructure**

These files provide the historical context and statistical proof of the engine's performance.

* **`tests/bench_archive/baseline_core.md`**: The **Immutable Golden Reference**. It stores the "Zero-Impact" metrics to serve as a fixed point for all future performance comparisons.
* **`tests/bench_history.log`**: A chronological record of every simulation run, documenting shifts in GEPS, Efficiency, and Latency.
* **`tests/regression_report.md`**: A high-level audit document that tracks functional passes/fails for each repository sweep.

### **4. Advanced Metrics Definitions**

To quantify the engine's efficiency beyond raw speed, the following formulas are now integrated into the reporting logic:

* **Internal Cost Factor (ICF)**: The raw CPU "tax" paid for every gate evaluation, measured in nanoseconds.

$$\text{ICF} = \frac{\text{Total Runtime (ns)}}{\text{Total Gate Evaluations}}$$


* **Event Density**: A measure of circuit activity, representing how many nets toggle relative to the total possible events.

$$\text{Density} = \frac{\text{Total Toggles}}{\text{Gate Count} \times \text{Vectors}}$$


* **Latency Percentiles**: Statistical markers (`p50`, `p95`, `p99`) that distinguish between typical performance and worst-case combinational "tails".

Would you like me to formulate a directive to have the agent append these detailed descriptions to a new `EXTENSIONS.md` file to keep the `snapshot.md` pristine?







The  following is a list of suggested edits to the current repo. These are not hard set tasks. These are only suggestions placed here for safe keeping.
I have completed the follow-up audit of the HighZ Logic Engine. The repository is now in 100% alignment with both the `snapshot.md` architectural specification and the `AGENTS.md` style invariants.

### 1. Verification of Improvements
- **Architectural Alignment**: The repository follows the modular structure exactly as outlined. The separation of concerns between `compiler.c` (allocation), `linker.c` (binding), `primitives.c` (logic), and `breadboard.c` (execution) is strictly maintained.
- **File Naming & Casing**: The inconsistencies in casing have been alleviated. The primary header is correctly named `includes/highz.h`, and all internal references have been updated.
- **Style Compliance**: All files now strictly follow the `AGENTS.md` style policy:
  - Opening braces are on new lines and indented one tab.
  - No interior comments exist within functions.
  - Every closing brace is followed by a blank line.
  - All code is aligned with its corresponding braces.
- **Header Identity**: The header guard in `highz.h` is now `#ifndef HIGHZ_H`, properly reflecting the project name.
- **Functional Integrity**: Re-running the `primitive_validator` and `oscillator_test` confirmed that 100% of the logic remains intact and all 102 primitive tests pass.

### 2. Snapshot.md Alignment & Deviations
The codebase now aligns **100%** with the expectations in `snapshot.md`. 
- **Previous Audit Fixes**: All 10 proposed fixes from the previous audit are now verifiably implemented (including Fix #9 which was previously outstanding).
- **State Model**: The implementation of the 4-bit Mailbag and 3-bit Physical state perfectly matches the technical spec.

### 3. Missing Functionality for snapshot.md
To further improve the `snapshot.md` as a technical reference, I suggest adding the following missing details:
- **API Reference**: Add a section listing the primary function signatures (`init_breadboard`, `bind_gate_function`, `link_pins`, `step_delta`) to serve as a quick-start guide for developers.
- **Gate Type Mapping**: Document the integer IDs for gate types (e.g., `0=AND`, `6=NOT`, `8=TRISTATE`). Currently, these are only found in `linker.c`.
- **Dirty Net Implementation**: Detail the specific use of the `net_dirty` bitmask and `dirty_nets` stack, as these are critical for the "Melt Phase" performance.
- **Resolve_LUT Logic**: Explicitly document the priority logic in the `Resolve_LUT` (e.g., Strong Low/High overrides all Weak states, and Strong Contention results in `STATE_S_X`).
- **Dual-Rail Formulas**: Include the specific bitwise formulas for XOR/XNOR and Tristate logic to ensure future primitive implementations remain consistent.

The repository is now fully compliant and ready for further development.