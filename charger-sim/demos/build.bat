@echo off
setlocal
cd /d "%~dp0"

set "PF86=%ProgramFiles(x86)%"
set "VSWHERE=%PF86%\Microsoft Visual Studio\Installer\vswhere.exe"
set "VSPATH="
for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"

if not defined VSPATH (
    echo [ERROR] Visual Studio with C++ tools not found.
    exit /b 1
)

call "%VSPATH%\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul

echo compiling demos ...
cl /nologo /W3 /utf-8 /Fe:demo0_argv.exe   demo0_argv.c   || goto :fail
cl /nologo /W3 /utf-8 /Fe:demo1_list.exe   demo1_list.c   || goto :fail
cl /nologo /W3 /utf-8 /Fe:demo2_decode.exe demo2_decode.c || goto :fail
cl /nologo /W3 /utf-8 /Fe:demo3_encode.exe demo3_encode.c || goto :fail
cl /nologo /W3 /utf-8 /Fe:demo4_run.exe    demo4_run.c    || goto :fail
cl /nologo /W3 /utf-8 /Fe:demo5_endian.exe demo5_endian.c || goto :fail

del /q *.obj >nul 2>nul
echo.
echo Build OK. 6 exe files created.
echo Double-click "run_all.bat" to run them one by one.
echo.
pause >nul
exit /b 0

:fail
echo.
echo [ERROR] build failed.
pause >nul
exit /b 1
