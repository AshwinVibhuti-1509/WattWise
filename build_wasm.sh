#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
if ! command -v em++ >/dev/null 2>&1; then
  if [ -n "${EMSDK:-}" ] && [ -f "$EMSDK/emsdk_env.sh" ]; then
    # shellcheck disable=SC1091
    . "$EMSDK/emsdk_env.sh" >/dev/null
  fi
fi
command -v em++ >/dev/null 2>&1 || { echo "em++ not found. Activate Emscripten SDK first." >&2; exit 1; }

mkdir -p dashboard/wasm
em++ -std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2 -Iinclude \
  src/appliance.cpp src/appliance_catalog.cpp src/energy_calculator.cpp src/tariff.cpp src/tariff_breakdown.cpp \
  src/analytics.cpp src/csv_codec.cpp src/consumption_comparison.cpp src/consumption_estimator.cpp \
  src/history.cpp src/scenario.cpp src/forecast.cpp src/forecast_evaluation.cpp src/sustainability.cpp \
  src/wasm_bridge.cpp \
  --no-entry -fexceptions -sDISABLE_EXCEPTION_CATCHING=0 -sMODULARIZE=1 -sEXPORT_NAME=createWattWiseWasm \
  -sENVIRONMENT=web -sALLOW_MEMORY_GROWTH=1 \
  -sEXPORTED_FUNCTIONS=_ww_wasm_api_version,_ww_wasm_engine_info,_ww_wasm_alloc,_ww_wasm_free,_ww_wasm_call_count,_ww_wasm_active_allocations,_ww_wasm_invoke \
  -sEXPORTED_RUNTIME_METHODS=HEAPU8,HEAPU32,UTF8ToString \
  -o dashboard/wasm/wattwise_wasm.js

python3 dashboard/build_offline.py
python3 dashboard/build_website.py
