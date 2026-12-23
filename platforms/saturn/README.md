# Downland_C: Sega Saturn

## INTRODUCTION

This is the Sega Saturn port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the SaturnRingLib (https://github.com/ReyeMe/SaturnRingLib), version 0.9.1
- A copy of the Downland V1.1 rom placed in the root folder as downland.rom

Instructions:

- Set three environment variables

    SRL_SDK_ROOT            the msys compatible path to saturnringlib
    SRL_SDK_ROOT_WIN32      the windows path to saturnringlib
    SATURN_EMULATOR_PATH    the path to the Mednafen emulator executable (used by run.bat)

    examples: 

        SRL_SDK_ROOT = /cygdrive/c/development/SaturnDev/SaturnRingLib/saturnringlib
        SRL_SDK_ROOT_WIN32 = c:\development\SaturnDev\SaturnRingLib\saturnringlib
        SATURN_EMULATOR_PATH = C:\development\SaturnDev\SaturnRingLib\emulators\mednafen\mednafen.exe
    
- Install the SaturnRingLib as usual. No extra libraries should be needed. 
- Also requires modifying srl_sound.hpp to configure the sound channels. 
    see the project for more details
- Run build\build_gen.bat to make the sound effects and build the game (needs Visual Studio 2022,
  for DLSoundGenerator). After that, build.bat in the build folder or the provided Visual Studio
  solution builds the game.
- The built downland.cdi image will be found in the out folder.        

## RUNNING THE GAME

You will need: 
- a Sega Saturn, or
- an emulator like Mednafen
- a copy of the generated downland.bin/cue or downland.iso

You can use the generated files on a sdcard if you have a SD Card-based solution or you can burn it to a CDR with an app like ImgBurn.

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A for Jump
                B for debug movement mode (when enabled)
                Start to Pause
