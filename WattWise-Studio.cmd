@echo off
setlocal
pushd "%~dp0"
:menu
cls
echo WATTWISE STUDIO 2.0.0-rc2 (C++17 / WebAssembly)
echo 1 Open browser Studio (offline C++17 WebAssembly)
echo 2 Launch C++ console
echo 3 Read Studio README
echo 4 Read Studio companion tool instructions
echo 0 Exit
choice /c 12340 /n /m "Choose: "
if errorlevel 5 goto finish
if errorlevel 4 (start "" "docs\STUDIO-INTERCHANGE.md" & goto menu)
if errorlevel 3 (start "" "README.md" & goto menu)
if errorlevel 2 (
 if exist "build\wattwise.exe" ("build\wattwise.exe") else (echo Build the console with build.ps1 first.)
 pause
 goto menu
)
start "" "dashboard\index.html"
goto menu
:finish
popd
endlocal
