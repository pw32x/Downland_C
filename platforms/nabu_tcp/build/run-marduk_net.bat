@echo off
start "NABU Downland Server" py "%~dp0..\server\nabu_mixed_server.py" 127.0.0.1 6666
start "Marduk-Log" cmd /k "%~dp0run-marduk.bat"
start "Marduk-Log" cmd /k "%~dp0run-marduk_port5817.bat"
