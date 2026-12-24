# Downland_C: Genesis third party files

The repository's LICENSE (MIT) covers the Downland_C source only. The files listed
here came from somewhere else and are not covered by it.

## Mega EverDrive USB tool

    build/mega-usb.exe

"Mega EverDrive usb tool v2.0", by Krikzz (krikzz.com), the loader for the Mega
EverDrive flash cart. `build/deploy.bat` calls it to send the built rom to the cart:

    mega-usb.exe "%~dp0..\out\Downland.bin"

No licence ships with the binary and no public redistribution grant has been found.
Krikzz gives it away from krikzz.com with the cart's firmware.

## LodePNG

    tools/DLExporter/lodepng.cpp
    tools/DLExporter/lodepng.h

LodePNG version 20250506, Copyright (c) 2005-2025 Lode Vandevenne, under the zlib
licence. The notice is at the top of both files and has to stay there.

