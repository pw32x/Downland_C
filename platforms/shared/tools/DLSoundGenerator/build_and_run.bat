@echo off
setlocal
rem Builds DLSoundGenerator and runs it in the current folder (a port's folder), on the
rem downland.rom in the root folder. The sounds go in generated\ unless -out says otherwise.
rem Arguments go to DLSoundGenerator, e.g. -rate 22050 -bits 16

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"

"%MSBUILD%" "%~dp0DLSoundGenerator.vcxproj" /p:Configuration=Release /p:Platform=x64 /v:minimal /nologo
"%~dp0bin\Release\DLSoundGenerator.exe" -rom "%~dp0..\..\..\..\downland.rom" %*
