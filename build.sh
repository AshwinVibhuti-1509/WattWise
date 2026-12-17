#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2 -Iinclude \
  src/appliance.cpp src/appliance_catalog.cpp src/energy_calculator.cpp src/input_reader.cpp \
  src/tariff.cpp src/analytics.cpp src/csv_codec.cpp src/repositories.cpp src/history.cpp \
  src/forecast.cpp src/forecast_evaluation.cpp src/presentation.cpp src/sustainability.cpp src/scenario.cpp src/report_writer.cpp src/main.cpp -o build/wattwise
printf '%s\n' 'Built build/wattwise; run ./build/wattwise.'
