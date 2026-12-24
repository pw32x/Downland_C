@echo off
rem The platforms the "all" .bat files go through. The 8-bit ones are those that use game_8bit, or a copy of it.
set "PLATFORMS_8BIT=atari7800 atari8bit colecovision gamegear mastersystem msx nabu nabu_tcp nes sg1000 sordm5 ti99 vectrex"
set "PLATFORMS_8BIT_SN76489=colecovision gamegear mastersystem sg1000 sordm5 ti99"
set "PLATFORMS=%PLATFORMS_8BIT% 32X 3do cdi dreamcast esp32_cyd gba genesis playdate saturn win32_classic win32_new"
