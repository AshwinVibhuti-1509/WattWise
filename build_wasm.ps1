param(
    [string]$EmsdkDir = $env:EMSDK
)
$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) {
        if ($EmsdkDir -and (Test-Path (Join-Path $EmsdkDir 'emsdk_env.ps1'))) {
            $env:EMSDK_QUIET = '1'
            & (Join-Path $EmsdkDir 'emsdk_env.ps1')
        }
    }
    if (-not (Get-Command em++ -ErrorAction SilentlyContinue)) {
        throw 'em++ not found. Activate Emscripten SDK (emsdk_env.bat / emsdk_env.ps1) or pass -EmsdkDir.'
    }

    New-Item -ItemType Directory -Force dashboard/wasm | Out-Null
    $flags = @(
        '-std=c++17', '-Wall', '-Wextra', '-Wpedantic', '-Wconversion', '-Wshadow', '-Werror', '-O2',
        '-Iinclude'
    )
    $sources = @(
        'appliance', 'appliance_catalog', 'energy_calculator', 'tariff', 'tariff_breakdown',
        'analytics', 'csv_codec', 'consumption_comparison', 'consumption_estimator',
        'history', 'scenario', 'forecast', 'forecast_evaluation', 'sustainability', 'wasm_bridge'
    ) | ForEach-Object { "src/$_.cpp" }

    $linkFlags = @(
        '--no-entry',
        '-fexceptions',
        '-sDISABLE_EXCEPTION_CATCHING=0',
        '-sMODULARIZE=1',
        '-sEXPORT_NAME=createWattWiseWasm',
        '-sENVIRONMENT=web',
        '-sALLOW_MEMORY_GROWTH=1',
        '-sEXPORTED_FUNCTIONS=_ww_wasm_api_version,_ww_wasm_engine_info,_ww_wasm_alloc,_ww_wasm_free,_ww_wasm_call_count,_ww_wasm_active_allocations,_ww_wasm_invoke',
        '-sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU32,UTF8ToString'
    )

    & em++ @flags @sources @linkFlags '-o' 'dashboard/wasm/wattwise_wasm.js'
    if ($LASTEXITCODE -ne 0) { throw "WebAssembly build failed: $LASTEXITCODE" }

    $py = if (Get-Command python -ErrorAction SilentlyContinue) { 'python' } else { 'py' }
    & $py dashboard/build_offline.py
    if ($LASTEXITCODE -ne 0) { throw "Offline bundle generation failed: $LASTEXITCODE" }
    & $py dashboard/build_website.py
    if ($LASTEXITCODE -ne 0) { throw "Static website build failed: $LASTEXITCODE" }
} finally {
    Pop-Location
}
