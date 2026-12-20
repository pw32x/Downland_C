@echo off
rem Builds Downland for the Vectrex: out\downland.vec, a 32KB cartridge.
rem Run generate.bat once first.
rem Needs Python and VIDE for its gcc6809 setup (the VECTREX_VIDE_FOLDER environment variable).
rem See tools\build.py.
rem An argument is the output folder (by default out).
python "%~dp0..\tools\build.py" %*
