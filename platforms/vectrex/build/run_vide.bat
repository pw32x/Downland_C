@echo off
rem Runs Downland in VIDE's Vectrex emulator, which draws the screen more like a real Vectrex.
rem With no argument it builds out\downland.vec first and runs that; an argument is a cartridge
rem file to run instead (without building).
rem VIDE's -binary=<file> option doesn't work (VIDE puts its own folder in front of the file's full
rem path), so the cartridge is added to VIDE's cartridge list as "Downland" (by
rem tools\vide_cartridge.py, which keeps a copy of the list the first time) and started with
rem -gc=Downland. VIDE only knows its options' short names (-gc, not -gameCartridge).
rem The VECTREX_VIDE_FOLDER environment variable is VIDE's folder.
rem VIDE runs on the java on the PATH (Java 8 and Java 21 both work).
setlocal
if "%VECTREX_VIDE_FOLDER%"=="" (
    echo Set the VECTREX_VIDE_FOLDER environment variable to VIDE's folder.
    exit /b 1
)
set CARTRIDGE=%~f1
if "%CARTRIDGE%"=="" (
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
    set CARTRIDGE=%~dp0..\out\downland.vec
)
python "%~dp0..\tools\vide_cartridge.py" "%VECTREX_VIDE_FOLDER%" Downland "%CARTRIDGE%"
if errorlevel 1 exit /b 1
rem VIDE finds its own files from the folder it is started in
pushd "%VECTREX_VIDE_FOLDER%"
start "" java -jar Vide.jar -gc=Downland
popd
