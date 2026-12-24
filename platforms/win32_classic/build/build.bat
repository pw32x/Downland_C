@echo off
setlocal
rem Builds the Release x64 configuration of Downland_C.sln with the MSBuild of the newest Visual Studio install.

if not defined SDL3_PATH (
    echo SDL3_PATH is not set. Set it to your SDL3 folder. See README.md
    exit /b 1
)

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo vswhere.exe was not found. Install Visual Studio 2022 with the C++ workload.
    exit /b 1
)

set "MSBUILD="
for /f "usebackq delims=" %%M in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%M"
if not defined MSBUILD (
    echo MSBuild was not found. Install Visual Studio 2022 with the C++ workload.
    exit /b 1
)

"%MSBUILD%" "%~dp0..\Downland_C.sln" -t:Build -p:Configuration=Release -p:Platform=x64 -m -nologo -verbosity:minimal
exit /b %ERRORLEVEL%
