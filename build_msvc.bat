@echo off
setlocal
cd /d "%~dp0"

rem ============================================================
rem  Build with Microsoft Visual C++ (MSVC) - no MinGW needed.
rem  Usage: double-click this file, or run "build_msvc.bat" in cmd.
rem ============================================================

set "PF86=%ProgramFiles(x86)%"
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"

if not exist "%VSWHERE%" (
    echo [ERROR] vswhere.exe not found. Visual Studio is not installed.
    exit /b 1
)

set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"

if not defined VSPATH (
    echo [ERROR] Visual Studio with C++ tools not found.
    echo         Open "Visual Studio Installer" and add the workload:
    echo         "Desktop development with C++"
    exit /b 1
)

echo [1/3] setting up MSVC environment ...
call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul
if errorlevel 1 (
    echo [ERROR] vcvarsall.bat failed.
    exit /b 1
)

echo [2/3] building charger-sim.exe ...
cl /nologo /W3 /O2 /utf-8 /Iinclude /Fe:charger-sim.exe src\main.c src\protocol.c src\codec.c src\simulate.c src\util.c
if errorlevel 1 (
    echo [ERROR] build failed.
    exit /b 1
)

echo [3/3] building test_codec.exe ...
cl /nologo /W3 /O2 /utf-8 /Iinclude /Fe:test_codec.exe test\test_codec.c src\protocol.c src\codec.c src\util.c
if errorlevel 1 (
    echo [ERROR] test build failed.
    exit /b 1
)

del /q *.obj >nul 2>nul

echo.
echo Build OK. Try:
echo   charger-sim.exe --run normal
echo   charger-sim.exe --decode BCL A0 0F E2 04 01 05 1E 00
echo   test_codec.exe
echo.
