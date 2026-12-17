# WattWise Studio 2.0.0-rc1 — Migrated Capability Matrix

All 16 requested analytical capabilities and supporting validation services execute in compiled C++17 via WebAssembly (`dashboard/wasm/wattwise_wasm.wasm`, ABI v2). JavaScript handles only DOM rendering, browser state, SVG presentation, file input/download, and UTF-8 JSON marshaling through `dashboard/scripts/wasm-bridge.js`. No migrated calculation has a silent JavaScript fallback.

| Capability | Authoritative C++ Source | C++ Symbol(s) | WASM ABI Operation | Browser Call Site | Status |
|---|---|---|---|---|---|
| Appliance consumption (1–366 days) | `src/consumption_estimator.cpp`, `src/appliance.cpp`, `src/energy_calculator.cpp` | `estimate_consumption`, `EnergyCalculator::daily`, `Appliance` | `estimate_consumption` | `WW.energy`, `WWStudio.estimate` | Migrated (C++17 WASM) |
| Appliance & reading validation | `src/appliance.cpp`, `src/consumption_comparison.cpp` | `Appliance`, `ComparableReading` | `validate_appliance` | `WWStudio.appliance` | Migrated (C++17 WASM) |
| Household aggregation (1–31 days) | `src/appliance_catalog.cpp`, `src/energy_calculator.cpp`, `src/analytics.cpp` | `ApplianceCatalog`, `EnergyCalculator::household_period`, `analyze` | `analyze_household` | `WW.analyze` | Migrated (C++17 WASM) |
| Category aggregation | `src/analytics.cpp` | `analyze`, `CategoryShare` | `analyze_household` | `WW.analyze`, `donut`, `analytics` | Migrated (C++17 WASM) |
| Appliance & category share % | `src/analytics.cpp` | `ApplianceShare::percent`, `CategoryShare::percent` | `analyze_household` | `appliance`, `analytics`, `donut` | Migrated (C++17 WASM) |
| Flat & progressive tariffs | `src/tariff.cpp` | `FlatTariff::cost`, `ProgressiveTariff::cost`, `estimate_bill` | `billing` | `WW.billing` | Migrated (C++17 WASM) |
| Itemized tariff breakdown | `src/tariff_breakdown.cpp`, `src/tariff.cpp` | `itemize_bill`, `TariffBreakdown` | `billing` | `WW.billing`, `tariff()` table | Migrated (C++17 WASM) |
| Tariff expenditure curve | `src/tariff.cpp` | `FlatTariff::cost`, `ProgressiveTariff::cost` | `tariff_curve` | `WW.tariffCurve`, `tariffCurve()` | Migrated (C++17 WASM) |
| Efficiency comparison | `src/consumption_estimator.cpp`, `src/tariff.cpp` | `compare_efficiency` | `compare_efficiency` | `WWStudio.efficiency` | Migrated (C++17 WASM) |
| Expected vs observed screening | `src/consumption_comparison.cpp` | `compare_energy`, `assess_appliance`, `screening_label` | `compare_energy`, `assess_appliance` | `WWStudio.compare`, `WWStudio.health` | Migrated (C++17 WASM) |
| Household bill reconciliation | `src/consumption_estimator.cpp` | `reconcile_household` | `reconcile_household` | `WWStudio.reconcile` | Migrated (C++17 WASM) |
| Savings scenarios | `src/scenario.cpp`, `src/tariff.cpp` | `compare`, `Scenario`, `ScenarioBilling` | `scenario_compare` | `WW.scenario` | Migrated (C++17 WASM) |
| Moving-average forecasting | `src/forecast.cpp`, `src/history.cpp` | `forecast`, `validate_history`, `preceding_period` | `forecast`, `history_series` | `WW.forecast`, `WW.series` | Migrated (C++17 WASM) |
| Rolling-origin backtesting | `src/forecast_evaluation.cpp`, `src/history.cpp` | `backtest` | `backtest` | `WW.backtest` | Migrated (C++17 WASM) |
| MAE, RMSE and MAPE | `src/forecast_evaluation.cpp` | `evaluate_predictions` | `evaluate_predictions`, `backtest` | `WW.evaluate`, `WW.backtest` | Migrated (C++17 WASM) |
| Sustainability & CO2e projections | `src/sustainability.cpp` | `project_savings`, `Projection` | `project_savings` | `WW.projection` | Migrated (C++17 WASM) |
| Strict decimal / lexical negative underflow | `src/wasm_bridge.cpp`, `src/csv_codec.cpp` | `parse_strict_number_token` | `parse_number` | `WW.number` | Migrated (C++17 WASM) |
| Calendar validation & history | `src/history.cpp` | `validate_date`, `preceding_period`, `validate_history` | `validate_period`, `previous_period`, `validate_history` | `WW.validPeriod`, `WW.previous`, `WW.history` | Migrated (C++17 WASM) |
| Household profile validation | `src/appliance.cpp`, `src/tariff.cpp`, `src/history.cpp`, `src/energy_calculator.cpp` | `Appliance`, `Tariff`, `validate_history`, `household_period` | `validate_profile` | `WWStudio.validate`, `WWStudio.decode` | Migrated (C++17 WASM) |

## Non-Migrated (Explicitly Retained Outside Browser WASM)

- **Native CLI & CSV Persistence (`src/main.cpp`, `src/repositories.cpp`, `src/report_writer.cpp`, `src/studio_tool.cpp`)**: Disk repositories, backup/recovery, protected report-staging preflight, and console text UI remain native C++ executables (`wattwise.exe`, `studio_tool.exe`), per the offline browser privacy boundary.
- **CSV File Parsing & Schema Checking (`dashboard/scripts/reports.js`)**: Retained in JS for browser `File` reading, schema header matching, and formula-injection CSV escaping; all derived analytical verification of imported CSV bundles (`analysisDataset`) routes through `WW.analyze`, `WW.billing`, `WW.energy`, and `WW.history` (C++17 WASM).
- **UI Presentation & SVG Rendering (`dashboard/scripts/app.js`)**: DOM construction, Midnight & Coral theme switching, pagination, sorting/filtering UI state, and SVG/conic-gradient rendering remain in JavaScript, consuming authoritative C++ values directly (zero JS recalculation of migrated metrics).
