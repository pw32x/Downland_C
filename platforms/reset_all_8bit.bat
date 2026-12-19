@echo off
rem Resets the 8-bit platforms (the ones that use game_8bit), then lists the ones that failed.
rem Each platform's build\reset.bat removes its build output and generated assets. Platforms
rem without one (the Vectrex, which keeps everything in out\) run build\clean.bat.
rem Returns 0 when all of them reset, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS_8BIT%) do (
    set "SCRIPT=clean.bat"
    if exist "%~dp0%%P\build\reset.bat" set "SCRIPT=reset.bat"
    echo.
    echo ===== Resetting %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\!SCRIPT!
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
