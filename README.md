# Downland_C: Version Alpha

## INTRODUCTION

**Downland** is a game for the Tandy Color Computer written by **Michael Aichlmayr**. It was released in 1983 by Spectral Associates.

Information about Downland can be found here: https://www.cocopedia.com/wiki/index.php/Downland

This project, **Downland_C**, is a port of the original game to the C programming language. The basis of this port is from the **Downland_RE** project, found here: https://github.com/pw32x/Downland_RE.

Downland_C is intended to be a faithful reproduction of the game's graphics, physics, and gameplay that can best fit on the target platform. While it is not 100% accurate, it should be very close or as close as possible. 

The project is based on the original Downland, version 1.1. This version was a later release to support the Tandy Color Computer 3.

## Articles About Downland_C

Articles about my findings of the original Downland code and the ports to the different platforms can be found here: https://puffweet.com/downland-unearthed/

## SUPPORTED PLATFORMS

- Windows ("classic" and "new")
- Sega Dreamcast
- Sega Saturn
- Sega 32X
- Sega Genesis
- Sega Master System
- Sega Game Gear
- Sega SG-1000
- ColecoVision
- Nintendo Entertainment System
- GameBoy Advance
- Playdate
- 3DO
- ESP32 Cheap Yellow Display (Experimental and slooooow)
- CD-i
- NABU Network computer (and TCP network prototype)
- Vectrex
- TI-99/4A
- MSX
- Atari 5200
- Atari 400/800/XL/XE
- Atari 7800
- Sord M5
  

## GAMEPLAY NOTES

- The number of drops in a room is 6 for Chambers 0 to 5 and (Chamber Number + 1) for chambers 6 to 9.
- The maximum number of active drops in a room is 10.
- Drops constantly wiggle for 40 frames.
- Every room has a unique timer. The rooms you're on in will have their timers increase.

Completing the game once will:
- Enable all 10 drops for every room.
- Change the order in which doors are opened by keys.

Completing the game three times will:
- Give you 10,000 points! (omg!)
- Tweak the drops' horizontal position such that those that fall to the right of the vine will touch the player while climbing.


## SCORING SYSTEM

There are exactly five pick ups per room. 
The first two are keys and the last three are treasures randomly chosen at game start up.

The pickups are:
- Key:        200 points
- Money bag:  300 points
- Diamond:    400 points

The scoring system also has a random-based component.  The three treasures are randomly chosen at game start. When a pickup is collected, the player gets the base points, plus the game adds a random amount from 0 to 127. 

## CONTACT

Send questions, comments, & bugs about Downland_C to pw32x at jump@puffweet.com




