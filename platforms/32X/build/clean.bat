pushd ..
powershell.exe /c C:\Windows\System32\wsl.exe make clean -f build/Makefile_32X
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
