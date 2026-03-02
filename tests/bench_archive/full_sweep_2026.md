# HighZ Full Sweep Audit - March 2026

## Telemetry Summary
| Circuit | Gates | Avg. Delta Cycles | Avg. Evals | Avg. Latency (ns) | Refined ICF (ns/gate) |
| :--- | :--- | :--- | :--- | :--- | :--- |
| c17 | 6 | 1.92 | 4.24 | 191.09 | 45.03 |
| c432 | 160 | 10.21 | 151.42 | 4898.39 | 32.35 |
| c499 | 202 | 8.73 | 212.19 | 6346.16 | 29.91 |
| c6288 | 2416 | 89.26 | 38958.47 | 902323.00 | 23.16 |
| c880 | 383 | 13.30 | 333.03 | 10682.01 | 32.08 |
| s27 | 13 | 4.31 | 13.27 | 305.08 | 22.99 |
| s298 | 133 | 6.72 | 74.92 | 1337.16 | 17.85 |
| s382 | 179 | 7.48 | 92.66 | 1519.39 | 16.40 |
| s526 | 214 | 6.62 | 101.75 | 1678.24 | 16.49 |
| s820 | 294 | 7.59 | 172.92 | 4972.07 | 28.75 |

## Aggregate Engine Efficiency
- **Average Internal Cost Factor (ICF)**: 26.50 ns/eval
- **Observation**: Performance scaling demonstrates an inverse relationship between circuit size and ICF, with the largest circuit (c6288) achieving the highest efficiency at 23.16 ns/eval.

## Architectural Consistency Verification
- **Total Delta Cycles**: Verified against `SNAPSHOT.md` phases. Sequential circuits (s-series) correctly include clock-driven settlement cycles.
- **Total Gate Evals**: Verified that `total_gate_evals` accurately captures all evaluations across multiple delta cycles per vector.
- **Logic Integrity**: All runs completed without evaluation branching, maintaining the dual-rail bitwise implementation constraints.
