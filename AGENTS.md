# HighZ Repository Agent Policy

Version: RGR-1.1
Scope: Entire repository

## 1. Command Authority

1. Default mode is constrained execution.
2. Read-only actions are implicitly allowed when directly requested.
3. State-changing actions require explicit approval token `APPROVED`.
4. `APPROVED` is scoped to the most recent proposal only.
5. Scope overrides use explicit directives in the form `DO: <scope>`.
6. If no proposal is pending, `APPROVED` is invalid.

## 2. Core Tenets (Non-Negotiable)

1. Resolved net state model is 3-bit, 7-state logic.
2. Melt phase model is 4-lane, 4-bit mailbag (`WL`, `WH`, `SL`, `SH`).
3. Gate evaluation uses dual-rail bitwise logic (`L`, `H`) as the canonical mechanism.
4. State advancement uses the three-phase `step_delta` contract:
   - Evaluate
   - Melt and Resolve
   - Event Injection

Core-tenet implementation files:
- `includes/highz.h`
- `core/breadboard.c`
- `core/primitives.c`

Guarded core implementation files:
- `core/compiler.c`
- `core/linker.c`
- `core/primitives.h`

## 3. Authorization Tiers

1. Standard edit (non-core): `APPROVED`.
2. Core implementation edit (non-tenet): `DO: CORE_EDIT` + `APPROVED`.
3. Canon or tenet change: `DO: CANON_CHANGE` + `APPROVED`.

## 4. Mandatory Tenet Impact Notice

Before any state-changing proposal, include this notice exactly:

```text
TENET_IMPACT: NONE | POTENTIAL | REQUIRES_CANON_CHANGE
TENETS_AFFECTED: <list or NONE>
AUTH_PATH: APPROVED | DO: CORE_EDIT | DO: CANON_CHANGE
```

Interpretation:
1. `NONE`: no core file or canon impact identified.
2. `POTENTIAL`: touches guarded core files; tenet impact not expected but possible.
3. `REQUIRES_CANON_CHANGE`: touches core-tenet files or canonical governance files.

Authorization mapping:
1. `TENET_IMPACT=NONE` -> `APPROVED`.
2. `TENET_IMPACT=POTENTIAL` -> `DO: CORE_EDIT` + `APPROVED`.
3. `TENET_IMPACT=REQUIRES_CANON_CHANGE` -> `DO: CANON_CHANGE` + `APPROVED`.

## 5. Document Roles

1. `TECH_SPEC.md`
   - Role: Core Canon only.
   - Content: Non-negotiable architecture and algorithm contracts.
   - Edit policy: Restricted to `DO: CANON_CHANGE`.
2. `snapshot.md`
   - Role: Bootstrap manifest for rebuilding repository structure.
   - Content: Required directories, files, and boot sequence.
3. `APPEND.md`
   - Role: Staging queue for proposed canon/snapshot changes.
   - Content: Proposed entries only, with status and rationale.
4. `HISTORY.md`
   - Role: Optimization and pass chronology.
   - Content: Narrative history and completed pass outcomes.

## 6. Audit Modes

1. `FULL_AUDIT_CORE`
   - Read-only.
   - Scope: `includes/`, `core/`, `TECH_SPEC.md`, `canon/`.
   - Excludes by default: `tests/`, `bin/`, `benchmarks/`, `perfops/`.
   - Deliverable: invariant compliance report mapped to file paths.
2. `FULL_AUDIT_REPO`
   - Read-only.
   - Scope: full repository inventory.
   - Deliverable: structure, drift, and staging alignment report.
3. `FULL_AUDIT`
   - Alias of `FULL_AUDIT_CORE` unless user explicitly requests repo-wide scope.

## 7. PERFOP Directive

When user issues `PERFOP`:
1. Use `perfops/template.md` as blueprint source.
2. Parse latest benchmark block from `tests/bench_history.log`.
3. Emit one row per circuit and summary record.
4. Use `.summary-row` for `AvgComb` and `AvgSeq`.
5. Use `.audit-row` for `Global`.
6. Keep all outputs under `perfops/`.

## 8. Action Matrix

| Action | Default | Required Authorization |
| :--- | :--- | :--- |
| Read/list/search/analyze | Allowed | None |
| Edit non-core docs/scripts | Blocked | `APPROVED` |
| Edit guarded core files | Blocked | `DO: CORE_EDIT` + `APPROVED` |
| Edit core-tenet/canon files | Blocked | `DO: CANON_CHANGE` + `APPROVED` |
| Build/test/run binaries | Blocked | `APPROVED` |
| Network fetch | Blocked | Explicit request or approved proposal |
| Delete/move files | Blocked | `APPROVED` |

## 9. Style and Hygiene

1. Brace style:
   - Opening brace on new line, one tab beyond parent declaration/command.
   - Body aligned to opening brace indentation.
   - Closing brace on its own line, followed by a blank line.
2. No interior function comments unless explicitly requested for debugging.
3. No transient output in repository root.
4. Terminal captures and simulation outputs must stay in `tests/` or `perfops/`.

## 10. Compliance Enforcement

1. Canon invariants are machine-verified via `tools/verify_canon.ps1`.
2. Checksum baseline is tracked in `canon/checksums.sha256`.
3. Git hooks are installed through `tools/install_hooks.ps1`.
4. Hook blocks canon/tenet edits unless `HIGHZ_ALLOW_CANON_EDIT=1`.
5. Hook blocks guarded core edits unless `HIGHZ_ALLOW_CORE_EDIT=1`.
6. Verifier reports `TENET_IMPACT` from touched files for every hook invocation.

## 11. Change Workflow

1. Emit Tenet Impact Notice.
2. Propose change scope.
3. Receive matching authorization.
4. Implement only within approved scope.
5. Update `APPEND.md` if canon/snapshot impact exists.
6. Run verifier when execution approval includes command execution.
