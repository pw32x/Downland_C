@echo off
setlocal
rem Removes the build output (Debug\, Release\, x64\ and the win32_new\ intermediate folder)
rem and the generated assets (generated\). Run build_gen.bat to make them again.

pushd "%~dp0.."
for %%F in (Debug Release x64 win32_new generated) do if exist %%F rmdir /s /q %%F
set "RESULT=0"
for %%F in (Debug Release x64 win32_new generated) do if exist %%F set "RESULT=1"
popd
exit /b %RESULT%
