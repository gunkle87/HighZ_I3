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

