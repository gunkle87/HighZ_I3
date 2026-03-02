# HighZ Optimization History

Purpose: chronological record of optimization passes, outcomes, and notable regressions.

This file is append-only for operational history.
Canonical constraints live in `TECH_SPEC.md`.

---

## 2026-03-02 - Governance Reset (RGR-0001)

Summary:
1. Re-separated document responsibilities:
   - `TECH_SPEC.md` -> Core Canon
   - `SNAPSHOT.md` -> Bootstrap manifest
   - `HISTORY.md` -> pass chronology
2. Rewrote `AGENTS.md` into enforceable policy format.
3. Added machine-verifiable canon assets under `canon/`.
4. Added verification and hook installation scripts under `tools/`.
5. Added pre-commit guard for canon edits.

Reason:
- Prior mixed narrative/checklist usage caused drift and inconsistent audits.

Follow-up:
- Use staged entries in `APPEND.md` for future canon/snapshot changes.
