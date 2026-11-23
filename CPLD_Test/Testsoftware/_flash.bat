@echo off
setlocal
cd /d "%~dp0"

set "PROJECT=LED_Test"
set "OUT_DIR=Output"

if not exist "%OUT_DIR%" mkdir "%OUT_DIR%"

for %%e in (abs doc fit io jed lst pin pla sim tt2 tt3 log) do (
    if exist "*.%%e" move /y "*.%%e" "%OUT_DIR%\" >nul
)

if not exist "%OUT_DIR%\%PROJECT%.jed" (
    echo [FEHLER] %OUT_DIR%\%PROJECT%.jed nicht gefunden! Bitte zuerst in WinCUPL kompilieren.
    pause
    exit /b 1
)

echo ========================================================
echo  1. Wandle %PROJECT%.jed in %PROJECT%.svf um...
echo ========================================================
python -m util.fuseconv -d ATF1504AS "%OUT_DIR%\%PROJECT%.jed" "%OUT_DIR%\%PROJECT%.svf"

if not exist "%OUT_DIR%\%PROJECT%.svf" (
    echo [FEHLER] Konvertierung zu SVF fehlgeschlagen!
    pause
    exit /b 1
)

echo ========================================================
echo  2. Flashe %PROJECT%.svf auf ATF1504AS...
echo ========================================================
util\openocd.exe -c "adapter driver usb_blaster; transport select jtag; jtag newtap atf1504 tap -irlen 3 -expected-id 0x0150403f; init; svf -progress \"%OUT_DIR%/%PROJECT%.svf\"; shutdown" || rem

