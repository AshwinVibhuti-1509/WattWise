# WattWise Studio 2.0.0-rc2 — Dependency & Licensing Inventory

## 1. Runtime Dependencies (Browser & Native)

| Component | Version / Standard | License / Provenance | Role |
|---|---|---|---|
| WattWise C++17 Analytical Core | C++17 standard library only | Original WattWise project source (no public license applied yet) | Energy, billing, analytics, comparison, estimator, scenario, forecast, evaluation, sustainability |
| WattWise WASM Bridge & Breakdown | C++17 (`wasm_bridge.cpp`, `tariff_breakdown.cpp`) | Original WattWise project source (no public license applied yet) | JSON ABI v2 marshaling, memory ownership, itemized tariff breakdown |
| WattWise Dashboard HTML/CSS/JS | Vanilla HTML5 / CSS3 / ES2022 | Original WattWise project source (no public license applied yet) | Midnight & Coral UI, SVG charts, SHA-256 verification, thin WASM bridge |

**Zero external JavaScript frameworks, zero npm runtime packages, zero CDN assets, and zero third-party C++ libraries** are bundled or fetched at runtime.

## 2. Build & Compiler Toolchain (Development-Time Only)

| Tool | Recorded Version | License | Usage |
|---|---|---|---|
| Emscripten SDK (`emsdk`) | `7.0.5` (`8a4769663e53a3b44b1da03809cb079b45e032a4`) | MIT / NCSA (LLVM) | Compiles C++17 production sources to `wattwise_wasm.wasm` + `wattwise_wasm.js` loader |
| Emscripten C++ runtime / libc++ / musl | Bundled in SDK `7.0.5` | MIT / Apache-2.0 with LLVM Exception / NCSA | Standard C++17 library & exception handling inside `wattwise_wasm.wasm` |
| MinGW-w64 GCC (`g++`) | `16.1.0` (MSYS2 UCRT64, `x86_64-w64-mingw32`) | GPL-3.0 with GCC Runtime Library Exception | Native Windows compilation of console, companion, and C++ unit suites |
| Python | `3.13.17` | PSF License | Build scripts (`build_offline.py`, `build_website.py`) and test runners |

## 3. Verification-Only Dependencies (Not Shipped in Runtime Website)

| Tool | Recorded Version | License | Usage |
|---|---|---|---|
| Playwright (Python) | `1.66.0` | Apache-2.0 | Automated headless browser verification |
| Chrome for Testing / Chromium | `160.0.8195.19` (Playwright v1259) | BSD-3-Clause / Chromium | Browser WASM execution, responsive layout, screenshot capture |
| Node.js | `v24.11.1` | MIT | Frozen RC4 JS reference oracle comparison (`tests/reference/rc4-js/`) |

## 4. Third-Party Redistribution Notices & Repository Licensing Status

Verbatim third-party license texts and copyright notices for the compiled Emscripten runtime (`wattwise_wasm.js`), musl libc (`MIT`), and LLVM `libc++`/`libc++abi`/`libunwind`/`compiler-rt` (`Apache-2.0 WITH LLVM-exception`) embedded in `wattwise_wasm.wasm` are bundled in [`THIRD-PARTY-NOTICES.txt`](../THIRD-PARTY-NOTICES.txt) (shipped in the repository root, `website/`, and offline distributions).

Per `docs/PROPOSED-LICENSE.md`, MIT has been proposed for original WattWise source code, **subject to owner and contributor approval**. No `LICENSE` file has been added to the release candidate or GitHub-ready distribution in this milestone, and no third-party public reuse license is claimed for original WattWise source.
