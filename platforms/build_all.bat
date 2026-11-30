@echo off
rem Builds every platform that has a build\build.bat, then lists the ones that failed.
rem Returns 0 when all of them built, 1 otherwise.
setlocal enabledelayedexpansion

set "FAILED="

for /d %%P in ("%~dp0*") do (
    if exist "%%P\build\build.bat" (
        echo.
        echo ===== Building %%~nxP =====
        pushd "%%P\build"
        rem its own cmd, so variables a platform script sets do not reach the next platform
        cmd /c build.bat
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
