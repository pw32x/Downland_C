@echo off
rem A7800 looks for its bios and settings in the current folder
start "" /D "%ATARI7800_TOOLS%\a7800" "%ATARI7800_TOOLS%\a7800\a7800.exe" a7800 -cart "%~dp0..\out\downland.a78" -skip_gameinfo -window
