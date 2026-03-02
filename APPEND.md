# HighZ Architecture Staging Area (APPEND)

This document is the **exclusive authorized location** for agents to propose architectural changes, structural updates, or logic refinements meant for `SNAPSHOT.md` or `TECH_SPEC.md`. 

**Governance Rules:**
1. Agents have **no write access** to `SNAPSHOT.md` or `TECH_SPEC.md`.
2. All proposed updates must be appended to this file for manual review and merging by the project lead.
3. This process ensures the integrity of the frozen core while allowing for documented architectural evolution.
4. Architectural and performance optimizations are not backported to `SNAPSHOT.md` or `TECH_SPEC.md` until they have been completed and audited. This prevents documentation drift during the optimization phase.

---

## 1. PROPOSED AMENDMENTS TO SNAPSHOT.md
*(Should contribute to the bootstrap manifest and directory structure only)*

### 1.1 Add ROADMAP.md to Architectural Manifest
**Proposed Change:** Update Section 4 (Telemetry & Reporting Infrastructure) or a new section to include `ROADMAP.md`.
**Rationale:** The `ROADMAP.md` file defines the strategic optimization phases and performance philosophy of the engine, serving as a critical meta-documentation component for long-term development.

### 1.2 Update Core Data Structures to Bit-Vectoring
**Proposed Change:** Update Section 5 (Breadboard Core Data Structures) to reflect the replacement of the `dirty_nets` stack with the `dirty_vector` (64-bit aligned bitmask array).
**Rationale:** Phase 3 of the roadmap has optimized dirty net tracking from an $O(D)$ stack to a hardware-accelerated $O(N/64)$ bit-vector scan.

### 1.3 Document Transition to Structure of Arrays (SoA)
**Proposed Change:** Update Section 5 to reflect the partitioning of the `Breadboard` struct into contiguous, cache-aligned arrays (`gate_types`, `gate_output_nets`, etc.) for improved data locality.
**Rationale:** Transition from the original AoS (Array of Structures) layout allows for linear cache-line processing as defined in Phase 2 of the Roadmap.

## 2. PROPOSED AMENDMENTS TO TECH_SPEC.md
*(Should focus on API, algorithms, logic models, and metric definitions)*

### 2.1 Refactor Melt-Phase & Resolution Logic
**Proposed Change:** Update Section 5 (Melt-Phase & Resolution Logic) to describe the "Scan-and-Skip" bit-vector mechanism and the branchless `mark_net_dirty` implementation.
**Rationale:** Eliminates pipeline stalls identified in the `s526` sentinel analysis and improves performance in designs with high event density.

## 3. OTHER PROPOSED AMENDMENTS
*(General procedural or roadmap adjustments)*

### 3.1 Establish formal Optimization Backporting Policy
**Proposed Change:** Formally document that the core manifests (`SNAPSHOT.md` and `TECH_SPEC.md`) remain frozen golden references during performance optimization phases. Updates to these manifests are only authorized following a successful `FULL_AUDIT` of the completed feature set.
