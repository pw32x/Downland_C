# Downland_C: ESP32 Cheap Yellow Display (ESP32-2432S028)

## INTRODUCTION

This is the Cheap Yellow Display port of Downland_C.


## NOTES ABOUT THIS VERSION

This version's performance is not great. This was pretty much an experiment. It's running at about less than half the frame rate because I'm blitting the whole screen to the device. It would need a 32X-style dirty rectangle drawing scheme.

The game sources come from \game, with no copy of them in this folder. The Arduino build
only compiles sources in the sketch folder and at the top level of a library, so \game comes
in as a library, and the room_*.c files pull in the sources under \game\rooms, one stub each.
Nothing is written to \game: the objects and binaries all go to out\.

The sketch itself is esp32_cyd.cpp, not the .ino. The Arduino build rewrites a .ino to add
its generated prototypes, and it puts them inside the sketch's extern "C" block, which gives
setup() and loop() C linkage and fails to compile. A .cpp is compiled as it stands.


## BUILDING THE GAME

You will need:

- This repository
- The Arduino CLI https://arduino.github.io/arduino-cli/latest/installation/
- A Cheap Yellow Display. I've used an ESP32-2432S028. Maybe others will work. Who knows!

One-time setup:

- Unzip the Arduino CLI so that arduino-cli.exe sits in arduino-cli\ inside a folder of your
  choice, then point ESP32_CYD_TOOLS at that folder in platforms\set_environment_variables.bat
  and run it. Open a new command prompt afterwards.
- Install the ESP32 board support and the libraries:

        arduino-cli core update-index --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
        arduino-cli core install esp32:esp32 --additional-urls https://espressif.github.io/arduino-esp32/package_esp32_index.json
        arduino-cli lib install TFT_eSPI
        arduino-cli lib install XPT2046_Touchscreen

- TFT_eSPI needs its User_Setup.h set for this display. Use this one:
  https://github.com/witnessmenow/ESP32-Cheap-Yellow-Display/blob/main/DisplayConfig/User_Setup.h
  It goes in the TFT_eSPI library folder, which `arduino-cli lib list` will point you at.

Building:

- build\build.bat builds it. The output lands in out\build\.
- build\clean.bat rebuilds from scratch.
- build\reset.bat removes out\.

Don't add --output-dir to the compile: the CLI then also exports the binaries to
<sketch>\build\<fqbn>, which here is the folder these scripts live in.

The Arduino IDE still opens this folder as a sketch if you'd rather use it. It shares the
board support and libraries with the CLI, so the one-time setup above covers both.


## RUNNING THE GAME

To run on hardware you'll need:
- A Cheap Yellow Display. I've used an ESP32-2432S028 from AliExpress.
- A copy of the Downland V1.1 rom placed in the base folder of the SD card. (downland.bin, downland.rom, or "Downland V1.1 (1983) (26-3046) (Tandy) [a1].ccc")
- build\run.bat COM5, with the port the display is on. Run it with no port to list the ports.
  It flashes the board, then shows its serial output.

On my board the auto-reset circuit does not pull GPIO0 low, so esptool reports "Wrong boot
mode detected (0x13)" and run.bat can't flash it. Put the board in download mode by hand -
hold BOOT, tap RST, release RST, release BOOT - and then use build\flash.bat COM5, which
flashes without resetting the board first and so leaves that mode alone.

The ports show up as two: the display is the "Serial Port (USB)" one, the CH340 chip on it
(vid 0x1A86, pid 0x7523). The other is the PC's own RS232 port.

## CONTROLS

    The game supports two players. 
    
    The controls are VERY rudimentary.
    
    Title screen:
    - Tap the left edge of the screen for a 1 player game. 
    - Tap the right edge for a 2 player game.
    
    Gameplay:
    - Tap the left edge to jump towards the left
    - Tap the right edge to jump towards the right
    - Touch the top center of the screen to go up
    - Touch the bottom center of the screen to go down
    - Touch from the center to the left edge to go left
    - Touch from the center to the right edge to go right
