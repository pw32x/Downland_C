# Downland_C: NES

## INTRODUCTION

This is the NES port of Downland_C.

## BUILDING THE GAME

You will need: 

- This repository
- An install of llvm-mos sdk https://github.com/llvm-mos/llvm-mos-sdk
- MSYS2 (https://www.msys2.org), with make, on the PATH
- Visual Studio 2022
- A copy of the Downland V1.1 rom placed in the Downland_C root folder as downland.rom

Instructions:


Building

- download and install llvm-mos sdk
- set the LLVM_MOS_PATH environment variable to the llvm-mos sdk folder (ie C:\development\nes\llvm-mos-windows\llvm-mos)
- run build\build_gen.bat to generate the assets and build the game
- the Downland.nes file will be in the out folder 
   

## RUNNING THE GAME

Since I have no NES I've only been able to test in emulator. 

Emulator
- an emulator (there are very many. I used Mesen https://www.mesen.ca/)
- the built downland.nes as a file 
- load the rom in the emulator and enjoy
- or set the NES_EMULATOR_PATH environment variable to Mesen.exe and run build\run.bat

## CONTROLS

    The game supports two players. 
    
    Gamepad     Joypad for Movement
                Action buttons for Jump
