@echo off
rem Puts the Visual Studio command line tools (nmake, cmake, MSBuild) on the PATH of the calling script.
rem Called by build_device.bat and build_simulator.bat, which keep the changes local with setlocal.
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo vswhere.exe was not found. Install Visual Studio 2022 with the C++ workload.
    exit /b 1
)

set "VISUAL_STUDIO_PATH="
for /f "usebackq delims=" %%V in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VISUAL_STUDIO_PATH=%%V"
if not defined VISUAL_STUDIO_PATH (
    echo Visual Studio with the C++ workload was not found.
    exit /b 1
)

call "%VISUAL_STUDIO_PATH%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
exit /b %ERRORLEVEL%
