@echo off
rem Generates the assets and builds every platform, then lists the ones that failed.
rem Each platform's build\build_gen.bat runs its generate.bat, then its build.bat.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS%) do (
    echo.
    echo ===== Generating and building %%P =====
    pushd "%~dp0%%P\build"
    rem its own cmd, so variables a platform script sets do not reach the next platform
    cmd /c .\build_gen.bat
    if errorlevel 1 set "FAILED=!FAILED! %%P"
    popd
)

echo.
if defined FAILED (
    echo Build failed for:!FAILED!
    exit /b 1
)
echo All platforms generated and built.
exit /b 0
