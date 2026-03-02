# HighZ Engine Technical Specification (Core Canon)

Version: Canon-1.0
Status: Non-negotiable core contract

This file defines the immutable architectural and logic contracts of HighZ.
Optimization history and pass narration are intentionally excluded and belong in `HISTORY.md`.

---

## 1. Canonical Data Representation

### 1.1 Resolved Net State (3-bit, 7-state)

The resolved physical state is encoded as a 3-bit value with fixed mapping:

- `STATE_HI_Z = 0`
- `STATE_W_LOW = 1`
- `STATE_W_HIGH = 2`
- `STATE_W_X = 3`
- `STATE_UNINIT = 4`
- `STATE_S_LOW = 5`
- `STATE_S_HIGH = 6`
- `STATE_S_X = 7`

This mapping is canonical and must not be remapped.

### 1.2 Melt-Phase Mailbag (4-lane, 4-bit)

Drive accumulation uses a 4-bit lane nibble:

- `LANE_WL = 0x1`
- `LANE_WH = 0x2`
- `LANE_SL = 0x4`
- `LANE_SH = 0x8`

Multiple drivers accumulate by bitwise OR into the same mailbag.

### 1.3 Dual-Rail Bitwise Logic

Resolved states are transformed to dual rails:

- Logic 0 -> `L=1, H=0`
- Logic 1 -> `L=0, H=1`
- X and Hi-Z -> `L=1, H=1`

Primitive evaluation is branch-minimized and rail-driven.

Canonical formulas:

- AND: `L_out = OR(L_in)`, `H_out = AND(H_in)`
- OR: `L_out = AND(L_in)`, `H_out = OR(H_in)`
- XOR/XNOR: parity on high rail plus explicit unknown propagation mask

---

## 2. Canonical Execution Contract (`step_delta`)

State advancement is exclusively three-phase per delta cycle:

1. Evaluate
   - Gates in `current_stack` read previous settled physical state.
   - Gates drive mailbag lanes for output nets.
2. Melt and Resolve
   - Dirty nets are scanned and mailbags resolved through `Resolve_LUT[16]`.
   - Resolved physical state is updated when changed.
3. Event Injection
   - Downstream gates are enqueued into `next_stack` when source net state changes.

After phase 3, stack buffers swap and the next delta begins.

No alternative advancement model may replace this contract.

---

## 3. Canonical Resolution Rules

`Resolve_LUT` is a 16-entry priority table from mailbag nibble to resolved state.

Required behavior:

1. Strong lanes override weak lanes.
2. Strong low + strong high contention resolves to `STATE_S_X`.
3. Weak low + weak high contention resolves to `STATE_W_X`.
4. Empty mailbag resolves to `STATE_HI_Z`.

---

## 4. Canonical Public API Contract

The canonical API set is:

- `init_breadboard(Breadboard* bb, uint32_t net_count, uint32_t gate_count, uint32_t pin_count, uint32_t adj_count)`
- `destroy_breadboard(Breadboard* bb)`
- `bind_gate_function(Breadboard* bb, uint32_t gate_id, uint8_t type)`
- `link_pins(Breadboard* bb, uint32_t gate_id, uint32_t* inputs, uint32_t count)`
- `step_delta(Breadboard* bb)`

Gate type ID mapping:

- `0=AND`, `1=OR`, `2=NAND`, `3=NOR`, `4=XOR`, `5=XNOR`, `6=NOT`, `7=TRISTATE`, `8=PULLUP`, `9=PULLDOWN`
- `10=DFF_P`, `11=DFF_N`, `12=DLATCH`, `13=DFF_AR`, `14=SRAM`

---

## 5. Canonical Structure Requirements

The `Breadboard` model must preserve these structural capabilities:

- Mailbag and physical state storage per net
- Dirty net tracking with bit-vector scan capability
- Gate scheduling via double-buffered stacks
- Gate input pin indirection via linear pin array
- Net-to-gate adjacency indexing for event injection
- Gate de-duplication per delta tick

Implementation may change layout details but not these capabilities.

---

## 6. Modification Policy

1. `TECH_SPEC.md` is restricted.
2. Changes require explicit scope directive `DO: CANON_CHANGE`.
3. Proposed canon modifications must be staged in `APPEND.md` before integration.
4. Canon invariants are enforced by `tools/verify_canon.ps1` and `canon/checksums.sha256`.
