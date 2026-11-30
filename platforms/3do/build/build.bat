pushd ..
call build\make.bat
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
