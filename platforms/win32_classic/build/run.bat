@echo off
rem Runs the Release x64 build. The game loads the rom and the sounds from the folder it starts in.
pushd "%~dp0..\x64\Release"
start "" win32_classic.exe
popd
