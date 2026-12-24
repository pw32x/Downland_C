if not defined GDK_WIN (
    echo GDK_WIN is not set. Set it to your SGDK folder. See readme.MD
    exit /b 1
)
pushd "%~dp0.."
SET "GDK=%GDK_WIN:\=/%"
%GDK_WIN%\bin\make clean -f build/makefile.gen
%GDK_WIN%\bin\make -f build/makefile.gen
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
