@echo off
setlocal
cd /d "%~dp0"

where gcc >nul 2>nul
if errorlevel 1 (
    echo [ERROR] gcc not found in PATH.
    echo.
    echo Install a C compiler first:
    echo   1^) winget install BrechtSanders.WinLibs.POSIX.UCRT
    echo   2^) or install MSYS2 from https://www.msys2.org
    echo   3^) or install MinGW-w64 and add its bin folder to PATH
    echo.
    exit /b 1
)

echo [1/2] building charger-sim.exe ...
gcc -std=c99 -Wall -Wextra -O2 -Iinclude -o charger-sim.exe src\main.c src\protocol.c src\codec.c src\simulate.c src\util.c
if errorlevel 1 (
    echo [ERROR] build failed.
    exit /b 1
)

echo [2/2] building test_codec.exe ...
gcc -std=c99 -Wall -Wextra -O2 -Iinclude -o test_codec.exe test\test_codec.c src\protocol.c src\codec.c src\util.c
if errorlevel 1 (
    echo [ERROR] test build failed.
    exit /b 1
)

echo.
echo Build OK.
echo.
echo   charger-sim.exe --run normal
echo   charger-sim.exe --decode BCL A0 0F E2 04 01 05 1E 00
echo   test_codec.exe
echo.
