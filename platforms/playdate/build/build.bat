@echo off
rem Builds the release versions of the game for the Playdate device and the Playdate Simulator,
rem into out\device\Downland.pdx and out\simulator\Downland.pdx.
call "%~dp0build_device.bat" || exit /b 1
call "%~dp0build_simulator.bat"
exit /b %ERRORLEVEL%
