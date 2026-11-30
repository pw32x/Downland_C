# Downland_C: Playdate

## INTRODUCTION

This is the Playdate port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of the Playdate SDK (https://play.date/dev/), version 2.7.5
- A copy of the Downland V1.1 rom placed in the Source folder

Instructions:
    
- Install the Playdate SDK. 
- Install the Arm GNU Toolchain (arm-none-eabi), used to build for the Playdate device (https://developer.arm.com/downloads/-/arm-gnu-toolchain-downloads)
- Set two environment variables

    PLAYDATE_SDK_PATH       the path to the Playdate SDK
    PLAYDATE_ARM_GCC_PATH   the path to the Arm GNU Toolchain's bin folder, which holds arm-none-eabi-gcc.exe

    examples:

        PLAYDATE_SDK_PATH = C:\Users\yourname\Documents\PlaydateSDK
        PLAYDATE_ARM_GCC_PATH = C:\Program Files (x86)\Arm GNU Toolchain arm-none-eabi\14.3 rel1\bin

- run build.bat in the build folder to build both device and simulator versions of the game.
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
                
## GAMEPLAY NOTES

- The number of drops in a room is 6 for Chambers 0 to 5 and (Chamber Number + 1) for chambers 6 to 9.
- The maximum number of active drops in a room is 10.
- Drops constantly wiggle for 40 frames.
- Every room has a unique timer. The rooms you're on in will have their timers increase.

Completing the game once will:
- Enable all 10 drops for every room.
- Change the order in which doors are opened by keys.

Completing the game three times will:
- Tweak the drops' horizontal position such that those that fall to the right of the vine will touch the player while climbing.


## SCORING SYSTEM

There are exactly five pick ups per room. 
The first two are keys and the last three are treasures randomly chosen at game start up.

The pickups are:
- Key:        200 points
- Money bag:  300 points
- Diamond:    400 points

The scoring system also has a random-based component. The three treasures are randomly chosen at game . When they're picked up, the player gets the base points, plus the game adds a random amount from 0 to 127. 

## CONTACT

Send questions, comments, & bugs about Downland_C to pw32x at jump@puffweet.com
                