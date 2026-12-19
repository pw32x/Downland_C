@echo off
rem Cleans every platform, then lists the ones that failed.
rem Each platform's build\clean.bat removes its build output and keeps its generated assets.
rem Returns 0 when all of them cleaned, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS%) do (
    echo.
    echo ===== Cleaning %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\clean.bat
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Clean failed for:!FAILED!
    exit /b 1
)
echo All platforms cleaned.
exit /b 0
