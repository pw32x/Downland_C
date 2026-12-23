@echo off
setlocal
rem Removes every build folder (build_arm\, build_vs\, out\) and the generated assets (generated\).
rem Run build_gen.bat to make them again.
call "%~dp0..\delete_all_build_folders.bat" || exit /b 1

pushd "%~dp0.."
if exist generated rmdir /s /q generated
popd
