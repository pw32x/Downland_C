@echo off
rem Builds every platform, then lists the ones that failed.
rem Platforms with generated assets run build\build_gen.bat, the others build\build.bat.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

set "FAILED="

for /d %%P in ("%~dp0*") do (
    set "SCRIPT="
    if exist "%%P\build\build.bat" set "SCRIPT=build.bat"
    if exist "%%P\build\build_gen.bat" set "SCRIPT=build_gen.bat"
    if defined SCRIPT (
        echo.
        echo ===== Building %%~nxP =====
        pushd "%%P\build"
        rem its own cmd, so variables a platform script sets do not reach the next platform
        cmd /c .\!SCRIPT!
        if errorlevel 1 set "FAILED=!FAILED! %%~nxP"
        popd
    )
)

echo.
if defined FAILED (
    echo Build failed for:!FAILED!
    exit /b 1
)
echo All platforms built.
exit /b 0
