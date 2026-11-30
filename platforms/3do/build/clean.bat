pushd ..
call build\make.bat clean
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
