@echo off
rem Deletes the build output: the out folder, and any out_* folders made with
rem "build.bat out_<name>".
if exist "%~dp0..\out" rmdir /s /q "%~dp0..\out"
for /d %%f in ("%~dp0..\out_*") do rmdir /s /q "%%f"
