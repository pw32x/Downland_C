@echo off
rem Runs Downland in MAME, in a window. With no argument it builds out\downland.vec first and
rem runs that; an argument is a cartridge file to run instead (without building).
rem The MAME_EXE environment variable is MAME's program (0.261 was used for testing).
rem MAME is started in its own folder, so it finds the Vectrex's system ROM, vectrex.zip, in its
rem roms folder. MAME keeps its settings, saved memory and screenshots in build\mame.
rem The beam options are MAME's own defaults, given here because MAME also reads the ini
rem files in its folder: a vector.ini there (MAME comes with one in ini\presets) widens
rem bright lines, which made the objects, drawn slowly at small scales, look thick.
rem The Vectrex settings, build\vectrex.cfg, are copied into build\mame\cfg on every run (MAME
rem rewrites its copy on exit). They hide the crosshair of the light pen MAME's Vectrex has,
rem and make the keys move the analog joystick all the way at once (key delta and center
rem delta 255), like a digital joystick.
setlocal
if "%MAME_EXE%"=="" (
    echo Set the MAME_EXE environment variable to MAME's program, mame.exe.
    exit /b 1
)
for %%f in ("%MAME_EXE%") do set MAME_PROGRAM_FOLDER=%%~dpf
set OUT_FOLDER=%~dp0..\out
set MAME_FOLDER=%~dp0mame
set CARTRIDGE=%~f1
if "%CARTRIDGE%"=="" (
    call "%~dp0build.bat"
    if errorlevel 1 exit /b 1
    set CARTRIDGE=%OUT_FOLDER%\downland.vec
)
if not exist "%MAME_FOLDER%\cfg" mkdir "%MAME_FOLDER%\cfg"
copy /y "%~dp0vectrex.cfg" "%MAME_FOLDER%\cfg\vectrex.cfg" >nul
start "" /D "%MAME_PROGRAM_FOLDER%" "%MAME_EXE%" vectrex -cart "%CARTRIDGE%" -window -skip_gameinfo -beam_width_min 1 -beam_width_max 1 -beam_intensity_weight 0 -homepath "%MAME_FOLDER%" -cfg_directory "%MAME_FOLDER%\cfg" -nvram_directory "%MAME_FOLDER%\nvram" -snapshot_directory "%MAME_FOLDER%\snap" -diff_directory "%MAME_FOLDER%\diff"
