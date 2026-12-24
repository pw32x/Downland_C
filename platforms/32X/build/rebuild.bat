pushd "%~dp0.."
C:\Windows\System32\wsl.exe make clean -f build/Makefile_32X
C:\Windows\System32\wsl.exe make -f build/Makefile_32X
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
