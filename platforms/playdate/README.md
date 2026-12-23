# Downland_C: Playdate

## INTRODUCTION

This is the Playdate port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the Playdate SDK (https://play.date/dev/), version 2.7.5
- A copy of the Downland V1.1 rom named downland.rom, placed in the root folder of the repository

Instructions:
    
- Install the Playdate SDK. 
- Install the Arm GNU Toolchain (arm-none-eabi), used to build for the Playdate device (https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
- Set two environment variables

    PLAYDATE_SDK_PATH       the path to the Playdate SDK
    PLAYDATE_ARM_GCC_PATH   the path to the Arm GNU Toolchain's bin folder, which holds arm-none-eabi-gcc.exe

    examples:

        PLAYDATE_SDK_PATH = C:\Users\yourname\Documents\PlaydateSDK
        PLAYDATE_ARM_GCC_PATH = C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.3 rel1\bin

- run build_gen.bat in the build folder the first time. It makes the sound effects from the rom (generate.bat), then builds.
- after that, run build.bat in the build folder to build both device and simulator versions of the game.
- or build_device.bat or build_simulator.bat to build only one or the other.
- the build .bat files also create the projects if they don't exist
- run "build_device.bat debug" for the debug build

## RUNNING THE GAME

You will need: 
- a Playdate console
- the Playdate SDK to run in simulator
- the build Downland.pdx folder

## CONTROLS

    The game supports two players. 
    
    Gamepad     Dpad for Movement
                A for Jump
                B for debug movement mode (when enabled)
                Start to Pause
