@echo off
rem Cleans every platform, then lists the ones that failed.
rem Platforms with generated assets run build\reset.bat, the others build\clean.bat.
rem Returns 0 when all of them cleaned, 1 otherwise.
setlocal enabledelayedexpansion

set "FAILED="

for /d %%P in ("%~dp0*") do (
    set "SCRIPT="
    if exist "%%P\build\clean.bat" set "SCRIPT=clean.bat"
    if exist "%%P\build\reset.bat" set "SCRIPT=reset.bat"
    if defined SCRIPT (
        echo.
        echo ===== Cleaning %%~nxP =====
        pushd "%%P\build"
        rem its own cmd, so variables a platform script sets do not reach the next platform
        cmd /c .\!SCRIPT!
        if errorlevel 1 set "FAILED=!FAILED! %%~nxP"
        popd
    )
)

echo.
if defined FAILED (
    echo Clean failed for:!FAILED!
    exit /b 1
)
echo All platforms cleaned.
exit /b 0
