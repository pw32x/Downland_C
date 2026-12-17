@echo off
start "" "%MSX_TOOLS%\openmsx\openmsx.exe" -machine C-BIOS_MSX1 -cart "%~dp0..\out\Downland_msx.rom"
