@echo off
rem Creates, or refreshes, the Visual Studio solution for the Playdate Simulator in build_vs.
rem Open build_vs\Downland.sln to build and run the game in the Simulator, or compile it with build\build_simulator.bat.
call "%~dp0build\create_simulator_project.bat"
exit /b %ERRORLEVEL%
