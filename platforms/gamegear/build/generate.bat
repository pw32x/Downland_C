@echo off
rem Generates the assets into generated\ from downland.rom (DLExporter)

pushd "%~dp0.."

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"

"%MSBUILD%" tools\DLExporter\DLExporter.vcxproj /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo
tools\DLExporter\x64\Debug\DLExporter.exe

popd
