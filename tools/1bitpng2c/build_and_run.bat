@echo off
setlocal
rem Builds the shared 1bitpng2c and runs it in the current folder (a port's folder).
rem Arguments go to 1bitpng2c: the folder with the PNGs, then the folder for the C files

dotnet build "%~dp01bitpng2c.csproj" -c Debug --nologo -v quiet
"%~dp0bin\Debug\net9.0-windows\1bitpng2c.exe" %*
