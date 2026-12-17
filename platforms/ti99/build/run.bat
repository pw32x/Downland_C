@echo off
rem Classic99 is started in its own folder, so it uses its own settings
start "" /D "%TI99_TOOLS%\classic99" "%TI99_TOOLS%\classic99\classic99.exe" -rom "%~dp0..\out\downland8.bin"
