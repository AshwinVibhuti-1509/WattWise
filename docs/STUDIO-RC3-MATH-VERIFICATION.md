# WattWise Studio RC3 — mathematical verification

Independent Decimal arithmetic below is compared to actual output of the strict GCC-built C++ companion. Illustrative synthetic fixtures, not measured household consumption or official tariff rates.

| Fixture | Decimal reference | C++ raw value | Result |
|---|---:|---:|---|
| Fans estimate | 36.000000000000 | 36 | PASS |
| Alternative | 14.400000000000 | 14.399999999999999 | PASS |
| Savings | 21.600000000000 | 21.600000000000001 | PASS |
| Reduction percent | 60.000000000000 | 60.000000000000007 | PASS |
| Full household tariff savings | 129.600000000000 | 129.60000000000002 | PASS |
| Bill absolute difference | 37.050000000000 | 37.050000000000011 | PASS |
| Bill relative difference percent | 25.918153200420 | 25.918153200419734 | PASS |

## Equations and assumptions

- Fans: 75 × 2 × 8 × 30 ÷ 1000 = 36 kWh.
- Comparable illustrative 30 W fans: 14.4 kWh; potential saving 21.6 kWh (60.0%).
- Financial comparison uses a complete household bill: synthetic total 142.95 kWh becomes 121.35 kWh; illustrative progressive tariff (first 100 kWh at ₹4, next 100 at ₹6, remainder ₹8, fixed ₹100) changes from ₹757.70 to ₹628.10, difference ₹129.60.
- The separate cross-slab test starts at 110 kWh and changes to 88.4 kWh; the same tariff produces ₹106.40 savings, not an arbitrary marginal-rate multiplication.
- Aggregate reconciliation: reported 180 kWh minus estimated 142.95 kWh gives +37.05 kWh (absolute 37.05), or 25.91815320% relative to estimate.
- The estimated total reflects assumed effective daily hours, not meter readings. Annual projections multiply the same daily estimate by 365. Zero denominators are unavailable; nonfinite outcomes are rejected. Bill observations are never attributed to individual appliances.

## Executed verification

47 new C++ checks, 30 existing Studio comparison checks, and 63 new browser assertions passed. The browser assertions include 6 Decimal estimation comparisons, 14 C++/JavaScript comparisons (6 estimates, 4 efficiency, 4 reconciliation), and 10 responsive checks; these are subsets of 63, not additional test counts. The seven table comparisons above are separate Decimal checks against the actual C++ CLI values and overlap mandatory fixtures. No unpublished auditor tests were used.

Strict C++ flags: `-std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2`. See raw execution logs and browser JSON in the engineering archive.
