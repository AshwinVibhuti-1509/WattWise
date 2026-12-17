#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")"
mkdir -p build
g++ -std=c++17 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -O2 -Iinclude src/appliance.cpp src/appliance_catalog.cpp src/energy_calculator.cpp src/csv_codec.cpp src/tariff.cpp src/history.cpp src/repositories.cpp src/consumption_comparison.cpp src/consumption_estimator.cpp src/studio_tool.cpp -o build/studio_tool
