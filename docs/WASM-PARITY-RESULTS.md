# WattWise Studio 2.0.0-rc2 — Native / WASM / Decimal / JS Parity Results

All parity assertions were executed against:
- **Native C++17**: `g++ 16.1.0` (`x86_64-w64-mingw32`, `native_parity_runner.exe`)
- **Browser WebAssembly**: `em++ 7.0.5` (`wattwise_wasm.wasm`, SHA-256 `ff3bacd901d8ba68104a9505dc6daf6a01302ec711ac2a0882ee2831dac0da8d`) inside Chromium `160.0.8195.19`
- **Independent Mathematical Oracle**: Python `decimal.Decimal`
- **Frozen RC4 Reference JS**: `tests/reference/rc4-js/{fixtures,core,studio}.js` (SHA-256 verified) under Node.js `v24.11.1`

Raw machine-readable results: `native-evidence/studio/wasm-parity/parity-results.json` (**67/67 passed**).

## Selected Reference Parity Table

| Test Case | Native C++17 | Browser WASM | Decimal Oracle | RC4 JS | Status |
|---|---:|---:|---:|---:|---|
| 75 W fan x 2 x 8 h x 30 d (kWh) | `36` | `36` | `36` | `36` | PASS |
| 30 W BLDC fan x 2 x 8 h x 30 d (kWh) | `14.4` | `14.4` | `14.4` | `14.4` | PASS |
| Efficiency savings & % | `21.6` / `60%` | `21.6` / `60%` | `21.6` / `60%` | `21.6` / `60%` | PASS |
| Comprehensive household 30 d (kWh) | `142.95` | `142.95` | `142.95` | `142.95` | PASS |
| Progressive bill at 142.95 kWh (INR) | `757.70` | `757.70` | `757.70` | `757.70` | PASS |
| Optimized scenario household (kWh) | `99.45` | `99.45` | `99.45` | `99.45` | PASS |
| Optimized progressive bill (INR) | `497.80` | `497.80` | `497.80` | `497.80` | PASS |
| Scenario saved kWh & INR | `43.50` / `259.90` | `43.50` / `259.90` | `43.50` / `259.90` | `43.50` / `259.90` | PASS |
| Reconciliation 142.95 vs 180 (kWh / %) | `37.05` / `25.9181532%` | `37.05` / `25.9181532%` | `37.05` / `25.9181532%` | `37.05` / `25.9181532%` | PASS |
| Moving-average forecast w=3 / w=2 (kWh) | `150` / `165` | `150` / `165` | `150` / `165` | `150` / `165` | PASS |
| Backtest w=2 MAE / RMSE / MAPE | `45` / `45` / `25%` | `45` / `45` / `25%` | `45` / `45` / `25%` | `45` / `45` / `25%` | PASS |
| Annualized energy / cost / avoided CO2e | `522` / `3118.8` / `21.75` | `522` / `3118.8` / `21.75` | `522` / `3118.8` / `21.75` | `522` / `3118.8` / `21.75` | PASS |
| Lexical negative underflow (`-1e-999`) | Error code `1` | Error code `1` | Rejected | Rejected | PASS |
| Subnormal overflow (`1e-310` vs `1`) | Error code `2` | Error code `2` | Overflow | Rejected | PASS |
| Billing overflow (`MAX_VALUE * 2`) | Error code `2` | Error code `2` | Overflow | Rejected | PASS |
| Repeated execution (2,000 WASM calls) | `activeAllocations == 0` | `activeAllocations == 0` | N/A | N/A | PASS |
