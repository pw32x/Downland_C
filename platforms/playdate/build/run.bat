@echo off
rem Runs the simulator build in the Playdate Simulator.
pushd "%~dp0..\out"
"%PLAYDATE_SDK_PATH%\bin\PlaydateSimulator.exe" "simulator\Downland.pdx"
popd
