@echo off
setlocal
rem Builds the TI-99/4A cartridge into out\ (out\downland8.bin). Extra arguments go to make,
rem e.g. build.bat clean or build.bat -j4.
rem
rem Environment variable (see readme.MD):
rem   TI99_TOOLS   required   the folder holding tms9900-gcc\ (and classic99\, for run.bat)
rem GNU make, and the shell tools it uses (mkdir, rm), must be on your PATH, and so must Python.
if not defined TI99_TOOLS (
    echo TI99_TOOLS is not set. Set it to the folder holding tms9900-gcc. See readme.MD
    exit /b 1
)
if not exist "%TI99_TOOLS%\tms9900-gcc\bin\tms9900-gcc.exe" (
    echo TI99_TOOLS does not point at the TI-99 tools: "%TI99_TOOLS%\tms9900-gcc\bin\tms9900-gcc.exe" was not found.
    exit /b 1
)

where make >nul 2>&1
if errorlevel 1 (
    echo make was not found on the PATH. Install GNU make with mkdir and rm and put its folder on the PATH. See readme.MD
    exit /b 1
)

rem make wants forward slashes in the tool paths
set "TI99_TOOLS_FOR_MAKE=%TI99_TOOLS:\=/%"

pushd "%~dp0.."
make -f build/Makefile "TI99_TOOLS=%TI99_TOOLS_FOR_MAKE%" %*
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
