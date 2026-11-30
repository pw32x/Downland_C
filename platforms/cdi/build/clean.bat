pushd ..
make clean -f build\makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
