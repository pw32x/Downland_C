@echo off
rem /defprofile:5200 maps the keyboard to the 5200 stick. Without it only fire works.
start "" "%ATARI8BIT_TOOLS%\altirra\Altirra64.exe" /defprofile:5200 /hardware:5200 /ntsc /cart "%~dp0..\out\atari5200\dl_5200.car"
