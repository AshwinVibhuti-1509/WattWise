# WattWise Visual-1.1.0-rc3 — consolidated native Windows verification

**Status:** development-side Linux verification passed; native Windows/MinGW-w64 verification of this candidate and independent final acceptance remain outstanding. The previous M02-R1 native gate is explicitly deferred into this procedure. No separate M02/M03/M04 native run is required. Keep native evidence private for the independent auditor, not in a public GitHub release.

## 1. Verify the archive and extract
From the directory containing `WattWise-Visual-1.1.0-rc3.zip`, compare the output with the separately supplied archive checksum. The engineering ZIP can also be used, but the clean application ZIP is sufficient for native verification.

```powershell
Get-FileHash -LiteralPath '.\WattWise-Visual-1.1.0-rc3.zip' -Algorithm SHA256
Expand-Archive -LiteralPath '.\WattWise-Visual-1.1.0-rc3.zip' -DestinationPath '.\WattWise Visual RC3' -Force:$false
Set-Location -LiteralPath '.\WattWise Visual RC3'
```

Use a new destination. Do not overwrite a previous project or modify the extracted release source before verification. Paths with spaces are supported. Optionally verify the complete content manifest before building:

```powershell
$bad = @()
Get-Content -LiteralPath '.\MANIFEST.sha256' | ForEach-Object {
    $parts = $_ -split '  ', 2
    $path = $parts[1]
    if (!(Test-Path -LiteralPath $path -PathType Leaf)) { $bad += $path }
    elseif ((Get-FileHash -LiteralPath $path -Algorithm SHA256).Hash.ToLowerInvariant() -ne $parts[0]) { $bad += $path }
}
if ($bad.Count -ne 0) { throw ('Manifest mismatch: ' + ($bad -join ', ')) }
'All manifest entries matched.'
```

**Deferred gate:** execute this procedure only after independent engineering acceptance, as authorized by the project owner. Do not treat Linux results as native Windows certification. All report destinations must be new directories outside datasets (for example, sibling `Forecast demo`); never use a dataset subdirectory or reserved persistence/recovery name.

## 2. Check native tools and run the consolidated verifier
Use native Windows PowerShell (not WSL or cross-compiled binaries). Python 3.10+ is verification tooling only. A working `g++` from MSYS2/MinGW-w64 must be on PATH. The runner checks the target contains `mingw`.

```powershell
g++ --version
g++ -dumpmachine
py -3 --version
New-Item -ItemType Directory -Force 'native-evidence/final' | Out-Null
Get-ComputerInfo | Select-Object WindowsProductName,WindowsVersion,OsBuildNumber,OsArchitecture | Out-File -LiteralPath 'native-evidence/final/environment.txt'
where.exe g++ | Out-File -LiteralPath 'native-evidence/final/compiler-path.txt'
py -3 tests/verify_final.py --windows
$code = $LASTEXITCODE
"Runner exit=$code" | Set-Content -LiteralPath 'native-evidence/final/runner-status.txt'
Get-Content -LiteralPath 'native-evidence/final/summary.json'
if ($code -ne 0) { throw 'Verification failed; retain evidence and send it to the auditor. Do not continue as if passed.' }
```

The verifier compiles strict C++17 (`-Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2`), captures exact arguments, compiler version/target, raw stdout/stderr, exit codes, CSVs and recovery evidence. It reruns the frozen M02-R1 interface (including M00 prototype and M01 suites), then tests the final repository and console. The current Visual Edition binary is placed in `build/wattwise.exe`. The clean package contains only a public-safe historical source/expected-output snapshot, not original private machine transcripts.

### Expected native verification
- 6 historical strict build targets and 6 current link targets (22 current translation units); no compiler diagnostics.
- Historical passed + skipped = 459; no failures. On Windows two real Linux permission cases are skipped; eight symbolic-link cases may skip if unsupported.
- Current passed + skipped = 419; no failures. On Windows four Linux-only actual-permission cases are skipped; eight earlier symlink cases, one history symlink case and two WW-D007 symlink cases may be skipped if unsupported.
- Current counts: 196 M02 units; 13 M02 CLI; 13 M02-R1 CLI including possible skips; 2 M02 Linux real-FS cases skipped; 85 new units; 12 final CLI including possible skip; 2 final Linux real-FS cases skipped; 33 WW-D007 report isolation cases (two may skip if symlinks unavailable). 50 Visual Edition C++ unit checks and 13 Visual Edition CLI cases also run. M03 checkpoint repeat: 73 checks (overlap, not added to final unique count).
- 14 legacy Decimal comparisons plus 467 final Decimal comparisons. Do not count platform skips as passing cases. Do not elevate privileges just to create symlinks or run Linux permission tests. If any required case fails, preserve raw evidence; final acceptance is not obtained.

## 3. Interactive UTF-8 and signed-zero test
The automated redirected UTF-8 round-trip is not a native interactive console certification. Configure the terminal, then launch the generated executable:

```powershell
chcp 65001
[Console]::InputEncoding = [System.Text.UTF8Encoding]::new($false)
[Console]::OutputEncoding = [System.Text.UTF8Encoding]::new($false)
.\build\wattwise.exe
```

In the program, use a new directory name (do not overwrite an existing dataset). Enter each line at the prompt:

```text
1
Native UTF8 test
1
1
Fan, "Hall"
कूलिंग
75
2
-1e-999
-0.0e10
2
5
9
0
```

Expected: negative nonzero underflow rejected, genuine signed zero accepted; Hindi category and quotes rendered correctly; `0 h/day` and `0.000 kWh`, not negative zero. Reopen with `2`, `Native UTF8 test`, then `2`, `5`, `0`. Verify persistence and the same name/category. Record an actual screenshot or copied terminal output and observations in `native-evidence/final/interactive-utf8.txt` (or screenshot file); do not fabricate results. Use a font supporting the script; if display fails, record failure even if redirected test passes.

## 4. Integrated faculty demonstration (synthetic only)
Launch the program and enter these lines. Choose unused names for all paths. It creates a new identity rather than duplicating a mutable dataset directory.

```text
8
Native comprehensive demo
2
2
6
30
8
30
1
10
2
2026-12-11
11
2
1
2026-12-11
3
1
1
Native forecast report
12
30
2
2
6
5
0.5
1
1
Native scenario report
13
1
Native analysis report
30
1
9
0
```

Check the actual output: 142.950 kWh, INR 757.70; history Sep–Nov 120/150/180 kWh; forecast December 2026 = 150 kWh, illustrative forecast bill INR 800.00; revised consumption 99.450 kWh, 43.500 kWh saved, revised INR 497.80, cost saving INR 259.90. The baseline appliances remain unchanged. Reopen startup option 2, same demo directory, list and analyze again. Reports contain dataset identity/class, source, precise data and tariff assumptions. All values are synthetic, not actual meter readings or current BESCOM rates.

Record observations and screenshots/transcript under `native-evidence/final`. Copy only the disposable synthetic report directories into evidence if desired:

```powershell
Copy-Item -LiteralPath 'Native forecast report','Native scenario report','Native analysis report' -Destination 'native-evidence/final' -Recurse
```

## 5. Submit evidence privately
```powershell
Compress-Archive -Path '.\native-evidence\final\*' -DestinationPath '.\WattWise-Visual-1.1.0-rc3-Windows-Evidence.zip' -Force
Get-FileHash -LiteralPath '.\WattWise-Visual-1.1.0-rc3-Windows-Evidence.zip' -Algorithm SHA256
```

Submit the engineering candidate (and its fingerprint) together with this evidence archive and actual interactive observation to the independent auditor. Do not publish the native logs; they may contain local paths. A Linux PASS or a Windows cross-compile is not native certification. Only the independent auditor may authorize final 1.0.0 release after acceptance.

## 6. Visual Edition additions — after independent acceptance only
Run startup option 9 with a new synthetic directory and optional three safe sibling report directories. Run main 14 with monthly source 1, as-of 2026-12-01, window 2: expected actual 180, predicted 135, MAE/RMSE 45 kWh, MAPE 25%; export to a new sibling. Run main 15 on 30-day scenario IDs 2 and 5 with revised hours 6 and 0.5; confirm tariff and representative month, enter an illustrative user factor 0.5 kg CO2e/kWh: energy 522 kWh/year, INR 3,118.80/year, 21.75 kg CO2e period savings. These are synthetic estimates, not official tariff/factor. Main 16 shows ASCII bars. Open `dashboard/index.html` by double-clicking the local file in a normal browser (do not alter managed security policies). Verify overview, tariff, forecast, scenarios, theme, responsive navigation, local CSV import, reset and download. Optional developer browser procedures are in BROWSER-VERIFICATION.md. Record actual direct-file behavior and browser version. No intermediate student verification is required.

### Visual RC2 browser correction checks (after independent acceptance)
The consolidated native runner additionally builds the separate D009 C++ reference harness (two checks; reported separately from the existing 419). The current strict build totals are 22 translation units and six links. The old C++ checks and native gates remain unchanged. With optional Playwright and a local Chromium installation, run `py -3 tests/test_browser_corrections.py`, then `py -3 tests/test_dashboard.py` and `py -3 tools/verify_browser_visual.py --interactions`. Run the all-view capture runner `py -3 tools/verify_browser_layout_rc2.py --screenshots 320 390 768 1024 1440` if needed. Browser tooling is optional, and direct local-file launch must be manually verified in a normal browser. Do not alter managed security policy. RC2 Linux/browser counts are not native Windows results.

### Visual RC3 boundary regression (after independent acceptance)
Optionally run `py -3 tests/test_tariff_boundaries.py` with Chromium and Playwright: expect 27/27 checks; the prior three suites retain 139 checks. At 64 slabs the Add finite slab control disables with visible capacity feedback; remove one to re-enable. A 1e308 threshold is valid but its default +100 increment is rejected. Expand Advanced projection assumptions explicitly. RC3 Linux counts are not native certification. No immediate student-side testing is required.
