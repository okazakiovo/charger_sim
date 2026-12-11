@echo off
cd /d "%~dp0"
chcp 65001 >nul

echo.
echo ============================================================
echo   demo0  --  command line: how argv is split and dispatched
echo ============================================================
echo.
demo0_argv.exe --decode BCL
echo.
pause >nul

echo.
echo ============================================================
echo   demo1  --  command: --list
echo ============================================================
echo.
demo1_list.exe
echo.
pause >nul

echo.
echo ============================================================
echo   demo2  --  command: --decode   (bytes -^> values)
echo ============================================================
echo.
demo2_decode.exe
echo.
pause >nul

echo.
echo ============================================================
echo   demo3  --  command: --encode   (values -^> bytes)
echo ============================================================
echo.
demo3_encode.exe
echo.
pause >nul

echo.
echo ============================================================
echo   demo4  --  command: --run normal
echo ============================================================
echo.
demo4_run.exe
echo.
pause >nul

echo.
echo ============================================================
echo   demo5  --  command: --endian
echo ============================================================
echo.
demo5_endian.exe
echo.
echo All demos finished.
pause >nul
