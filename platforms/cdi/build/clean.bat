pushd "%~dp0.."
make clean -f build\makefile
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
