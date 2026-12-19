@echo off
setlocal
rem Builds the shared DLExporter and runs it in the current folder (a port's folder), on the
rem downland.rom in the root folder.
rem Arguments go to DLExporter, e.g. -tms9918

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"

"%MSBUILD%" "%~dp0DLExporter.vcxproj" /p:Configuration=Release /p:Platform=x64 /v:minimal /nologo
"%~dp0bin\Release\DLExporter.exe" -rom "%~dp0..\..\downland.rom" %*
