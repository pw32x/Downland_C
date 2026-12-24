@echo off
setlocal
rem Builds DLExporter and runs it in the current folder (a port's folder), on the
rem downland.rom in the root folder.
rem Arguments go to DLExporter, e.g. -tms9918

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"
if not defined MSBUILD (
    echo MSBuild was not found. Install Visual Studio, which puts vswhere.exe in "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer".
    exit /b 1
)

"%MSBUILD%" "%~dp0DLExporter.vcxproj" /p:Configuration=Release /p:Platform=x64 /v:minimal /nologo
if errorlevel 1 exit /b 1

"%~dp0bin\Release\DLExporter.exe" -rom "%~dp0..\..\..\..\downland.rom" %*
