@echo off
setlocal
rem Generates the graphics into res\ (DLExporter) and the sound effects into generated\sounds (DLSoundGenerator),
rem from the root folder's downland.rom.

pushd "%~dp0.."

for /f "usebackq delims=" %%i in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -find MSBuild\**\Bin\MSBuild.exe`) do set "MSBUILD=%%i"
if not defined MSBUILD (
    echo MSBuild was not found. Install Visual Studio, which puts vswhere.exe in "%ProgramFiles(x86)%\Microsoft Visual Studio\Installer".
    popd
    exit /b 1
)

"%MSBUILD%" tools\DLExporter\DLExporter.vcxproj /p:Configuration=Debug /p:Platform=x64 /v:minimal /nologo
if errorlevel 1 goto done

tools\DLExporter\x64\Debug\DLExporter.exe
if errorlevel 1 goto done

call ..\shared\tools\DLSoundGenerator\build_and_run.bat -out generated\sounds -rate 13300

:done
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
