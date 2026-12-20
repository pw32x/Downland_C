@echo off
rem Resets the 8-bit platforms (the ones that use game_8bit), then lists the ones that failed.
rem Each platform's build\reset.bat removes its build output and generated assets.
rem Returns 0 when all of them reset, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS_8BIT%) do (
    echo.
    echo ===== Resetting %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\reset.bat
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Reset failed for:!FAILED!
    exit /b 1
)
echo All 8-bit platforms reset.
exit /b 0
