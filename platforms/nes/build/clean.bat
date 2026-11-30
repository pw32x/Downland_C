pushd ..
make clean -f build/Makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
