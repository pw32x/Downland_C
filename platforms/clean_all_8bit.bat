@echo off
rem Cleans the 8-bit platforms (the ones that use game_8bit), then lists the ones that failed.
rem Each platform's build\clean.bat removes its build output and keeps its generated assets.
rem reset_all_8bit.bat removes both.
rem Returns 0 when all of them cleaned, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS_8BIT%) do (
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
echo All 8-bit platforms cleaned.
exit /b 0
