# **HighZ Engine — API, Internal Structures & Resolution Logic**

# **1. API Reference (Human-Readable Format)**

Below are the primary public-facing APIs used to construct, configure, and execute a HighZ simulation.
Each entry lists:

* **Return Type**
* **Parameters**
* **What it does**
* **Example Use Case**

---

## **`init_breadboard`**

**Return Type:** `int`
**Signature:** `init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count)`

**Description:**
Initializes all memory required for a simulation, including:

* `net_matrix` (4-bit drive accumulator)
* `net_matrix_physical` (3-bit resolved states)
* `gate_matrix`
* `pin_array`
* `adj_array`
* Internal scheduling stacks and bitmasks

Returns `0` on success, non-zero on failure (allocation or size mismatch).

**Example Use Case:**
Allocate a simulation environment for a 5k-gate combinational design:

```c
Breadboard bb;
init_breadboard(&bb, 8000, 5000, 12000, 16000);
```

---

## **`destroy_breadboard`**

**Return Type:** `void`
**Signature:** `destroy_breadboard(Breadboard* bb)`

**Description:**
Frees every structure created during initialization. Safe to call after any simulation run.

**Example Use Case:**

```c
destroy_breadboard(&bb);
```

---

## **`bind_gate_function`**

**Return Type:** `void`
**Signature:** `bind_gate_function(Gate* g, uint8_t type)`

**Description:**
Assigns the correct evaluator function to a gate based on its `type` ID.
The function pointer determines which primitive (AND, XOR, DFF, etc.) evaluates the gate during the delta cycle.

**Example Use Case:**

```c
Gate* g = &bb.gate_matrix[i];
bind_gate_function(g, GATE_XOR);
```

---

## **`link_pins`**

**Return Type:** `int`
**Signature:** `link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count)`

**Description:**
Maps a gate’s input pins to physical net IDs.
This populates the `pin_array`, which allows constant-time lookup during evaluation.

Returns `0` on success.

**Example Use Case:**

```c
uint32_t ins[2] = { netA, netB };
link_pins(&bb, gate_id, ins, 2);
```

---

## **`step_delta`**

**Return Type:** `void`
**Signature:** `step_delta(Breadboard* bb)`

**Description:**
Executes one full **delta cycle**:

1. Evaluates all currently scheduled gates
2. Accumulates their drive strengths into `net_matrix`
3. Resolves dirty nets via the `Resolve_LUT`
4. Schedules downstream gates
5. Swaps the event stacks for the next iteration

This is the core advancement function of the entire engine.

**Example Use Case:**

```c
for (int i = 0; i < 20; i++)
    step_delta(&bb);
```

---

# **2. Gate Type Mapping**

These IDs are compiled into the engine and used by the linker to select evaluation primitives:

| ID | Gate Type            |
| -- | -------------------- |
| 0  | AND                  |
| 1  | OR                   |
| 2  | NAND                 |
| 3  | NOR                  |
| 4  | XOR                  |
| 5  | XNOR                 |
| 6  | NOT                  |
| 7  | TRISTATE             |
| 8  | PULLUP               |
| 9  | PULLDOWN             |
| 10 | DFF_P (posedge)      |
| 11 | DFF_N (negedge)      |
| 12 | DLATCH               |
| 13 | DFF_AR (async reset) |
| 14 | SRAM cell            |

**How this is used:**
The integer is stored in each `Gate` struct.
`bind_gate_function()` switches on this ID to assign the correct evaluation function pointer.

---

# **3. Dirty Net and Melt-Phase Implementation**

The HighZ engine uses an **event-driven melt phase** to resolve net contention efficiently.

## **`net_dirty` (byte-array bitmask)**

* A 1-bit flag per net
* Tracks whether a net has already been added to `dirty_nets`
* Prevents duplicate pushes during the same delta cycle
* Ensures melt-phase resolution scales with *actual activity*, not total net count

## **`dirty_nets` (stack of net IDs)**

* A push-only list of nets that were driven this cycle
* Consumed during resolution in FIFO or LIFO order
* Ensures only touched nets are processed

---

## **Melt & Resolve Algorithm (Simplified):**

1. **Gate evaluation:**
   Each active gate ORs its 4-lane “vote” into `net_matrix[net]`.

2. **Dirty net recorded:**
   If this is the first write this cycle, push net → `dirty_nets`.

3. **Resolve pass:**
   For each entry in `dirty_nets`:

   * Look up the 4-bit Mailbag value
   * Pass it into the 16-entry `Resolve_LUT`
   * Update `net_matrix_physical`
   * If physical state changed → enqueue downstream gates
   * Clear Mailbag + dirty flag

---

# **4. Resolve_LUT — 16-Entry Priority Table**

The LUT takes a 4-bit lane mask:

```
[SH SL WH WL]
```

It maps directly to a final 3-bit physical state.

## **Priority Rules (Human-Readable)**

### **1. Strong beats Weak**

If **SL** or **SH** is set:

* Weak lanes are ignored
* Output is strong Low, strong High, or strong X

### **2. Strong Contention**

If **SL = 1** *and* **SH = 1**:

* Output is `STATE_S_X`

### **3. Weak Resolution**

If only **WL**/**WH** bits are set:

* One → weak Low or weak High
* Both → `STATE_W_X`

### **4. No Drive**

If mask is `0000`:

* Output is `STATE_HI_Z`

This LUT makes resolution **branch-free** and constant-time.

---

# **5. Dual-Rail Bitwise Logic (Readable Format)**

Every physical logic state is converted into two rails:

| State    | L | H |
| -------- | - | - |
| Logic 0  | 1 | 0 |
| Logic 1  | 0 | 1 |
| X / Hi-Z | 1 | 1 |

This allows branch-free gate evaluation using only bitwise math.

---

## **XOR (Dual-Rail)**

**Goal:** True if an odd number of inputs are 1.

Steps:

1. `res_h = XOR(all high rails)`
2. `any_x = OR(input_is_x)`
3. Outputs:

   * `L = (!res_h | any_x)`
   * `H = (res_h | any_x)`

**Meaning:**
If any input is unknown, both rails set → output becomes X.

---

## **XNOR**

Exact opposite of XOR.

* `L = (res_h | any_x)`
* `H = (!res_h | any_x)`

---

## **Tristate**

Enable input is dual-rail:

* **Enable = 1:** Drive data rails
* **Enable = 0:** Drive Hi-Z
* **Enable = X:** Drive strong X to reflect contention/ambiguity

Computation:

```
en_true  = (!en_l && en_h)
en_false = ( en_l && !en_h)

if (en_true)      → drive(data)
else if (!en_false) → drive(S_X)
else              → drive(Hi-Z)
```