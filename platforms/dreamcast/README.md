# Downland_C: Sega Dreamcast

## INTRODUCTION

This is the Dreamcast port of Downland_C.

## BUILDING THE GAME

You will need: 
- This repository
- An install of the DreamSDK (https://dreamsdk.org/)
- A copy of the Downland V1.1 rom named downland.rom, placed in the root folder of the repository

Instructions:

- Install the DreamSDK as usual. No extra libraries should be needed.
- set the DREAMCAST_EMULATOR_PATH environment variable to a Dreamcast emulator (I used Redream)
- Run build_gen.bat in the build folder. It makes the sound effects from the rom (generate.bat), then builds.
  After that, build.bat or the provided Visual Studio solution is enough.
- The built downland.cdi image will be found in the out folder.

## RUNNING THE GAME

You will need: 
- a Dreamcast, or
- an emulator like Redream or Flycast
- a copy of the generated downland.cdi

You can use the .cdi on a sdcard if you have a TerraOnion or you can burn it to a CDR with an app like ImgBurn.

Open the downland.cdi in the emulator, or
Insert the burned disk in the Dreamcast, power on and enjoy!

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad or Left Analog Stick for Movement
                A for Jump
                Start to Pause
