@echo off
setlocal
rem Builds the MSX rom into out\ (out\Downland_msx.rom). Extra arguments go to make,
rem e.g. build.bat clean or build.bat -j4.
rem
rem Environment variable (see README.md):
rem   MSX_TOOLS   required   the folder holding sdcc\ (and openmsx\, for run.bat)
rem GNU make, and the shell tools it uses (mkdir, cp, rm), must be on your PATH, and so must Python.
if not defined MSX_TOOLS (
    echo MSX_TOOLS is not set. Set it to the folder holding sdcc. See README.md
    exit /b 1
)
if not exist "%MSX_TOOLS%\sdcc\bin\sdcc.exe" (
    echo MSX_TOOLS does not point at the MSX tools: "%MSX_TOOLS%\sdcc\bin\sdcc.exe" was not found.
    exit /b 1
)

where make >nul 2>&1
if errorlevel 1 (
    echo make was not found on the PATH. Install GNU make with mkdir, cp and rm and put its folder on the PATH. See README.md
    exit /b 1
)

set "PATH=%MSX_TOOLS%\sdcc\bin;%PATH%"
set "SDCC_HOME=%MSX_TOOLS%\sdcc"

pushd "%~dp0.."
make -f build/Makefile %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
