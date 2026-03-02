# HighZ Performance Optimization Audit Template

This document defines the governance standard for reporting validated performance optimizations. Each entry must follow this tabulated format to ensure visual alignment and comparability across audit cycles.  Pay special attention to character count and spacing within the table. This needs to be maintained to ensuure human readibility.

---

## Optimization: [Descriptive Title]

**Description:** [Clear summary of architectural or implementation changes.]  
**Audit Timestamp:** [YYYY-MM-DD HH:MM]

### **Performance Audit Table (GEPS & ICF Comparison)**

| Class      | Circuit   | Baseline GEPS | Current GEPS | Delta (%) | Baseline ICF | Current ICF |
| :---       | :---      | :---          | :---         | :---      | :---         | :---        |
| ISCAS-85   | c17       | 1.60e+07      | 2.22e+07     | +38.75%   | 62.46        | 45.03       |
| ISCAS-85   | c432      | 3.14e+07      | 3.09e+07     | -1.59%    | 31.87        | 32.35       |
| ISCAS-85   | c499      | 3.82e+07      | 3.34e+07     | -12.57%   | 26.20        | 29.91       |
| ISCAS-85   | c880      | 3.13e+07      | 3.12e+07     | -0.32%    | 31.94        | 32.08       |
| ISCAS-85   | c6288     | 4.19e+07      | 4.32e+07     | +3.10%    | 23.86        | 23.16       |
| **Summary**|**AvgComb**| **3.18e+07**  | **3.22e+07** | **+5.47%**| **35.27**    | **32.51**   |
| ISCAS-89   | s27       | 4.66e+07      | 4.35e+07     | -6.65%    | 21.45        | 22.99       |
| ISCAS-89   | s298      | 5.36e+07      | 5.60e+07     | +4.48%    | 18.67        | 17.85       |
| ISCAS-89   | s382      | 6.06e+07      | 6.10e+07     | +0.66%    | 16.50        | 16.40       |
| ISCAS-89   | s526      | 5.57e+07      | 6.06e+07     | +8.80%    | 17.94        | 16.49       |
| ISCAS-89   | s820      | 3.47e+07      | 3.48e+07     | +0.29%    | 28.79        | 28.75       |
| **Summary**| **AvgSeq**| **5.02e+07**  | **5.12e+07** | **+1.52%**| **20.67**    | **20.50**   |
| **Audit**  | **Global**| **4.10e+07**  | **4.17e+07** | **+3.50%**| **27.97**    | **26.50**   |

---

### **Governance Rules**
1. **Precision:** GEPS must be in scientific notation; ICF must be a 2-decimal float.
2. **Persistence:** Full metric reports must be archived in `tests/bench_archive/`.
3. **Readability:** Summary and Audit rows must be clearly bolded.
