pushd "%~dp0.."
make clean -f build/Makefile
make -f build/Makefile 
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
