# WattWise Studio 2.0.0-rc2 — Verification Record

This section records **newly executed Studio 2.0.0-rc2 verification** on Windows 11 (`g++ 16.1.0` `x86_64-w64-mingw32`, Emscripten `7.0.5`, Python `3.13.17`, Playwright `1.66.0` / Chromium `160.0.8195.19`, Node `v24.11.1`). The RC4 and RC3 sections further below are **preserved historical evidence**, not newly executed Studio 2.0 checks.

## Newly Executed Studio 2.0.0-rc2 Suites

- **Preserved C++ regression (`verify_final.py --windows`)**: `449` historical M02-R1 passed (`10` Windows POSIX privilege skips), `404` current passed (`15` Windows POSIX privilege skips), `73` M03 checkpoint, `2` overflow reference, `467` Decimal comparisons, `0` compiler diagnostics.
- **Studio / Intelligence / WASM Bridge C++ unit suites**: `30/30` (`test_studio.cpp`), `47/47` (`test_intelligence.cpp`), `30/30` (`test_wasm_bridge.cpp`).
- **Frozen Visual RC3 browser suites**: `368/368` (`52 + 31 + 56 + 27 + 202`).
- **Preserved Studio browser assertions**: `534/534` (`175` browser + `180` design + `63` intelligence + `116` visualization) executed against the WASM-powered `dashboard/index.html`.
- **Native / WASM / Decimal / Frozen RC4 JS parity (`test_wasm_parity.py`)**: `67/67` passed (using the fingerprint-verified frozen RC4 JS oracle in `tests/reference/rc4-js/`).
- **WASM runtime, offline, static-hosted & nested URL (`test_wasm_runtime.py`)**: `23/23` passed.
- **WW-D012 import validation & state preservation (`test_ww_d012.py`)**: `45/45` passed.

To reproduce on Windows: `python tests/verify_studio.py --windows --browser` (add `--wasm` with Emscripten activated to recompile WASM from C++ source).

---

## Historical Studio RC4 record (unchanged)
# WattWise Studio 1.2.0-rc4 — visualization-only review

RC4 extends the approved Studio RC3 browser presentation; it does not change any C++ source, calculation, persistence, household schema, or navigation architecture. The earlier verification record below is **historical RC3 evidence**, not newly executed RC4 checks.

## New RC4 execution
- All 175 Studio, 180 design and 63 intelligence browser assertions passed against the final standalone document (418/418).
- Focused visualization suite: 116/116 passed, including 80 layout/visibility assertions at five widths in both themes, 34 calculation/interaction checks and two error/network checks.
- Strict C++ companion build and 30 existing comparison and 47 intelligence unit checks passed using GCC 14.2.0.
- No browser console/page errors or HTTP(S) requests were observed. Python environment startup emitted an unrelated spreadsheet-runtime warmup warning; raw harness stderr is retained separately from application errors.
- All existing assertion-bearing test files are byte-identical. `verify_studio.py` now runs the additional `tests/test_studio_visualization.py` suite when `--browser` is supplied.
- Full preserved historical/current C++ runner and frozen Visual RC3 browser tests are not counted as newly run by this visualization-only revision. Their sources and previous verified evidence are retained; see private handoff for disposition. Native Windows and direct local-file verification are not certified.

To repeat only the visualization suite: `python tests/test_studio_visualization.py EVIDENCE_DIRECTORY` (development Playwright/Chromium required). The exact offline HTML is tested using the documented browser delivery fallback if managed file navigation is blocked.

---

## Historical Studio RC3 record (unchanged)
# WattWise Studio 1.2.0-rc3 — development verification

## Actual final runs

| Suite | Passed | Skipped | Failed |
|---|---:|---:|---:|
| Frozen historical C++ | 457 | 2 | 0 |
| Preserved current C++ | 415 | 4 | 0 |
| Separate C++ overflow references | 2 | 0 | 0 |
| M03 checkpoint repeat (overlapping) | 73 | 0 | 0 |
| Existing Studio service checks | 30 | 0 | 0 |
| New intelligence C++ checks | 47 | 0 | 0 |
| Existing Studio browser suite | 175 | 0 | 0 |
| Existing Studio design suite | 180 | 0 | 0 |
| New intelligence browser suite | 63 | 0 | 0 |

The preserved C++ runner completed as PASS, using 22 current strict translation units and six current strict link targets plus six historical builds. It reported 467 current Decimal comparisons and 14 historical Decimal comparisons. The six explicit filesystem-denial skips (two historical, four current) require an already-root Linux sandbox to drop child privileges; the present environment is not such a sandbox. No privilege escalation was attempted. The original assertions and skip rules were not weakened. All new and preserved Studio service builds completed with GCC 14.2.0 and the requested strict C++17 flags, without compiler diagnostics. No new sanitizer run is claimed.

Chromium 144.0.7559.96 executed the exact delivered standalone HTML using an offline context and in-memory document loading, because managed file navigation is blocked. All three final browser suites observed zero page/console errors and zero external HTTP(S) requests. Total final browser assertions across the three suites: 418; they overlap and are not 418 independent unique requirements. The 63 new assertions include 6 Decimal estimates, 14 C++/JS comparisons, and 10 responsive checks. The 180 design suite includes its existing contrast and layout checks. The screenshot set contains 100 existing-design viewport captures and 13 new intelligence full-page captures. Representative desktop and narrow mobile views were visually inspected. Direct local-file Studio RC3 execution, additional browsers, and native Windows verification are pending.

A preliminary focused browser run failed at cross-engine CLI parsing because new CLI commands printed literal backslash-n sequences. The companion formatting was corrected and strictly rebuilt; the new browser suite and the unchanged Studio suite were rerun with the corrected executable. The original failed run (27/28 checks through the exception) is retained in private engineering evidence. A Python environment spreadsheet warmup warning appeared in browser harness process stderr; browser console/page errors and GCC diagnostics were separately recorded and remained zero in the final runs. No claim of an end-to-end invocation of the updated Studio orchestrator is made: its preserved C++ phase and current Studio C++/browser suites were executed separately. Frozen Visual RC3 interface-specific browser suites are retained but not rerun in this Studio revision.

## Reproduce
Linux: `python tests/verify_studio.py --browser` with Python and Playwright/Chromium installed; native Windows: `py -3 tests/verify_studio.py --windows --browser` when appropriate. Without `--browser`, only C++ verification is requested. The runner includes the historical interface suite on its frozen snapshot, the preserved Studio tests, and new intelligence tests. No student-side execution is required before independent engineering review.

To run only new service checks, compile `tests/test_intelligence.cpp` with `src/appliance.cpp`, `src/appliance_catalog.cpp`, `src/energy_calculator.cpp`, `src/csv_codec.cpp`, `src/tariff.cpp`, `src/consumption_comparison.cpp`, and `src/consumption_estimator.cpp`, with `-Iinclude` and strict flags. To run only new browser checks after compiling the companion, use `python tests/test_studio_intelligence.py EVIDENCE_DIRECTORY ABSOLUTE_STUDIO_TOOL_PATH`. Actual recorded commands are included privately in the engineering evidence.

No deployment, independent acceptance, native Windows certification, or official manufacturer ratings are claimed.
