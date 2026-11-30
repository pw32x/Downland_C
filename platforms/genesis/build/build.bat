if not defined GDK_WIN (
    echo GDK_WIN is not set. Set it to your SGDK folder. See readme.MD
    exit /b 1
)
pushd ..
SET "GDK=%GDK_WIN:\=/%"
REM tools\bin\DLExporter.exe
%GDK_WIN%\bin\make -f build/makefile.gen
set "RESULT=%ERRORLEVEL%"
popd
exit /b %RESULT%
