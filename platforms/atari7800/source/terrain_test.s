; the terrain test, in assembly because the player does it many times a frame
;
; llvm-mos passes the first byte arguments in A, X, then __rc2, __rc3 and on. A, X, Y and
; __rc2 to __rc19 are free for a function to use.

#define FIRST_MASK              __rc2
#define SECOND_MASK             __rc3
#define COLUMN                  __rc4
#define FIRST_RESULT            __rc5
#define MAP_ROW_LOW             __rc6
#define MAP_ROW_HIGH            __rc7
#define TILE_ROW_LOW            __rc8
#define TILE_ROW_HIGH           __rc9

#define BACKGROUND_HEIGHT       192
; from this x on, the second byte is on the next line
#define LAST_COLUMN_FIRST_X     124
; the part of y that is tile row * 8
#define TILE_ROW_MASK           0xF8
#define LINE_IN_TILE_MASK       7

; dl_u8 cleanBackground_testTerrainAt(dl_u8 x, dl_u8 y, dl_u8 firstMask, dl_u8 secondMask)
;
; x is in A, y in X, firstMask in __rc2, secondMask in __rc3
.section .text.cleanBackground_testTerrainAt,"ax",@progbits
.global cleanBackground_testTerrainAt
cleanBackground_testTerrainAt:
    ; below the screen is empty. The player can fall that far.
    cpx #BACKGROUND_HEIGHT
    bcs .LnothingFound

    cmp #LAST_COLUMN_FIRST_X
    bcc .LsameLine
    jmp testTerrainAcrossLines
.LsameLine:
    ; four pixels a byte
    lsr
    lsr
    sta mos8(COLUMN)

    ; the map's row: collisionTileMap + tile row * 32, which is (y & 0xF8) * 4
    txa
    and #TILE_ROW_MASK
    asl
    sta mos8(MAP_ROW_LOW)
    lda #0
    rol
    asl mos8(MAP_ROW_LOW)
    rol
    sta mos8(MAP_ROW_HIGH)
    lda mos8(MAP_ROW_LOW)
    clc
    adc collisionTileMap
    sta mos8(MAP_ROW_LOW)
    lda mos8(MAP_ROW_HIGH)
    adc collisionTileMap+1
    sta mos8(MAP_ROW_HIGH)

    ; the tiles' row
    txa
    and #LINE_IN_TILE_MASK
    asl
    tax
    lda collisionTileRowStarts,x
    sta mos8(TILE_ROW_LOW)
    lda collisionTileRowStarts+1,x
    sta mos8(TILE_ROW_HIGH)

    ; the first byte
    ldy mos8(COLUMN)
    lda (MAP_ROW_LOW),y
    tay
    lda (TILE_ROW_LOW),y
    and mos8(FIRST_MASK)
    tax
    lda terrainTestResults,x
    sta mos8(FIRST_RESULT)

    ; the second byte
    ldy mos8(COLUMN)
    iny
    lda (MAP_ROW_LOW),y
    tay
    lda (TILE_ROW_LOW),y
    and mos8(SECOND_MASK)
    tax
    lda terrainTestResults,x
    ora mos8(FIRST_RESULT)
    rts

.LnothingFound:
    lda #0
    rts
