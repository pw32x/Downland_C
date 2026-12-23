@echo off
rem Removes the build output (out\), the assets generated into res\ and the generated sounds (generated\).
rem Run generate.bat and build.bat to make them again.

pushd "%~dp0.."

if exist out rmdir /s /q out
if exist generated rmdir /s /q generated

pushd res
del /q tileMaps.c tileMaps.h tileset.res tileset.h 2>nul
del /q backgroundTileset.png ballTileset.png birdTileset.png characterFontTileset.png 2>nul
del /q cursorTileset.png diamondTileset.png doorTileset.png dropTileset.png 2>nul
del /q keyTileset.png moneyBagTileset.png playerLivesTileset.png playerSplatTileset.png 2>nul
del /q playerTileset.png regenTileset.png transitionTileset.png 2>nul
popd

popd
