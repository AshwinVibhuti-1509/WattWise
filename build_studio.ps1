$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
 New-Item -ItemType Directory -Force build | Out-Null
 $flags = @('-std=c++17','-Wall','-Wextra','-Wpedantic','-Wconversion','-Wshadow','-Werror','-O2')
 $sources = @('appliance','appliance_catalog','energy_calculator','csv_codec','tariff','history','repositories','consumption_comparison','consumption_estimator','studio_tool') | ForEach-Object { "src/$_.cpp" }
 & g++ @flags '-Iinclude' @sources '-o' 'build/studio_tool.exe'
 if ($LASTEXITCODE -ne 0) { throw "Studio tool compilation failed: $LASTEXITCODE" }
} finally { Pop-Location }
