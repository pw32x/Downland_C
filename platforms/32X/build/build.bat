pushd ..
powershell.exe /c C:\Windows\System32\wsl.exe make -f build/Makefile_32X 
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
