@echo off
rem Cleans every platform that has a build\clean.bat, then lists the ones that failed.
rem Returns 0 when all of them cleaned, 1 otherwise.
setlocal enabledelayedexpansion

set "FAILED="

for /d %%P in ("%~dp0*") do (
    if exist "%%P\build\clean.bat" (
        echo.
        echo ===== Cleaning %%~nxP =====
        pushd "%%P\build"
        rem its own cmd, so variables a platform script sets do not reach the next platform
        cmd /c clean.bat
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
