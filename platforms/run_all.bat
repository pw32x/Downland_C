@echo off
rem Runs the 8-bit platforms (the ones that use game_8bit) in their emulators, all at once.
setlocal
call "%~dp0platform_list.bat"
for %%P in (%PLATFORMS_8BIT%) do start "" /b cmd /c "%~dp0%%P\build\run.bat"
