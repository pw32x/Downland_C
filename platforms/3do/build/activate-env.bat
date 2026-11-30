@echo off

if not defined TDO_DEVKIT_PATH (
    echo TDO_DEVKIT_PATH is not set. Set it to your 3DO devkit folder. See README.md
    exit /b 1
)

set "PATH=%PATH%;%TDO_DEVKIT_PATH%\bin\compiler\win"
set "PATH=%PATH%;%TDO_DEVKIT_PATH%\bin\tools\win"
set "PATH=%PATH%;%TDO_DEVKIT_PATH%\bin\buildtools\win"
