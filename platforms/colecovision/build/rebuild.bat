pushd ..
C:\Windows\System32\wsl.exe make clean -f build/Makefile
C:\Windows\System32\wsl.exe make -f build/Makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
