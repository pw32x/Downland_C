#ifndef MEMORY_MAP_INCLUDE_H
#define MEMORY_MAP_INCLUDE_H

// must match the linker scripts (build/*.ld)

// the top 6 KB of the 16 KB both machines have
#define SCREEN_MEMORY_ADDRESS           0x2800
#define SCREEN_PITCH                    32
#define SCREEN_HEIGHT                   192
#define SCREEN_SIZE                     (SCREEN_PITCH * SCREEN_HEIGHT)

// ANTIC can't read across a 4 KB boundary, so the display list reloads its address here
#define SCREEN_4K_BOUNDARY_ADDRESS      0x3000
#define SCREEN_LINES_BEFORE_4K_BOUNDARY ((SCREEN_4K_BOUNDARY_ADDRESS - SCREEN_MEMORY_ADDRESS) / SCREEN_PITCH)

// whole pages below the screen, so sprites.s can step through both with one low byte
#define CLEAN_BACKGROUND_ADDRESS        0x1000

#endif
