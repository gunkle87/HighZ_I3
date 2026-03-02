# HighZ Engine — API, Technical Specification & Logic

This document serves as the **Technical Specification** for the HighZ Logic Engine. It defines the fusion of physical electrical simulation with high-performance bitwise digital evaluation, detailing the APIs, internal logic models, and simulation algorithms.

---

### **1. API Reference**

The following primary public-facing APIs are used to construct, configure, and execute a HighZ simulation.

#### **`init_breadboard`**
* **Return Type:** `int`
* **Signature:** `init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count)`
* **Description:** Initializes all memory required for a simulation, including the Mailbag, physical states, gate matrices, and internal scheduling stacks.
* **Example:**
```c
Breadboard bb;
init_breadboard(&bb, 8000, 5000, 12000, 16000);
```

#### **`destroy_breadboard`**
* **Return Type:** `void`
* **Signature:** `destroy_breadboard(Breadboard* bb)`
* **Description:** Frees every structure created during initialization.

#### **`bind_gate_function`**
* **Return Type:** `void`
* **Signature:** `bind_gate_function(Gate* g, uint8_t type)`
* **Description:** Assigns the correct evaluator function to a gate based on its `type` ID (e.g., AND, XOR, DFF).

#### **`link_pins`**
* **Return Type:** `int`
* **Signature:** `link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count)`
* **Description:** Maps a gate’s input pins to physical net IDs in the `pin_array`.

#### **`step_delta`**
* **Return Type:** `void`
* **Signature:** `step_delta(Breadboard* bb)`
* **Description:** Executes one full **delta cycle** (Evaluate, Melt & Resolve, Event Injection).

---

### **2. The Dual-Layer State Model**

HighZ operates on two distinct data representations to balance complex physics with raw execution speed.

#### **A. The 4-Bit "Mailbag" (Drive Strength)**
Located in `net_matrix`, this is a 4-lane accumulation field used during the **Melt Phase**.
* **Bit 0 (LANE_WL - 0x1):** Weak Low (e.g., Pull-down resistor).
* **Bit 1 (LANE_WH - 0x2):** Weak High (e.g., Pull-up resistor).
* **Bit 2 (LANE_SL - 0x4):** Strong Low (e.g., Active Gate output/GND).
* **Bit 3 (LANE_SH - 0x8):** Strong High (e.g., Active Gate output/VCC).

**Mechanics:** Multiple gates can OR their 4-bit "votes" into this nibble simultaneously without locking. This allows for natural electrical contention modeling (e.g., a strong driver fighting a weak pull-up) without the overhead of mutexes or atomic operations.

#### **B. The 3-Bit "Physical State" (Resolved Value)**
Located in `net_matrix_physical`, this is the final "settled" state of a net after the Melt Phase, used as the stable input for the next cycle.
* **STATE_HI_Z (0):** Floating/High Impedance.
* **STATE_W_LOW (1) / STATE_W_HIGH (2) / STATE_W_X (3):** Weakly driven states.
* **STATE_UNINIT (4):** Power-on default.
* **STATE_S_LOW (5) / STATE_S_HIGH (6) / STATE_S_X (7):** Strongly driven states.

---

### **3. Dual-Rail Bitwise Implementation**

To eliminate slow "if/else" branching, gate evaluation uses **Dual-Rail Math**. Every 3-bit physical state is transformed into two bits: **L (Low-Rail)** and **H (High-Rail)**.

| Physical State | L | H |
| :--- | :--- | :--- |
| Logic 0 | 1 | 0 |
| Logic 1 | 0 | 1 |
| X / Hi-Z | 1 | 1 |

#### **Advantage: Branch-Free Execution**
By mapping logic to these two rails, the CPU can calculate complex 7-state logic using only three or four clock cycles of bitwise math. This keeps the CPU's execution pipeline full and avoids the significant performance penalty of branch mispredictions.

#### **Gate Primitive Formulas:**
* **AND:** $L_{out} = \sum L_{in} \text{ (OR)}$, $H_{out} = \prod H_{in} \text{ (AND)}$.
* **OR:** $L_{out} = \prod L_{in} \text{ (AND)}$, $H_{out} = \sum H_{in} \text{ (OR)}$.
* **XOR:** 
  1. $res\_h = \oplus H_{in}$ (XOR of all high rails)
  2. $any\_x = \sum (L_{in} \cdot H_{in})$ (Detect any X input)
  3. $L_{out} = \overline{res\_h} + any\_x$, $H_{out} = res\_h + any\_x$.
* **XNOR:** $L_{out} = res\_h + any\_x$, $H_{out} = \overline{res\_h} + any\_x$.
* **Tristate:** 
  1. $en\_true = \overline{en\_l} \cdot en\_h$ (Enable is Logic 1)
  2. $en\_false = en\_l \cdot \overline{en\_h}$ (Enable is Logic 0)
  3. `if (en_true) drive(data_rails); else if (!en_false) drive(S_X); else drive(Hi-Z);`

---

### **4. The execution Pipeline (step_delta)**

The simulation advances in discrete "Delta" steps via the `step_delta` loop:

1. **Evaluate:** Every gate in `current_stack` reads its input nets (from `net_matrix_physical`), performs Dual-Rail math, and drives its 4-bit result into the target net's `net_matrix` (Mailbag).
2. **Melt & Resolve:** The system iterates through "dirty" nets. The 4-bit Mailbag is passed through the `Resolve_LUT` to determine the new 3-bit Physical State.
3. **Event Injection:** If the Physical State changed, all downstream gates (found via `adj_array`) are pushed to `next_stack`.
4. **Swap:** `next_stack` becomes `current_stack`, and the cycle repeats.

#### **Determinism via Double-Buffering**
The use of `current_stack` and `next_stack` ensures that all gates within a single delta step see the exact same "snapshot" of the physical world. No gate can see the output of another gate evaluated in the same delta, preventing race conditions and ensuring 100% deterministic simulation.

#### **Gate Deduplication**
The engine uses a `current_tick_id` and a `last_touch` field in each `Gate` struct. If multiple nets driving a gate change in the same delta, the gate is only pushed to the `next_stack` once, eliminating redundant evaluations and significantly lowering the Internal Cost Factor (ICF).

---

### **5. Melt-Phase & Resolution Logic**

#### **Dirty Net Tracking**
To avoid $O(N)$ sweeps of the netlist, the engine uses a `net_dirty` bitmask and a `dirty_nets` stack. Only nets that received a drive "vote" during the Evaluate phase are processed during Resolution. The bitmask ensures each net is only added to the `dirty_nets` stack once per cycle.

#### **Priority Resolution (Resolve_LUT)**
The 16-entry LUT maps the 4-bit Mailbag `[SH SL WH WL]` to a 3-bit physical state based on these priority rules:
1. **Strong Overrides:** Strong Low (5), Strong High (6), or Strong X (7) always override Weak states (1-3).
2. **Strong Contention:** If both Strong Low and Strong High are driven simultaneously, the LUT resolves to `STATE_S_X`.
3. **Weak Resolution:** If only weak lanes are driven, the presence of both Weak Low and Weak High results in `STATE_W_X`.
4. **Floating:** If no lanes are driven (`0000`), the state becomes `STATE_HI_Z`.

---

### **6. Sequential & Specialized Logic**

* **Clock-Edge Detection:** DFFs (`GATE_DFF_P`, `GATE_DFF_N`) compare the current physical state of the clock net against the `last_state` stored in the `Gate` struct to detect transitions.
* **SRAM Cells:** Use the `last_state` to maintain persistence when the Write Enable (WE) net is low.
* **Mappings:**
  - `0=AND`, `1=OR`, `2=NAND`, `3=NOR`, `4=XOR`, `5=XNOR`, `6=NOT`, `7=TRISTATE`, `8=PULLUP`, `9=PULLDOWN`.
  - `10=DFF_P`, `11=DFF_N`, `12=DLATCH`, `13=DFF_AR`, `14=SRAM`.

---

### **7. HighZ Metric Framework**

The HighZ engine is tuned using a **Balanced Scorecard** approach to ensure the "ship" is both fast and robust.

#### **Optimization Philosophy**
While **GEPS** (Gates * Events Per Second) and **ICF** (Internal Cost Factor) measure raw engine ability against mainstream competitors, the optimization phase focuses on a multi-objective balance between throughput, memory, and scalability.

#### **Core Performance Metrics**
* **Throughput (GEPS & EPS):** Total simulation work done per second, measured across both sparse (low event density) and heavy-toggle designs.
* **Latency (Time-To-Result):** The duration from netlist ingestion and memory elaboration to the generation of the first physical waveform.
* **Memory Footprint:** Precise tracking of bytes-per-gate and bytes-per-net, ensuring peak runtime memory (RSS) remains within cache-friendly limits.

#### **Quality & Robustness Metrics**
* **Scalability:** Ensuring that the engine's $O(D)$ complexity (where $D$ is the number of dirty nets) scales linearly as designs grow from thousands to millions of gates.
* **Event-Density Sensitivity:** Minimizing engine overhead during ڈیزائن-idle phases while maintaining stability during high-activity bursts.
* **Determinism & Reproducibility:** Guaranteeing that the bitwise dual-rail model produces bit-perfect, time-consistent results across every run for any given set of inputs.
