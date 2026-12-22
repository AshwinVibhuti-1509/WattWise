# WattWise Studio 2.0.0-rc2

![Conceptual energy calculation and native versus WebAssembly execution paths](docs/editorial/banner.svg)

[Open the configured demo](https://wattwise-studio.netlify.app) · [Quick start](#quick-start) · [Verification](#verification) · [Application screenshots](#screenshots-studio-200-rc2-in-chromium)

*Conceptual illustration using a fictional appliance; not an application capture, bill estimate or benchmark.*

**Understand your home. Explore your energy.** WattWise Studio 2.0 executes its compiled C++17 analytical services directly in the browser via WebAssembly (`em++`), preserving the **Midnight & Coral** design identity, dark and light themes, all 17 visualization categories, and the native C++17 console and CSV companion workflows.

---

## Architecture

```
                C++17 Analytical Core (13 unmodified RC4 modules + tariff_breakdown.cpp)
                     /                                                \
       Native GCC / MinGW-w64                                   Emscripten 7.0.5 (em++)
       wattwise + studio_tool                                   src/wasm_bridge.cpp (ABI v2)
       CSV repositories & reports                               wattwise_wasm.js + .wasm
                     |                                                |
           Local CSV interchange                       dashboard/scripts/wasm-bridge.js
                                                       (FIPS 180-4 SHA-256 + fail-closed)
                                                                      |
                                                       core.js & studio.js (WASM adapters)
                                                                      |
                                                       app.js (Midnight & Coral UI + SVG)
```

- **Zero silent JavaScript calculation fallback:** The sidebar footer displays `C++17 / WebAssembly — Active` only after the `.wasm` binary passes SHA-256 verification, instantiates, and completes the ABI v2 `ping` handshake. On failure, migrated workflows fail closed with `C++17 / WebAssembly — Unavailable`.
- **Engine diagnostics:** Open **Engine diagnostics** in the sidebar footer (or **Advanced Lab → Architecture** / **Settings**) to inspect the live engine version (`2.0.0-rc2`), ABI (`v2`), `sizeof(long double)` (`16 bytes`), verified `.wasm` SHA-256 digest, 21 C++ capabilities, live invocation counter, and active bridge heap allocations (`0` when idle).

---

## Quick Start

### 1. Deploy Static Website (No Emscripten Required)
The [`website/`](website/) directory contains the prebuilt, deployment-ready static runtime assets (`index.html`, `styles/main.css`, `scripts/*.js`, `wasm/wattwise_wasm.js`, `wasm/wattwise_wasm.wasm`, and `THIRD-PARTY-NOTICES.txt`):
- All asset and `.wasm` paths are relative (`wasm/wattwise_wasm.wasm`), supporting both root domains and nested repository URLs (e.g., GitHub Pages `/<repo>/`).
- **GitHub Pages / Static Hosting:** Publish the `website/` directory directly (ensure `.wasm` is served with `application/wasm`).
- **Local static preview:**
  ```sh
  python -m http.server 8080 --directory website
  ```
  Then open `http://127.0.0.1:8080/`.

### 2. Offline Standalone Distribution
Open [`dashboard/index.html`](dashboard/index.html) directly in a modern browser (or run [`WattWise-Studio.cmd`](WattWise-Studio.cmd) on Windows). It embeds the verified `wattwise_wasm.wasm` bytes directly with `connect-src 'none'` and SHA-256 script CSP hashes, requiring no web server.

### 3. Build from C++17 Source (Optional)
- **WebAssembly + Offline + Website bundles** (requires [Emscripten SDK](https://github.com/emscripten-core/emsdk) and Python 3.10+):
  - Windows PowerShell: `powershell -ExecutionPolicy Bypass -File .\build_wasm.ps1`
  - Linux/macOS shell: `sh build_wasm.sh`
- **Native C++17 console (`wattwise`) and companion (`studio_tool`):**
  - Windows: `powershell -ExecutionPolicy Bypass -File .\build.ps1` and `powershell -ExecutionPolicy Bypass -File .\build_studio.ps1`
  - Linux/macOS: `sh build.sh` and `sh build_studio.sh`

---

## Verification

Run the consolidated verifier from the repository root (requires `g++`, Python 3.10+, Node.js for the frozen RC4 JS oracle, and Playwright with Chromium for `--browser`):

- **Windows (native + browser + WASM parity/runtime/regression):**
  ```powershell
  python tests/verify_studio.py --windows --browser
  ```
- **Windows (also recompile WASM from C++ source first, requires Emscripten SDK):**
  ```powershell
  python tests/verify_studio.py --windows --browser --wasm
  ```
- **Linux:**
  ```sh
  python3 tests/verify_studio.py --browser
  ```
  (Add `--wasm` to recompile WASM from C++ source first.)

Documentation:
- [WASM capability matrix](docs/WASM-CAPABILITY-MATRIX.md)
- [WebAssembly architecture](docs/STUDIO-ARCHITECTURE-2.0.md)
- [Native / WASM / Decimal / JS parity results](docs/WASM-PARITY-RESULTS.md)
- [Verification record](docs/STUDIO-VERIFICATION.md)
- [Learning & viva guide](docs/STUDIO-LEARNING-GUIDE.md)
- [Dependency & licensing inventory](docs/DEPENDENCY-LICENSING-INVENTORY.md)

---

## Screenshots (Studio 2.0.0-rc2 in Chromium)

| Overview (Dark) | Diagnostics (Light) |
|---|---|
| ![Overview Dark](docs/screenshots/overview-dark.png) | ![Engine Diagnostics](docs/screenshots/diagnostics-light.png) |

| Savings Studio (Dark) | Mobile 390 px (Dark) |
|---|---|
| ![Savings Studio Dark](docs/screenshots/scenario-dark.png) | ![Mobile Overview Dark](docs/screenshots/mobile-overview.png) |

---

## Project contributions

| Role | Contribution |
|---|---|
| Ashwin Vibhuti | Sole student software developer; project direction, AI-assisted implementation, integration and verification work |
| Academic teammates | Non-software academic submission support, including report printing and logistics |

The maintainer reports teammate consent to portfolio publication. Academic submission attribution is retained; no other student software contribution is claimed. The historical licensing proposal remains a record of its original state. No new reuse license is granted by this editorial update.

## Licensing & Third-Party Notices

- **Original WattWise source code:** No public reuse license has been applied yet; see [proposed license](docs/PROPOSED-LICENSE.md).
- **Redistributed WebAssembly runtime & standard libraries:** See [THIRD-PARTY-NOTICES.txt](THIRD-PARTY-NOTICES.txt) for verbatim Emscripten (MIT / UIUC-NCSA), musl libc (MIT), and LLVM (`libc++`, `libc++abi`, `libunwind`, `compiler-rt`, Apache-2.0 with LLVM Exceptions) notices.
