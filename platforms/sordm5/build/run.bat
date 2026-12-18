@echo off
rem MAME is started in its own folder, so it finds the M5's ROMs in its roms folder
for %%f in ("%MAME_EXE%") do start "" /D "%%~dpf" "%MAME_EXE%" m5p -cart1 "%~dp0..\out\downland_m5.rom" -window -skip_gameinfo
