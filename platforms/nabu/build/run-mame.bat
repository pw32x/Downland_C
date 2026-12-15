@echo off
cd /d "%NABU_EMULATORS%\nabu-mame"
mame.exe nabupc -window -hcca hcca_local -npz "%~dp0..\out\Downland.nabu" -ctrlrpath "%~dp0." -ctrlr nabu_joystick -ui_active -uimodekey ScrollLock -skip_gameinfo
