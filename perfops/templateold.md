<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="UTF-8">
<style>
  :root {
    --bg: #0b0c10; --bg-alt: #11131a; --fg: #e5e9f0; --fg-muted: #9fa6b2;
    --accent: #61dafb; --border: #2d3748; --summary-bg: #19202d;
    --summary-border: #4fa3ff; --audit-bg1: #1b1f2e; --audit-bg2: #293347;
    --audit-border: #7dcfff; --positive: #38c172; --negative: #e3342f;
    --mono: "JetBrains Mono", "Fira Code", monospace; --sans: system-ui, sans-serif;
  }
  body { background: #0b0c10; color: var(--fg); font-family: var(--sans); padding: 2rem; }
  .page { max-width: 1100px; margin: auto; padding: 2rem; background: rgba(5,7,12,0.9); border-radius: 12px; border: 1px solid rgba(148,163,184,0.25); }
  h1 { color: var(--accent); }
  table { width: 100%; border-collapse: collapse; font-family: var(--mono); margin-top: 1.5rem; font-size: 0.82rem; }
  th, td {
    padding: 0.55rem 0.75rem;
    white-space: nowrap;
    border-bottom: 1px solid rgba(55,65,81,0.9);  /* horizontal */
    border-right: 1px solid rgba(55,65,81,0.9);   /* vertical between columns */
  }
  th:first-child,
  td:first-child {
    border-left: 1px solid rgba(55,65,81,0.9);    /* left edge for full grid */
  }
  th { background: #111827; font-weight: 600; border-bottom: 1px solid rgba(148,163,184,0.5); }
  td.num { text-align: right; font-variant-numeric: tabular-nums; }
  tbody tr:nth-child(even):not(.summary-row):not(.audit-row) { background: rgba(15,23,42,0.7); }
  .summary-row { background: var(--summary-bg) !important; font-weight: 700; border-left: 4px solid var(--summary-border); box-shadow: inset 0 0 8px rgba(79,163,255,0.25); }
  .audit-row { background: linear-gradient(to right, var(--audit-bg1), var(--audit-bg2)) !important; font-weight: 800; border-left: 5px solid var(--audit-border); border-right: 5px solid var(--audit-border); box-shadow: inset 0 0 12px rgba(125,207,255,0.35), 0 0 12px rgba(125,207,255,0.25); }
  .delta-positive { color: var(--positive); font-weight: 600; }
  .delta-negative { color: var(--negative); font-weight: 600; }
</style>
</head>
<body>
<div class="page">
<h1>HighZ Performance Optimization Audit (PERFOP)</h1>
<p>Optimization: [TITLE]</p>
<p><strong>Audit Timestamp:</strong> [TIMESTAMP]</p>
<table>
<thead>
  <tr>
    <th>Class</th>
    <th>Circuit</th>
    <th class="num">Baseline GEPS</th>
    <th class="num">Current GEPS</th>
    <th class="num">Delta (%)</th>
    <th class="num">Baseline ICF</th>
    <th class="num">Current ICF</th>
  </tr>
</thead>
<tbody>
  <!-- data rows go here -->
</tbody>
</table>
</div></body></html>

# HighZ Performance Optimization Audit (PERFOP)

## Optimization: [TITLE]
**Description:** [CHANGES]  
**Audit Timestamp:** [YYYY-MM-DD HH:MM]

| Class | Circuit | Baseline GEPS | Current GEPS | Delta (%) | Baseline ICF | Current ICF |
| :---  | :---    | :---          | :---         | :---      | :---         | :---        |

# HighZ Performance Optimization Audit (PERFOP)

This document tracks all validated performance optimizations made to the HighZ engine.
Each optimization entry must follow the governance template below.

---

## Governance Rules
Every optimization entry must include:
1. **Optimization Heading** — A Level-2 title.
2. **Description** — Clear summary of architectural/implementation changes.
3. **Audit Timestamp** — Exact time of benchmarking.
4. **Performance Audit Table** — Monolithic GEPS & ICF comparison including:
   - Per-circuit data
   - Avg. Comb
   - Avg. Seq
   - Avg. Global

---

## Optimization: [TITLE]

**Description** - [CHANGES]

**Audit Timestamp:** [YYYY-MM-DD HH:MM]

---

## Performance Audit Table (GEPS & ICF)

| Class | Circuit | Baseline GEPS | Current GEPS | Delta (%) | Baseline ICF | Current ICF |
| :---  | :---    | :---          | :---         | :---      | :---         | :---        |
| [CLASS] | [NAME] | [1.00e+00] | [1.00e+00] | [+0.00%] | [0.00] | [0.00] |
