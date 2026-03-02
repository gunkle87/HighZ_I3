# Repository Agent Policy

## 1) Approval Gate
   Default mode is constrained execution.
   1. Read-only actions are implicitly approved when directly requested by the user.
   2. Read-only actions include: listing files, reading files, searching text, and analysis/reporting.
   3. Read-only actions must not modify files, run builds/tests, execute scripts, or access network resources beyond requested lookup tasks.
   4. Any state-changing action requires explicit approval in the form: `APPROVED`.
   5. `APPROVED` applies only to the most recent agent proposal.
   6. If no proposal is pending, `APPROVED` is invalid.
   7. State-changing actions include: editing files, deleting/moving files, running scripts, building, testing, and any command that changes project state.
   8. Approval is scoped. Only the approved step/task may be executed.
   9. Override requires explicit user instruction: `DO: <scope>`.

## 2) Project Constraints
   1. Intellectual property and code source:
      - Do not reuse, reproduce, or adapt code from external libraries, patented ideas, or previous projects.
      - Every line of code must be original work designed for the HighZ engine.
   2. Backup protocol:
      - Use canonical backup naming: `HighZ_DDMMYY_HHMM.tar.gz`.
   3. Style invariants:
      - Opening braces on a new line, indented one tab beyond parent declaration/command.
      - Code enclosed in braces should align with the brace.
      - Closing braces on their own line, followed by a blank line.
      - No interior function comments unless specifically requested for debugging.
   4. File hygiene:
      - No transient files, logs, or diagnostic outputs may be created in or moved to the root directory.
      - All terminal captures and simulation results must be directed to the `tests/` or `perfops/` directories.

## 3) Documentation
   1. HighZ bootstrap manifest is maintained in the file `SNAPSHOT.md`.
   2. Technical specifications are maintained in the file `TECH_SPEC.md`.
   3. Agents are strictly prohibited from modifying these files directly. All proposed architectural changes, structural updates, or logic refinements must be recorded in `APPEND.md`.
   4. `APPEND.md` serves as the exclusive staging area for manifest updates. This prevents accidental overwriting of the original core specifications.

## 4) Architectural freeze
      1. Prohibit any modifications to `includes/highz.h`, `core/compiler.c`, or `core/breadboard.c` that alter the structural model defined in `SNAPSHOT.md` or the engine logic defined in `TECH_SPEC.md`.
      2. Ensure all logic gate evaluations continue to use the Dual-Rail Bitwise implementation (L-Rail/H-Rail) without introducing branching logic into the evaluation primitives.
      3. Maintain the three-phase 'step_delta' execution loop (Evaluate, Melt & Resolve, Event Injection) as the exclusive method for state advancement.
      4. Any new diagnostic or telemetry tools must interface with the Breadboard struct via existing API pointers (e.g., net_matrix, gate_matrix) rather than refactoring the underlying data structures.
      5. Validate all changes against the `tests/primitive_validator.c` to ensure 100% logic integrity and zero regressions in the 16-entry Resolve_LUT priority table.

## 5) Perfops (Performance optimization for human readibility)
      1. When user issues command PERFOP:
         1. Open `perfops/template.md` and treat everything from the first character (<!DOCTYPE html>) to </html> as the HTML PERFOP_STYLE blueprint.
         2. Treat everything from '# HighZ Performance Optimization Audit' to the end of the file as the Markdown PERFOP_MD blueprint.
         3. Extract metrics for EVERY circuit and summary record found in the LATEST entry of 'tests/bench_history.log' (GEPS in scientific notation, ICF as 2-decimal floats).
         4. Map each log record to a table row in the output files. Use the '[ROW_TEMPLATE]' from `perfops/template.md` to generate one row per record.
         5. Apply '.summary-row' class to rows where Circuit is 'AvgComb' or 'AvgSeq', and '.audit-row' to 'Global'.
         6. This directive does not superscede current benchmark documentation requirements.

## 6) Full Compliance Audit
      1. When user issues command FULL_AUDIT:
         1. **Architecture & Logic Verification**  
            - Compare the current repository structure against the expected architecture defined in **SNAPSHOT.md**.
            - Validate the complete engine implementation against the APIs, logic models, and algorithmic specifications defined in **TECH_SPEC.md**.
            - Identify and report all deviations from the core architectural and technical blueprints.

         2. **Constraint Compliance**  
            - Validate that all code conforms to the constraints, behavioral rules, and agent-bound limits defined in **AGENTS.md**.

         3. **Unscoped Additions**  
            - Detect any architectural components, subsystems, or abstractions present in the codebase that are *not* defined within **SNAPSHOT.md** or **TECH_SPEC.md**.
            - Classify each as: *Benign extension*, *Ambiguous*, or *Non-compliant architectural drift*.

         4. **Staging Audit**
            - Review **APPEND.md** and verify that any previously proposed and subsequently implemented changes align perfectly with the recorded staging entries.
            - Ensure no pending staging proposals have been partially or improperly integrated into the frozen core.

         5. **Recommendations**  
            - For any legitimate architectural additions discovered, prepare recommended entries for **APPEND.md**.  
            - **Explicit Prohibition:** Do **not** propose or include any modifications to **SNAPSHOT.md** or **TECH_SPEC.md**.

         6. **Read Only**
            - All audits are to be conducted as read only. Do not make any edits unless requested otherwise.

         7. **Deliverables**  
            - A structured audit report detailing alignments, deviations, additions, and verified staging implementations.
            - Findings must be explicit, reproducible, and mapped to file paths or modules.

         8. **Success Criteria**  
            - Complete, gap‑free validation of repository structure and engine logic.
            - Verified alignment between implemented changes and `APPEND.md` records.
            - No contamination of protected documents.

## 7) Documentation Staging
   1. The `APPEND.md` file is the only authorized location for agents to add new information meant for `SNAPSHOT.md` or `TECH_SPEC.md`.
   2. Agents have no write access to `TECH_SPEC.md` or `SNAPSHOT.md`. Any task requiring manifest updates must be performed as an append operation to `APPEND.md`.
   3. This staging process ensures that all architectural evolutions are reviewed and manually merged by the user, maintaining the integrity of the frozen core.
