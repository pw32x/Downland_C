@echo off
rem Generates the graphics into res\ (DLExporter) and the sound effects into generated\sounds (DLSoundGenerator),
rem from the root folder's downland.rom.

pushd "%~dp0.."

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"

"%MSBUILD%" tools\DLExporter\DLExporter.vcxproj /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo
tools\DLExporter\x64\Debug\DLExporter.exe
call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -rate 13300

popd
