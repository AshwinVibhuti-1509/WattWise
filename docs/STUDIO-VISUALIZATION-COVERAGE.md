# WattWise Studio RC4 — final visualization coverage review

Authoritative RC3 clean SHA-256 `89f1957484288327125e5aae6015994e4bffe7c243767b57ecf90093571438f2`; engineering SHA-256 `d287ab2bb937783e0da762a7f57bf2910298119e3962115c093379828c63cec2`. The 150 and 1,017 original content fingerprints were verified. Review inspected `dashboard/scripts/app.js`, `core.js`, `studio.js`, `reports.js`, `styles/main.css`, the actual rendered standalone HTML and the synthetic CSV/JSON fixtures. No new calculations or storage semantics were needed.

| Requested visualization | RC3 inspection | RC4 disposition / implementation | Data, interpretation and limitations |
|---|---|---|---|
| Household energy distribution | Home disclosure and Insights doughnut | Retained; category inspection now displays unrounded kWh as well as share | Appliance estimate; zero total = no distribution |
| Appliance consumption rankings | Horizontal bars and ranked table | Retained; raw kWh available in bar title | Selected-period estimates, top 12 plot / top 100 table |
| Category-wise consumption | Category doughnut and totals table | Retained, not duplicated | Top seven plus remaining group when >8 categories; table shows top 100 |
| Conventional vs efficient alternative | Efficiency Scorecard paired bars | Retained; paired bar titles expose unrounded value | Only after user confirms comparable service; no measurements inferred |
| Estimated vs billed household | Consumption Insights reconciliation paired bars | Retained | Explicit user-reported aggregate + billing days, no appliance attribution |
| Expected vs observed appliance | Anomaly Screening paired bars | Retained | Compatible days, quantity, effective hours; up to 12 comparable assessments |
| Consumption anomaly deviations | Ranked table and per-device text only | **Added signed common-scale percentage bars**, semantic status colors and focus details | Selected filter, comparable observations only, max 12; unavailable excluded |
| Baseline vs optimized energy | Savings Studio paired bars | Retained | Hypothetical scenario; N/A if unavailable |
| Baseline vs optimized expenditure | Savings Studio paired bill bars | Retained | Whole-house bills recalculated; absent vs configured zero distinguished |
| Individual appliance savings contribution | Table only | **Added signed common-scale kWh bars**, ranked by magnitude, max 12 | Negative values extend left; unchanged zero; all source rows remain unchanged |
| Progressive tariff expenditure curve | 21 samples with categorical x positions | **Replaced with numerical x-axis curve** including exact finite boundaries and selected point in displayed domain | 0–max(300, min(1e6, 1.5×selected)) kWh; charges at zero include fixed fee; out-of-range or overflow is disclosed, selected bill retained |
| Historical consumption trends | Source/granularity/date filtered SVG line | Retained; history point inspection now displays raw numeric value | Completed periods only, no connection across gaps; categorical period axis, sampled if >160 |
| Moving-average forecasts | Dashed projected segment, used-history markers, history table | Retained; corrected legend wording to coral, raw point inspection | Target forecast is not an observed reading |
| Actual vs backtested predictions | Square markers and error connector over historical series, results table | Retained; **added keyboard inspection for backtest points** with actual, predicted and error | Only prior consecutive observations; no invented history |
| Forecast absolute errors | Table plus error connectors | **Added separate latest-12 absolute-error bars** | kWh error, chronological latest 12, table latest 100; insufficient history = no invented errors |
| Historical heatmaps | Insights and History calendar group grids | Retained | Selected history source only; latest 12 year/month groups; blank = missing, not zero |
| Applicable imported C++ report data | Consumption ranking, history, scenario, forecast and evaluation chart previews | Retained; common bar titles give raw kWh | Schema-validated local previews, not independently authenticated. Imported scenario uses two separately scaled charts: compare exact labels, not cross-chart bar lengths. Not all CSV schemas need a graph. |

## Scientific and visual boundaries

All new charts are presentation-only and consume the existing validated results. The signed chart uses a common symmetric ±max scale over displayed values. Zero is centered; missing data are not converted to zero. Anomaly colors use the existing semantic `error`, `amber` and analytical `cyan` tokens. Blue reference values and coral scenario highlights remain; the approved dark/light palette and navigation are not redesigned. Positive consumption, savings and percent labels preserve existing display rounding, while raw floating-point values are available in the new point/track titles and focus details (not a promise of exact decimal arithmetic). Charts with many rows are intentionally bounded and tables or page controls retain details.

Dense SVG axes are still compact on very narrow devices; numeric point selection and tables provide alternatives. Mobile tables scroll internally. This is not a comprehensive WCAG or cross-browser certification. No actual real household measurements, inferred appliance readings, hourly data, public deployment or electrical fault diagnosis are introduced.

## Verification evidence

418/418 preserved Studio browser assertions (175 + 180 + 63) passed on the exact RC4 HTML. 116/116 new focused checks passed: 34 domain/interaction assertions, 80 responsive chart visibility/layout assertions and two error/network assertions (see raw results for exact names). Existing 30 comparison and 47 intelligence C++ checks passed under strict GCC 14.2.0. The full older C++ and frozen Visual browser suites were preserved, not rerun in this review. Native Windows and file navigation certification remain pending.
