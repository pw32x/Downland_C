@echo off

if not defined SRL_SDK_ROOT (
    echo SRL_SDK_ROOT is not set. Set it to your SaturnRingLib folder, as an msys path. See README.md
    exit /b 1
)
if not defined SRL_SDK_ROOT_WIN32 (
    echo SRL_SDK_ROOT_WIN32 is not set. Set it to your SaturnRingLib folder, as a windows path. See README.md
    exit /b 1
)

pushd "%~dp0.."

@SET COMPILER_DIR=%SRL_SDK_ROOT%/../Compiler
@SET PATH=%COMPILER_DIR%\Other Utilities;%COMPILER_DIR%\msys2\usr\bin;%COMPILER_DIR%\sh2eb-elf\bin;%PATH%

"%SRL_SDK_ROOT_WIN32%\..\Compiler\msys2\usr\bin\make.exe" -f build\makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
