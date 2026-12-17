; 24 blank lines, then 192 lines of mode E, then jump back and wait for the blank
;
; mode E with a narrow playfield is the coco's pmode 4 screen byte for byte:
; 32 bytes a line, 2 bits a pixel. the artifact colours become playfield colours 0-2
;
; a display list can't cross a 1 KB boundary, so the linker scripts put it at
; the start of the cartridge or the common block

#include "atari_hardware.h"
#include "memory_map.h"

.global screenMemory
screenMemory = SCREEN_MEMORY_ADDRESS

.section .display_list,"a",@progbits
.global displayList
displayList:
    .byte DISPLAY_LIST_BLANK_8_LINES
    .byte DISPLAY_LIST_BLANK_8_LINES
    .byte DISPLAY_LIST_BLANK_8_LINES

    ; up to the 4 KB boundary
    .byte DISPLAY_LIST_MODE_E | DISPLAY_LIST_LOAD_MEMORY_SCAN
    .short SCREEN_MEMORY_ADDRESS
    .rept SCREEN_LINES_BEFORE_4K_BOUNDARY - 1
    .byte DISPLAY_LIST_MODE_E
    .endr

    ; the rest
    .byte DISPLAY_LIST_MODE_E | DISPLAY_LIST_LOAD_MEMORY_SCAN
    .short SCREEN_4K_BOUNDARY_ADDRESS
    .rept SCREEN_HEIGHT - SCREEN_LINES_BEFORE_4K_BOUNDARY - 1
    .byte DISPLAY_LIST_MODE_E
    .endr

    .byte DISPLAY_LIST_JUMP_AND_WAIT
    .short displayList
