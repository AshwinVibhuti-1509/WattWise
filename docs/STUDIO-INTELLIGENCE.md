# WattWise Studio RC3 — automatic estimation and reference comparisons

## Consumer workflow
My Appliances opens in Quick Estimate mode. Choose a catalogue item or custom appliance, edit rated input power, quantity and effective daily operating hours. Presets are optional. The live estimate shows the selected period, one day, a representative 30-day period and a 365-day projection assuming unchanged daily use. Appliance Specifications opens optional documented-reference fields; Measured Consumption opens optional observed-reading fields. Neither is needed to estimate energy. User-reported observations are not inferred from catalogue values, estimates or a household bill.

## Estimation contract
Energy (kWh) = power (W) × quantity × equivalent full-power hours/day ÷ 1000 × days. The new C++ service accepts 1–366 days, using the validated Appliance model and accepted daily equation. Existing scenario/analytics period controls retain 1–31 days. Rated power > 0 and ≤ 1,000,000 W; quantity 1–1000; effective hours 0–24. Effective hours are **not necessarily elapsed clock runtime**. For variable-load/thermostatically controlled equipment, default equivalent full-power hours are editable illustrative assumptions, not manufacturer-specific consumption or a measured duty cycle. Annual projections assume identical use every day and are not forecasts or actual annual consumption.

## Efficiency Scorecard
Select an appliance and supply a reference description and alternative input power. Suggested fan/BLDC and incandescent/LED comparisons are generic illustrative technology examples. The user must confirm comparable capacity, delivered service, quantity and effective usage; no certified efficiency or performance equivalence is inferred. Compare the same hours and quantity. Savings = baseline appliance estimate − alternative estimate; percentage = savings ÷ baseline × 100 (N/A for zero baseline). Recalculate the complete household tariff for the original total and the total after substituting the alternative. The original household does not change. Missing tariff is N/A; configured zero charge is numeric zero. No savings guarantee. The reference text and confirmation are session-local and the displayed comparison is cleared upon changing inputs or rendering a different view.

## Consumption Insights and bill reconciliation
Consumption Insights reports highest estimated consumer, daily and annual estimates, and links to the existing non-destructive Savings Studio. Enter a user-reported household bill consumption, source description (omit account numbers and personal details), and billing period 1–366 days. The estimate extrapolates the current inventory and equivalent daily hours over that period. Report signed and absolute difference and relative difference to estimate, undefined for zero estimate. Missing inventory, different seasonal conditions and hours, variable loads, losses and period differences may explain gaps. Household totals are aggregate observations, not evidence about a particular appliance. Bill comparison inputs are session-local and not written to profile JSON, C++ data, or browser storage.

## Anomaly Screening
The original comparable expected-versus-observed service remains unchanged. A missing observation means unavailable screening, but does not prevent estimated consumption or reference-based efficiency comparison. A local versioned household-profile import may include actual user-supplied reference/observation values under the existing schema; no new fabricated measurements or unsupported meter import format. Energy anomalies are not electrical defect diagnoses.

## C++ commands (after build_studio)
```
studio_tool estimate 75 2 8 30
studio_tool efficiency 75 2 8 30 30 36 --comparable none
studio_tool efficiency 75 2 8 30 30 142.95 --comparable progressive 100 100 4 200 6 unlimited 8
studio_tool reconcile 142.95 180 30
```
The C++ service receives numeric assumptions; source and comparability evidence are user-supplied UI context. The CLI accepts decimal text using the existing strict CSV parser. The browser implements equivalent local simulations and does not run the C++ process. Separate native console and transfer remain available.

## Boundaries
No manufacturer database, certified rating comparison, bill OCR, automatic meter connection, fault diagnosis, or external network service. No invented household readings. A 30-day estimate and 365-day projection are illustrative. The profile schema and all original persistence/report contracts remain unchanged.
