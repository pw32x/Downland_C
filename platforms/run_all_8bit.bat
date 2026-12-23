@echo off
rem Runs the 8-bit platforms (the ones that use game_8bit) in their emulators, all at once.
setlocal
call "%~dp0platform_list.bat"
rem nabu_tcp has no run.bat: it runs with its server, through its run-marduk scripts
for %%P in (%PLATFORMS_8BIT%) do if exist "%~dp0%%P\build\run.bat" start "" /b cmd /c "%~dp0%%P\build\run.bat"
