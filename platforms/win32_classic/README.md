# Downland_C: Windows (Classic)

## INTRODUCTION

This is a Windows port of Downland_C. It emulates the orignal game's drawing using a framebuffer with CRT artifacting effects.

## BUILDING THE GAME

You will need:
- Visual Studio 2022
- SDL3, with SDL3_PATH set to its folder. See platforms\set_environment_variables.bat

Instructions:
- Place a copy of the Downland V1.1 rom named downland.rom in the root folder of the repository.
- Run build_gen.bat in the build folder. It makes the sound effects from the rom (generate.bat), then builds.
- After that, build.bat or the solution in Visual Studio 2022 is enough.

## RUNNING THE GAME

You will need: 
- A copy of the Downland V1.1 rom.
- Install it in the same folder as the Downland_C exe. The build copies the root folder's downland.rom there, and run.bat in the build folder starts the game.

The project loads resources from the Downland rom. If the rom isn't present the game will not run.

Downland_C supports multiple rom names:
- downland.bin
- downland.rom
- Downland V1.1 (1983) (26-3046) (Tandy) [a1].ccc

## CONTROLING THE GAME

You will need:
- A keyboard
- (optionally) A gamepad. Xbox Series X/S and PS5 gamepads are supported (as they're the ones I have)

Currently only supports one gamepad. For two players you'll have to share!

## CONTROLS
    
    Keyboard    Arrow keys for Movement
                Left Shift/LeftCtrl/Z for jump
    
    Gamepad     Dpad or Left Analog Stick for Movement
                A (Xbox) or X (PS5) for jump
                
    Escape      Pause/Unpause
    Space       Step Pause
    F1          Cycle through video filters (see below)
    Alt+Enter   Toggle Fullscreen
    Alt+F4      Close the application

## VIDEO FILTERS

The game has basic support for different graphics looks. 
The F1 key cycles through:
- A basic blue CRT artifact mode.
- A basic orange CRT artifact mode.
- A raw 1bpp mode.

## DEBUGGING

For alpha testing, Downland_C has extra controls:
    
    Keyboard    Tab to toggle debug movement mode
                Tilde Key to return to the title screen
                1 to 0 keys to jump to a room
    
    Gamepad     B (Xbox) or O (PS5) to toggle debug movement mode
    
Debug movement mode disables collisions with hazards but keeps collisions with pickups.
