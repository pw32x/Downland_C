@echo off
rem Builds the 8-bit platforms with the SN76489 sound chip, then lists the ones that failed.
rem Platforms with generated assets run build\build_gen.bat, the others build\build.bat.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS_8BIT_SN76489%) do (
    set "SCRIPT=build.bat"
    if exist "%~dp0%%P\build\build_gen.bat" set "SCRIPT=build_gen.bat"
    echo.
    echo ===== Building %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\!SCRIPT!
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Build failed for:!FAILED!
    exit /b 1
)
echo All SN76489 platforms built.
exit /b 0
