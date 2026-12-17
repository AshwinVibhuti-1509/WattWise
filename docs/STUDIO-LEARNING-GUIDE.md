# WattWise Studio 2.0.0-rc2 — page-by-page learning and viva guide
**Faculty demonstration companion · C++17 central academic deliverable · Compiled C++17 WebAssembly browser runtime**

## 1. Mental model: what runs where?

WattWise is an electricity consumption **estimation and analysis** system, not a connected electricity meter. The native C++ console (`wattwise`) and companion (`studio_tool`) store validated appliances, tariff and historical records in CSV files and calculate energy, bills, scenarios, forecasts and reports. In **Studio 2.0.0-rc1**, the browser website genuinely executes those **exact same compiled C++17 analytical services** (`src/*.cpp`) directly inside WebAssembly (`dashboard/wasm/wattwise_wasm.wasm`, compiled via Emscripten `em++`). JavaScript remains responsible for browser UI state, Midnight & Coral DOM rendering, SVG charts, local file selection, and the versioned UTF-8 JSON WASM bridge (`dashboard/scripts/wasm-bridge.js`).

Flow: Compiled C++17 WebAssembly module (`wattwise_wasm.wasm`, SHA-256 verified at startup) ↔ caller-owned-memory C ABI (`src/wasm_bridge.cpp`, ABI v2) ↔ `core.js` / `studio.js` adapters ↔ `app.js` UI + SVG charts. Separate one-way CSV/JSON interchange continues to connect the browser with native disk repositories; browser actions never write to native C++ CSV directories, and if WebAssembly fails to initialize, Studio fails closed with **no silent JavaScript calculation fallback**.

## 2. Exact mathematical model

Let P be rated input power (W), q quantity, h effective full-power-equivalent hours/day, d number of days. Calculations use validated unrounded floating-point numbers; presentation usually rounds to two decimal places.

| Quantity | Formula / implementation meaning |
|---|---|
| Daily energy | E_day = P × q × h / 1000 kWh |
| Selected-period energy | E_i = E_day × d |
| Household estimate | E_total = Σ E_i |
| Category energy and share | E_category = Σ E_i for appliances in that category; share = 100 × E_category / E_total, undefined if E_total=0 |
| Appliance share | 100 × E_i / E_total, undefined for zero total |
| Flat tariff | B(E) = fixed charge F + rate r × E |
| Progressive tariff | B(E) = F + Σ r_i × max(0, min(E,U_i) − L_i), with the unlimited final slab using E instead of U_i. Thresholds are cumulative; L_1=0 and later L_i is the previous U. Fixed charge applied once. |
| Efficiency alternative | E_alt = P_alt × q × h × d / 1000. User confirms comparable service. Household revised = E_total − E_base_appliance + E_alt. |
| Efficiency savings | ΔE = E_base_appliance − E_alt; percent = 100 × ΔE / E_base_appliance (N/A at zero); Δcost = B(E_total) − B(revised household) |
| Household reconciliation | Δ = E_reported − E_estimated; absolute difference = |Δ|; relative deviation = 100 × Δ / E_estimated, N/A when estimate is zero |
| Appliance screening | Δ = E_observed − E_expected; deviation = 100 × Δ / E_expected, N/A if expected is zero or evidence incompatible |
| What-if scenario | E'_i = P_i × q_i × h'_i × d / 1000; per-appliance saved = E_i − E'_i; household ΔE = E_total − Σ E'_i |
| Scenario percent and cost | Reduction = 100 × ΔE / E_total if E_total>0; financial savings = B(E_total) − B(Σ E'_i). No configured tariff → N/A, configured zero-charge tariff → numeric zero. |
| Moving-average forecast | F_t = (Σ E_(t−j), j=1…n) / n, requiring n consecutive completed periods of same granularity and source. Implementation uses an incremental mean for numerical stability. |
| Rolling-origin backtest | For each eligible historical t, predict using only its n preceding consecutive observations. Error e_t = |actual_t − predicted_t|. |
| MAE | Σ e_t / m, where m is number of evaluated predictions |
| RMSE | √(Σ e_t² / m); implementation uses scaled squares to avoid unnecessary overflow |
| MAPE | Mean of 100 × e_t / actual_t over nonzero actuals only; no eligible actuals → N/A |
| Annual estimate | Daily estimate × 365, assuming unchanged everyday usage |
| Annualized scenario | Selected representative 28–31-day scenario savings × 12, only with explicit monthly assumption. Applies to energy and configured financial savings. |
| Emissions | E × user-supplied factor (kg CO₂e/kWh); avoided emissions = ΔE × factor; absent factor → N/A |

Source: `src/energy_calculator.cpp`, `analytics.cpp`, `tariff.cpp`, `tariff_breakdown.cpp`, `consumption_estimator.cpp`, `consumption_comparison.cpp`, `scenario.cpp`, `forecast.cpp`, `forecast_evaluation.cpp`, `sustainability.cpp`, and the ABI v2 bridge `src/wasm_bridge.cpp`. In **Studio 2.0**, `dashboard/scripts/core.js` and `studio.js` are thin adapters calling the compiled C++17 WebAssembly module (`wattwise_wasm.wasm`), whereas in **historical Studio RC4** (preserved separately as an immutable fallback), `core.js` and `studio.js` executed parallel JavaScript calculations. `app.js` renders results.

### Numerical example (comprehensive synthetic household, 30 days)
Water heater 60, fans 54, television 12, laptop 9.75, bulbs 7.2 → **142.95 kWh**. Tariff first 100 at ₹4, next 100 at ₹6, remainder at ₹8, fixed ₹100: B(142.95)=100+400+42.95×6=**₹757.70**. Optimization: fans 8→6 hours, heater 1→0.5 hours → contributions 13.50 and 30.00 kWh. Revised=99.45 kWh, cost=100+99.45×4=₹497.80. Total savings=43.50 kWh and ₹259.90, reduction≈30.43%. Because the scenario crosses a slab boundary, savings cannot be calculated using a single arbitrary per-unit rate.

## 3. Page-by-page explanation

### Home / onboarding
**Purpose:** give an ordinary user an immediate understanding of estimated electricity and cost. Choose Build my home, Explore demonstration home, or import existing WattWise data. Home shows household kWh, selected-period illustrative bill, appliance count, potential preset savings and screening summary. Expand Where your energy goes for ranked estimated-consumption bars. A fresh empty household has 0 energy, absent tariff (N/A bill), and no comparable observations.
**Explain the graph:** longest horizontal bar = highest estimated consumer, not faulty appliance. Insights exposes category shares. **C++ concepts:** `Appliance`, `ApplianceCatalog`, `EnergyCalculator`, `Tariff`, `Analytics`; classes, encapsulation, iteration and virtual methods.

### My Appliances
**Inputs:** name/category, power W, quantity, effective daily hours; optional room/model, reference and observation. Catalogue has 19 illustrative options; completely custom records are supported. Quick Estimate is default; advanced specifications and measured mode are optional. Editor estimates daily, selected period, 30 days, annual energy from draft values. Saving commits only validated records; an invalid draft does not change charts. Duplicate, edit, remove and undo operate on the current browser profile, not the C++ dataset.
**Practical use:** identify what actually consumes energy. A refrigerator's equivalent full-power hours are not necessarily clock runtime; the default is generic and editable.
**C++:** `appliance.cpp`, `appliance_catalog.cpp`, `energy_calculator.cpp`, `consumption_estimator.cpp`, `repositories.cpp`. Constructors, validation, vector storage, stable identifiers, exception handling and file I/O.

### Appliance Health — Efficiency Scorecard
**Inputs:** select appliance, reference alternative, alternative power; explicitly confirm comparable capacity/service, quantity and effective usage. Press Calculate efficiency comparison after edits. Paired bars show baseline versus alternative estimated kWh. Larger bar means more estimated energy under those assumptions. Bill savings use whole-house tariff.
**Demonstrate:** standard fixture, Fan (two 75 W fans × 8 h/day × 30) → 36.0; 30 W alternative → 14.4; 21.6 kWh saved = 60%. Not a certified efficiency rating. **C++:** `compare_efficiency` in `consumption_estimator.cpp`, tariff polymorphism; optional results and const inputs.

### Appliance Health — Consumption Insights
**Inputs:** expand Reconcile household electricity bill, enter reported aggregate energy, 1–366 billing days and source. Calculate. Paired estimated vs reported bars show reconciliation, not individual consumption. Use comprehensive fixture, 180 kWh/30 days, source "Synthetic demonstration bill": difference 37.05 kWh, relative +25.92%. Missing inventory, variable load, effective hours and differing dates can explain discrepancy. Never attribute the gap to a device. **C++:** `reconcile_household`, `estimate_consumption` in `consumption_estimator.cpp`; arithmetic, validation, `std::optional`.

### Appliance Health — Anomaly Screening
**Inputs:** comparable observed reading (and optional documented reference), matching period, quantity and effective hours. A supplied but incompatible reference makes expected value unavailable, rather than silently replacing it. If no documented reference is supplied, rated estimate is the expected basis. Default low/high thresholds are 10% and 25% (illustrative, configurable). Below −low = Below reference; from −low through +low = Within range; >low through high = Elevated; >high = Significant anomaly. Zero expected = unavailable.
**Graphs:** paired bars show each comparable expected/observed kWh; signed percentage chart uses a common centered axis, right = above expected, left = below. Badge and source text communicate evidence and uncertainty. Use `demos/studio-screening.json`: synthetic heater 60 vs 85 → +41.67%; fans 54 vs 63 → +16.67%; bulbs 7.2 vs 7.4 → +2.78%. Other records lack observations. The chart filters by screening status, and only comparable values appear. These constructed numbers are not measured and do not establish electrical defects. No hazardous testing or repair advice.
**C++:** `consumption_comparison.cpp` (`compare_energy`, `assess_appliance`), structs, optional values, finite-result validation, enum screening classification.

### Insights
**Inputs:** analysis period (1–31 days), active dataset, currently selected history source/granularity. Ranked bars show top appliances; category doughnut divides total into categories. Select a category to inspect share and kWh. Category table gives quantities and percentages. Historical heatmap groups actual supplied records by month/year or day/month, never invents hourly load. Blank is missing, not zero.
**C++:** `analytics.cpp`, `history.cpp`, maps for category aggregation, sorting with stable tie-breaking, pure computations.

### Savings Studio
**Inputs:** operating-hour sliders or precise 0–24 values, period, optimization/custom preset, optional annual assumption and emission factor. Apply preset for the comprehensive fixture. Paired bars show baseline versus revised household energy and estimated expenditure. Signed contribution graph shows positive saved kWh to the right, increased energy to the left, zero on the center line. Values update on valid commits. Invalid values restore accepted hours. Save comparison preserves the original scenario inputs in memory; does not overwrite the household. Reset/undo is available.
**C++:** `scenario.cpp`, `sustainability.cpp`, `tariff.cpp`; maps, non-destructive copies, polymorphism, exception handling, optional billing/projections. **Limitations:** hypothetical changes, not measured savings; equivalent use and tariff are assumptions.

### Advanced Lab — Tariff Explorer
**Inputs:** unconfigured/zero/flat/progressive, fixed charge, rates and cumulative upper thresholds, exact energy or slider. Maximum 64 slabs including unlimited final slab. Cost curve now plots actual numerical consumption x-coordinates, inserts all in-range finite boundaries, and identifies selected consumption where in range. The graph starts at fixed charge at zero, then slopes equal marginal rates. Focus/click a point to inspect exact energy and charge. Range is bounded; if plotting unrelated points overflows, the selected bill remains visible and chart becomes unavailable. The tariff table shows used/unused slabs and incremental charges. No utility tariff is asserted.
**C++:** `tariff.hpp`, `tariff.cpp`; abstract base class, virtual destructor, `FlatTariff` / `ProgressiveTariff`, runtime polymorphism, constructors and invariant validation.

### Advanced Lab — Historical consumption
**Inputs:** daily/monthly granularity, source, as-of date, optional start/end filters. Current or incomplete periods are excluded by the as-of target; different source classes are not merged. Blue history line plots supplied records; gaps are not connected. The calendar heatmap shows recorded periods only. Table gives date, source, units and continuity. History can come from imported profiles or C++ reports/fixtures; Studio does not claim live meter data. **C++:** `history.cpp`, `repositories.cpp`; chronological sorting, calendar validation, CSV, duplicate prevention.

### Advanced Lab — Forecast Lab
**Inputs:** granularity, source, as-of date, window size (daily 1–365, monthly 1–120). With comprehensive fixture monthly history 120/150/180 kWh and as-of 2026-12-01, window 3 forecasts **150 kWh** for December; there are insufficient observations for backtesting with n=3. Switch to window 2: forecast **165 kWh**, November backtest prediction=(120+150)/2=135 vs actual synthetic history 180, absolute error 45. MAE=RMSE=45, MAPE=25%. Blue historical points, outlined observations used, coral dashed forecast and square backtest markers are different series. Focus a backtest marker for exact actual/predicted/error. New error bars show latest 12 evaluated periods (window 1 gives 30, 30 kWh errors). Table provides actual/predicted/error; no fake points when data insufficient. **C++:** `forecast.cpp`, `forecast_evaluation.cpp`, `history.cpp`; algorithms, vectors, numeric operations, chronological data-leakage prevention. Moving average is not machine learning.

### Advanced Lab — Sustainability / Technical architecture
Sustainability opens Savings Studio's optional projections. Enter a factor only if the user supplies a documented value; factor 0.5 here is illustrative and not an official Indian grid factor. At 43.5 kWh saved, representative monthly annual projection 522 kWh and ₹3,118.80; illustrative avoided 21.75 kg CO₂e for selected period. Technical architecture explains the actual one-way C++ export/browser import workflow and domain/service/repository layers. **C++:** `sustainability.cpp`, `report_writer.cpp`, repository and service modules.

### Reports
**Inputs:** local JSON profile or C++ CSV file(s). Preview validates supported headers, values, dataset identity and tariff consistency; it does not authenticate readings. Supported report data can show ranked kWh, selected historical series, original/revised scenario charts, forecast or evaluation errors. Imported scenario uses independent scales, so compare numeric labels. Search/sort and preview CSV export are local. Use `demos/verified-reports/Analysis report/` (select all applicable CSV files) and explicitly Use consistent analysis in simulation. Other report types can be previewed individually with matching report metadata. Never export into C++ dataset reserved paths. Browser CSV transfer creates a separate fresh C++ identity when explicitly imported with companion.
**C++:** `csv_codec.cpp`, `report_writer.cpp`, `repositories.cpp`, `studio_tool.cpp`; streams, escaping, validation, exception handling, protected path and identity policies.

### Settings
Choose light/dark/system appearance. Keyboard focus and reduced-motion preferences are respected. Household profile data are not silently stored; only suitable non-sensitive theme preference may be retained. No mathematical calculation happens here.

## 4. Suggested 7–10 minute faculty demonstration

1. **C++ first:** launch the native console (`wattwise.exe` / `wattwise`), select fresh synthetic demo or guided demo. Show the household, calculation formula and ₹757.70 progressive estimate. Explain private CSV persistence and tariff inheritance.
2. Open Studio 2.0 (`website/index.html` or offline `dashboard/index.html`). Point out **`C++17 / WebAssembly — Active`** in the sidebar footer and open **Engine diagnostics** to show the verified `.wasm` SHA-256, ABI v2, `sizeof(long double)` (16 bytes), and live C++ invocation counter. Explore comprehensive demonstration; show Home and Insights (`142.95 kWh`, `₹757.70`).
3. My Appliances → create editable copy or build a fresh home, add two fans using Quick Estimate; show `36 kWh` and no measured observation required. For a fast demo, switch to standard fixture for `75 W` vs `30 W` comparison (`21.6 kWh` / `60%`). Return to comprehensive fixture before the next step.
4. Appliance Health → Consumption Insights; enter `180 kWh`, `30` days, source `"Synthetic demonstration bill"`. Explain `+37.05 kWh` / `+25.92%` and aggregate-only limitation. Import synthetic screening profile via Reports, then show three comparable devices, paired bars and deviations. Distinguish observed-like fixture data from actual observations.
5. Switch dataset picker back to Comprehensive. Savings Studio → Optimization preset. Show `43.50 kWh` and `₹259.90` estimated savings, then signed contributions `13.5` and `30.0`. Recalculate full progressive bills.
6. Advanced Lab → Tariff Explorer: show `100`/`200 kWh` boundaries and fixed fee, selected `142.95 kWh` point. Forecast Lab: show `n=3` forecast `150`, then `n=2` forecast `165` and error `45`. Explain no look-ahead.
7. Reports: import genuine C++ synthetic analysis CSV bundle; preview and explicitly activate only if useful. Show **Engine diagnostics** again to demonstrate that the C++ WASM invocation counter increased while `activeAllocations` stayed `0`. Close with limits and C++ source architecture. No claim that the browser writes C++ repository files or that anomalies diagnose faults.
*(Historical note: in the earlier RC4 fallback, browser calculations ran in parallel JavaScript; in Studio 2.0, browser analytical calculations invoke compiled C++17 via WebAssembly.)*

For a five-minute version, prioritize C++ demo, Insights, Quick Estimate, Savings Studio and Forecast Lab. Use the frozen Visual RC3 academic report/presentation as the approved central deliverable; this guide is supplemental. For team presentation, member 1 explains model/storage, member 2 explains tariff/forecast/validation, member 3 explains scenario/visualization and limitations. This is a suggested allocation, not a claim of individual contributions.

## 5. Viva questions and concise answers

1. **Watt vs kWh?** Watt is power; kWh is energy, the integral of power over time. For constant equivalent load, W×h/1000.
2. **Why effective hours?** Variable-load equipment does not always draw rated power; equivalent full-power hours are an editable approximation, not measured duty cycle.
3. **Why no AI?** Deterministic formula-based energy estimates and moving averages are transparent and meet academic scope.
4. **What is encapsulation?** Appliance fields are controlled by validated constructors and public accessors; invalid values are rejected.
5. **Why classes and structs?** Classes hold invariants/behavior; structs carry results such as forecast or comparison outputs.
6. **Why virtual functions?** One tariff interface supports runtime dispatch to different calculation strategies.
7. **What is a progressive slab?** Only incremental consumption in each threshold interval is charged at that interval rate.
8. **Why recompute whole bills?** A reduction may cross a tariff boundary. Marginal rate is not constant for all saved units.
9. **N/A vs zero?** N/A means an unavailable/undefined quantity; configured zero means a valid numeric result.
10. **What if a scenario uses more energy?** Savings become negative; signed bars extend left and do not hide increased consumption.
11. **What makes an alternative comparable?** Equal delivered service, quantity and usage must be confirmed. Generic technology assumptions alone do not prove equivalence.
12. **Can the program detect a faulty appliance?** No. It screens consumption deviation only when evidence is comparable; faults require appropriate professional evaluation.
13. **Why not infer appliance observations from a bill?** Aggregate household energy cannot identify individual loads without independent supporting measurements.
14. **How is percentage deviation calculated?** (Observed−expected)/expected×100; denominator zero or missing comparable data makes percentage unavailable.
15. **What does forecast n=2 mean?** Average of the two most recent consecutive completed compatible periods.
16. **What is rolling-origin validation?** Each historical prediction uses only preceding periods; it is compared to that target's historical value.
17. **MAE vs RMSE?** MAE averages absolute errors; RMSE emphasizes larger errors via squaring before averaging and taking square root.
18. **Why exclude zero actual from MAPE?** Dividing by zero is undefined; MAE and RMSE still use zero actual values.
19. **Why missing periods are not zero?** Zero is a real quantity; missing history is absence of information. Forecast refuses incompatible gaps.
20. **How do you represent uncertainty?** Provenance, illustrative assumptions, optional/N/A outputs, missing-data states, and limited predictions rather than guarantees.
21. **Why use maps and vectors?** Vectors store records and preserve ordered series; maps aggregate categories or associate overrides with IDs.
22. **Why preserve stable IDs?** Reliable editing/deletion and provenance; repository reserves ID authority before issuance to prevent accidental reuse.
23. **What is exception handling used for?** Invalid numeric tokens, unsupported values, malformed CSV, inconsistent records, I/O and overflow failures are rejected.
24. **How are CSV strings safe?** Strict parser validates headers and fields, handles quoted strings; browser renders text rather than executable HTML; exports are locally validated.
25. **What does optional billing mean in C++?** No `Tariff` means no value (`std::optional` empty); a configured zero-rate tariff produces legitimate zero.
26. **How does the browser interact with C++?** In **Studio 2.0**, the browser executes the compiled C++17 analytical services directly in WebAssembly via `src/wasm_bridge.cpp` (ABI v2), while disk CSV repositories remain native-only (`repositories.cpp`) and connect via explicit validated CSV/JSON interchange. (Historically, RC4 ran equivalent calculations in JavaScript rather than WebAssembly.)
27. **How does the tariff curve stay mathematically accurate?** Numeric x-axis with exact in-domain slab boundaries and cost from accepted billing function, not a new approximate tariff formula.
28. **How are the signed charts scaled?** Symmetric scale across displayed absolute values, centered at zero; left negative, right positive. Numeric labels retain units.
29. **Why do chart and table values sometimes display fewer digits?** Display rounding aids readability; calculations retain unrounded floating-point results.
30. **How did you verify this revision?** Newly executed Studio 2.0.0-rc2 verification includes native Windows GCC `16.1.0` C++ suites (preserved M02-R1/final C++, `test_studio`, `test_intelligence`, `test_wasm_bridge`), Emscripten `7.0.5` WebAssembly compilation, 534 preserved Studio browser assertions in Chromium, 67 Native/WASM/Decimal/RC4-JS parity assertions, 45 WW-D012 import validation regression assertions, and 23 runtime/offline/static-hosted/nested-URL assertions. Historical RC3/RC4 verification logs are retained separately as historical records.
31. **What are the main limitations?** Approximate effective hours, illustrative tariffs, incomplete household data, optional observations, simple forecasting, offline session-local browser state, no meter hardware or electrical fault diagnosis.
32. **What did RC4 change in C++?** Nothing in production C++: only browser presentation, verification runner, focused tests and documentation. The central academic computation engine is preserved.
33. **How does Studio 2.0 execute C++ inside the browser?** Emscripten (`em++` 7.0.5) compiles the 13 existing C++17 analytical translation units plus `src/tariff_breakdown.cpp` and `src/wasm_bridge.cpp` into `wattwise_wasm.wasm` with `-fexceptions`. The browser verifies the module's SHA-256, instantiates it, and invokes C++ functions via a narrow C ABI (`ww_wasm_invoke`, ABI v2).
34. **How do you prove the website is running C++ and not JavaScript?** The sidebar displays `C++17 / WebAssembly — Active` only after verified instantiation and `ping`; the **Engine diagnostics** panel shows the verified `.wasm` SHA-256, ABI v2, `sizeof(long double)` (16 bytes), and live per-operation C++ call counts (`ww_wasm_call_count()`); and failing initialization disables all calculations cleanly with zero JavaScript fallback.
35. **How is memory managed across the JS–WASM boundary?** Caller-owned buffers allocated via `ww_wasm_alloc` and freed via `ww_wasm_free` in `try/finally` blocks; `ww_wasm_active_allocations()` returns to `0` after every operation, including exceptions and 2,000+ repeated calls.
36. **How are C++ exceptions propagated to the UI?** `src/wasm_bridge.cpp` catches `std::invalid_argument` (code 1), `std::overflow_error` (code 2), `std::length_error` (code 3), and `std::exception` (code 4), frees buffers safely, and returns structured JSON errors that `wasm-bridge.js` converts into explicit UI errors.
37. **How are lexical negative underflow and `long double` handled?** Raw numeric tokens are validated in C++ using `std::strtod` plus lexical mantissa inspection (`-1e-999` throws `invalid_argument`, while subnormal `1e-310` is preserved so overflow checks work identically across MinGW and WASM). Both x86_64 MinGW and `wasm32` have `sizeof(long double) == 16` and match within `1e-12` relative tolerance.
38. **Why keep native C++ RC4 and CSV repositories?** Disk persistence (`repositories.cpp`), atomic backup recovery, and report isolation stay in native C++ executables; Studio RC4 (`WattWise-Studio-1.2.0-rc4.zip`) remains an immutable academic fallback.

## 6. Reference files for code study
Start with `include/wattwise/appliance.hpp`, `src/appliance.cpp`, `src/energy_calculator.cpp`, `src/tariff.cpp`, `src/tariff_breakdown.cpp`, `src/analytics.cpp`, `src/scenario.cpp`, `src/forecast.cpp`, `src/forecast_evaluation.cpp`, `src/consumption_estimator.cpp`, `src/consumption_comparison.cpp`, `src/repositories.cpp`, `src/report_writer.cpp`, `src/studio_tool.cpp`, and the WebAssembly interoperability layer `include/wattwise/wasm_bridge.hpp` / `src/wasm_bridge.cpp`. For the browser interface, inspect `dashboard/scripts/wasm-bridge.js` (SHA-256 verification, memory ownership, fail-closed ABI v2), `core.js` & `studio.js` (thin WASM adapters), `reports.js` (CSV interoperability), `app.js` (Midnight & Coral view/state/diagnostics), `dashboard/styles/main.css` (theme tokens), `dashboard/build_offline.py` (offline assembly + CSP), `dashboard/build_website.py` (static website distribution), and `build_wasm.ps1` / `build_wasm.sh`.
