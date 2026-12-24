pushd "%~dp0.."
make -f build/Makefile 
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
