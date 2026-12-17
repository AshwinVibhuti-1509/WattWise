$ErrorActionPreference = 'Stop'
Push-Location $PSScriptRoot
try {
    New-Item -ItemType Directory -Force build | Out-Null
    $flags = @('-std=c++17','-Wall','-Wextra','-Wpedantic','-Wconversion','-Wshadow','-Werror','-O2')
    $sources = @('appliance','appliance_catalog','energy_calculator','input_reader','tariff','analytics','csv_codec','repositories','history','forecast','forecast_evaluation','presentation','sustainability','scenario','report_writer','main') | ForEach-Object { "src/$_.cpp" }
    & g++ @flags '-Iinclude' @sources '-o' 'build/wattwise.exe'
    if ($LASTEXITCODE -ne 0) { throw "Compiler failed with exit $LASTEXITCODE" }
    Write-Host 'Built build/wattwise.exe. Run .\build\wattwise.exe from the project directory.'
} finally { Pop-Location }
