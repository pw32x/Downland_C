@echo off
setlocal
rem Makes ..\sounds.c and ..\sounds.h from the .vgm files here, with PSGTool (needs Java) and
rem devkitSMS's assets2banks (DEVKITSMS_PATH).

if "%DEVKITSMS_PATH%"=="" (
    echo DEVKITSMS_PATH is not set
    exit /b 1
)

pushd "%~dp0"

if not exist psg mkdir psg
java -jar PSGTool\PSGTool.jar run.vgm psg\run.psg 23
java -jar PSGTool\PSGTool.jar land.vgm psg\land.psg 23
java -jar PSGTool\PSGTool.jar splat.vgm psg\splat.psg 23
java -jar PSGTool\PSGTool.jar climb_up.vgm psg\climb_up.psg 23
java -jar PSGTool\PSGTool.jar climb_down.vgm psg\climb_down.psg 23
java -jar PSGTool\PSGTool.jar pickup.vgm psg\pickup.psg 2
java -jar PSGTool\PSGTool.jar jump.vgm psg\jump.psg 2
java -jar PSGTool\PSGTool.jar transition.vgm psg\transition.psg 2

rem assets2banks writes bank2.c and bank2.h into the current folder
pushd ..
del /q sounds.c sounds.h 2>nul
"%DEVKITSMS_PATH%\assets2banks\Windows\assets2banks.exe" effects\psg
rename bank2.h sounds.h
rename bank2.c sounds.c
popd

popd
