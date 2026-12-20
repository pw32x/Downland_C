@echo off
rem Generates the assets and builds the 8-bit platforms (the ones that use game_8bit), then lists
rem the ones that failed. Each platform's build\build_gen.bat runs its generate.bat, then its
rem build.bat.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

call "%~dp0platform_list.bat"
set "FAILED="

for %%P in (%PLATFORMS_8BIT%) do (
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
echo All 8-bit platforms generated and built.
exit /b 0
