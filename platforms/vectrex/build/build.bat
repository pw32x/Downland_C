@echo off
rem Builds Downland for the Vectrex: out\downland.vec, a 32KB cartridge.
rem Needs Python, WSL with gcc (for the data exporter), and VIDE for its gcc6809 setup
rem (the VECTREX_VIDE_FOLDER environment variable). See tools\build.py.
rem An argument is the output folder (by default out).
python "%~dp0..\tools\build.py" %*
