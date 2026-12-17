# Studio interchange and companion C++ tool

Studio profiles are session-only. Explicit JSON export preserves appliance fields, optional references/observations, history, tariff, classification and identity; saved scenario cards and undo history are session-only. Profile numbers are decimal strings, not JSON numbers, so negative nonzero underflow can be rejected at the lexical boundary. An empty home has no tariff and no measurements. Imported C++ report collections are read-only and may be copied into a fresh browser-only identity. The original C++ dataset is not writable by the browser. Names are not verified against real meters.

## Transfer to a fresh C++ dataset

1. Use My Appliances or Reports → Export C++ transfer CSV. This machine-interchange file is not a spreadsheet; strings are quoted literally and formula-like strings must not be evaluated by spreadsheet software.
2. Build the companion locally from the extracted project: `powershell -ExecutionPolicy Bypass -File .\build_studio.ps1` (Linux: `sh build_studio.sh`).
3. Use a **new** directory, never the old C++ dataset: `.\build\studio_tool.exe import "C:\path to\wattwise-transfer.csv" "New home" --create-new`.
4. The C++ tool validates the entire CSV, rejects mixed classes and duplicate source IDs, creates a fresh repository identity and issues new durable IDs using the existing repository. Browser IDs are source identifiers, not imported authoritative IDs. It transfers appliance fields only, not room/model, measurements, history or tariff. Configure those separately in the C++ console where applicable. An I/O failure after destination creation can leave a partial new dataset; preserve evidence and inspect it rather than blindly retrying.
5. Open the resulting new dataset using the C++ console. Export C++ analysis reports and explicitly import them in Studio Reports. No automatic synchronization or merging is performed.

`studio_tool compare 36 42` independently computes the arithmetic deviation, here +16.6667%, using illustrative thresholds 10 and 25. This command assumes comparable input already established by the user; the typed C++ service `assess_appliance` additionally validates period, quantity, duration and source. Both reject nonfinite arithmetic. Do not use the output as a fault or electrical safety diagnosis.
