; sprite drawing and erasing (see sprites.h)
;
; the sprite sheet is 32 bytes a row like the screen, so one Y value indexes both.
; 8 rows fit in Y's 256 bytes, so a sprite is drawn in halves of up to 8 rows, a page apart.
; each half is unrolled per width, rows 8 down to 1, and we jump in at the row we need
;
; the save buffer is indexed by X
;
; llvm-mos: pointers in __rc2 on, the first two bytes in A and X, the rest after the pointers.
; A, X, Y and __rc2-__rc19 are free to use

#include "memory_map.h"
#include "sprites.h"
#include "sprite_graphics.h"

#if SCREEN_PITCH != 32
#error "The sprite code works out a line's address as y * 32, and draws 8 rows to a page"
#endif

#if (CLEAN_BACKGROUND_ADDRESS - SCREEN_MEMORY_ADDRESS) % 256 != 0
#error "The clean background has to be a whole number of pages from the screen"
#endif

#define CLEAN_BACKGROUND_PAGE_OFFSET    (((CLEAN_BACKGROUND_ADDRESS - SCREEN_MEMORY_ADDRESS) / 256) & 0xff)

; rows in a page
#define HALF_ROWS               8
#define HALF_ROWS_SHIFT         3

; 4 pixels a byte
#define PIXELS_PER_BYTE_SHIFT   2

; as many as X can count
#define SAVE_BUFFER_SIZE        256

#if SCREEN_MEMORY_ADDRESS % SCREEN_PITCH != 0
#error "Sprites_Draw ORs a byte's column into its line's address"
#endif

#define LIST_LOW                __rc2
#define LIST_HIGH               __rc3
#define GRAPHICS_LOW            __rc4
#define GRAPHICS_HIGH           __rc5
#define WIDTH                   __rc6
#define ROWS                    __rc7
#define SCREEN_LOW              __rc8
#define SCREEN_HIGH             __rc9
#define SOURCE_LOW              __rc10
#define SOURCE_HIGH             __rc11
#define X_POSITION              __rc12
#define Y_POSITION              __rc13
#define ENTRY                   __rc14
#define FIRST_ENTRY             __rc15
#define JUMP_LOW                __rc16
#define JUMP_HIGH               __rc17
#define WIDTH_INDEX             __rc18
#define SAVE_INDEX              __rc19

; Sprites_Erase
#define LIST_SAVES              __rc12

; Sprites_Copy and Sprites_Restore
#define COPY_WIDTH              __rc4
#define COPY_ROWS               __rc5

; save the screen byte, then OR the sprite in
.macro DRAW_ROW width, row
.LdrawWidth\width\()Row\row:
    .set column, 0
    .rept \width
    ldy #(\row * SCREEN_PITCH + column)
    lda (SCREEN_LOW),y
    sta spriteSaveBuffer,x
    ora (GRAPHICS_LOW),y
    sta (SCREEN_LOW),y
    inx
    .set column, column + 1
    .endr
.endm

; put the saved byte back
.macro RESTORE_ROW width, row
.LrestoreWidth\width\()Row\row:
    .set column, 0
    .rept \width
    ldy #(\row * SCREEN_PITCH + column)
    lda spriteSaveBuffer,x
    sta (SCREEN_LOW),y
    inx
    .set column, column + 1
    .endr
.endm

.macro COPY_ROW width, row
.LcopyWidth\width\()Row\row:
    .set column, 0
    .rept \width
    ldy #(\row * SCREEN_PITCH + column)
    lda (SOURCE_LOW),y
    sta (SCREEN_LOW),y
    .set column, column + 1
    .endr
.endm

.macro DRAW_HALF width
    DRAW_ROW \width, 7
    DRAW_ROW \width, 6
    DRAW_ROW \width, 5
    DRAW_ROW \width, 4
    DRAW_ROW \width, 3
    DRAW_ROW \width, 2
    DRAW_ROW \width, 1
    DRAW_ROW \width, 0
    rts
.endm

.macro RESTORE_HALF width
    RESTORE_ROW \width, 7
    RESTORE_ROW \width, 6
    RESTORE_ROW \width, 5
    RESTORE_ROW \width, 4
    RESTORE_ROW \width, 3
    RESTORE_ROW \width, 2
    RESTORE_ROW \width, 1
    RESTORE_ROW \width, 0
    rts
.endm

.macro COPY_HALF width
    COPY_ROW \width, 7
    COPY_ROW \width, 6
    COPY_ROW \width, 5
    COPY_ROW \width, 4
    COPY_ROW \width, 3
    COPY_ROW \width, 2
    COPY_ROW \width, 1
    COPY_ROW \width, 0
    rts
.endm

; jump-in points for 1 to 8 rows
.macro HALF_ENTRIES kind, width
    .short .L\kind\()Width\width\()Row0
    .short .L\kind\()Width\width\()Row1
    .short .L\kind\()Width\width\()Row2
    .short .L\kind\()Width\width\()Row3
    .short .L\kind\()Width\width\()Row4
    .short .L\kind\()Width\width\()Row5
    .short .L\kind\()Width\width\()Row6
    .short .L\kind\()Width\width\()Row7
.endm

; void Sprites_Draw(SpriteList* list, dl_u8 x, dl_u8 y, const dl_u8* graphics, dl_u8 widthInBytes, dl_u8 rows)
; list __rc2/3, x A, y X, graphics __rc4/5, widthInBytes __rc6, rows __rc7
.section .text.Sprites_Draw,"ax",@progbits
.global Sprites_Draw
.LdrawNothing:
    rts

Sprites_Draw:
    ; nothing below the screen and nothing without rows
    cpx #SCREEN_HEIGHT
    bcs .LdrawNothing
    ldy mos8(ROWS)
    beq .LdrawNothing
    sta mos8(X_POSITION)
    stx mos8(Y_POSITION)

    ; cut short at the bottom: rows = min(rows, SCREEN_HEIGHT - y)
    lda #SCREEN_HEIGHT
    sec
    sbc mos8(Y_POSITION)
    cmp mos8(ROWS)
    bcs .LdrawRowsFit
    sta mos8(ROWS)
.LdrawRowsFit:

    ; width index = (width - 1) * 8 - 1, so width index + rows picks the entry
    ldy mos8(WIDTH)
    dey
    cpy #SPRITE_MAXIMUM_WIDTH
    bcs .LdrawNothing
    tya
    .rept HALF_ROWS_SHIFT
    asl
    .endr
    ; carry is clear, so this takes 1
    sbc #0
    sta mos8(WIDTH_INDEX)

    ; next entry, unless the list is full
    ldy #SPRITE_LIST_NEXT_OFFSET
    lda (LIST_LOW),y
    ldy #SPRITE_LIST_END_OFFSET
    cmp (LIST_LOW),y
    bcs .LdrawNothing
    sta mos8(ENTRY)

    ; a saving list keeps rows * width bytes, unless the buffer is full
    lda spriteSaveNext
    sta mos8(SAVE_INDEX)
    ldy #SPRITE_LIST_SAVES_OFFSET
    lda (LIST_LOW),y
    beq .LdrawSavesKept
    lda mos8(ROWS)
    ldy mos8(WIDTH)
    clc
.LdrawAddRows:
    dey
    beq .LdrawSaveSize
    adc mos8(ROWS)
    jmp .LdrawAddRows
.LdrawSaveSize:
    adc mos8(SAVE_INDEX)
    bcs .LdrawNothing
    sta spriteSaveNext
.LdrawSavesKept:

    ldx mos8(ENTRY)
    txa
    clc
    adc #1
    ldy #SPRITE_LIST_NEXT_OFFSET
    sta (LIST_LOW),y

    ; line address with x / 4 in the low 5 bits
    ldy mos8(Y_POSITION)
    lda mos8(X_POSITION)
    .rept PIXELS_PER_BYTE_SHIFT
    lsr
    .endr
    ora lineAddressLow,y
    sta mos8(SCREEN_LOW)
    sta spriteScreenLow,x
    lda lineAddressHigh,y
    sta mos8(SCREEN_HIGH)
    sta spriteScreenHigh,x

    ; for Sprites_Erase
    lda mos8(SAVE_INDEX)
    sta spriteSaveIndex,x
    lda mos8(WIDTH_INDEX)
    sta spriteWidthIndex,x
    lda mos8(ROWS)
    sta spriteRows,x

    ; more than 8 rows: do the bottom half first, a page on
    cmp #(HALF_ROWS + 1)
    bcc .LdrawLastHalf
    sbc #HALF_ROWS
    inc mos8(SCREEN_HIGH)
    inc mos8(GRAPHICS_HIGH)
    jsr .LdrawHalf
    stx mos8(SAVE_INDEX)
    dec mos8(SCREEN_HIGH)
    dec mos8(GRAPHICS_HIGH)
    lda #HALF_ROWS
.LdrawLastHalf:
    ; falls through

; draws A rows (1-8), saving from SAVE_INDEX. returns X after the last save
.LdrawHalf:
    clc
    adc mos8(WIDTH_INDEX)
    asl
    tax
    lda .LdrawEntries,x
    sta mos8(JUMP_LOW)
    lda .LdrawEntries + 1,x
    sta mos8(JUMP_HIGH)
    ldx mos8(SAVE_INDEX)
    jmp (JUMP_LOW)

    DRAW_HALF 1
    DRAW_HALF 2
    DRAW_HALF 3

.section .rodata.spriteDrawEntries,"a",@progbits
.LdrawEntries:
    HALF_ENTRIES draw, 1
    HALF_ENTRIES draw, 2
    HALF_ENTRIES draw, 3

; void Sprites_DrawDrops(SpriteList* list, dl_u8 firstRow, dl_u8 endRow)
; list __rc2/3 (Sprites_Draw leaves it alone), firstRow A, endRow X.
; the current drop's offset is on the stack
;
; the fast path looks up everything that only depends on the shift.
; drops at the bottom edge or in a non-saving list go through Sprites_Draw

; per width: the width index, the save bytes, and the offset of the code for all its rows
#define DROP_WIDTH_INDEX(width)         ((((width) - 1) * HALF_ROWS - 1) & 0xff)
#define DROP_SAVE_SIZE(width)           ((width) * SPRITE_DROP_ROWS)
#define DROP_ENTRY_OFFSET(width)        ((((width) - 1) * HALF_ROWS + SPRITE_DROP_ROWS - 1) * 2)

#if SPRITE_DROP_ROWS > HALF_ROWS
#error "Sprites_DrawDrops draws a drop in one half"
#endif

; lowest y that doesn't run off the bottom
#define DROP_LAST_WHOLE_ROW             (SCREEN_HEIGHT - SPRITE_DROP_ROWS)

.section .text.Sprites_DrawDrops,"ax",@progbits
.global Sprites_DrawDrops
Sprites_DrawDrops:
    sta dropsFirstRow
    stx dropsEndRow
    ldy #SPRITE_LIST_SAVES_OFFSET
    lda (LIST_LOW),y
    sta dropsListSaves
    lda #0
.LdrawDropsLoop:
    pha
    tax

    ; wiggling (timer negative) or falling (more than 1)
    lda dropData_drops + SPRITE_DROP_WIGGLE_TIMER_OFFSET,x
    bmi .LdrawDropInRows
    cmp #2
    bcc .LnextDrop

.LdrawDropInRows:
    lda dropData_drops + SPRITE_DROP_Y_HIGH_OFFSET,x
    cmp dropsFirstRow
    bcc .LnextDrop
    cmp dropsEndRow
    bcs .LnextDrop
    jsr .LdrawDrop

.LnextDrop:
    pla
    clc
    adc #SPRITE_DROP_SIZE
    cmp #(SPRITE_DROP_SIZE * SPRITE_DROP_COUNT)
    bne .LdrawDropsLoop
    rts

.LdrawDropNothing:
    rts

; drop at offset X, y in A, carry clear
.LdrawDrop:
    ; skip the blank rows left out of the graphics
    adc #SPRITE_DROP_LEFT_OUT_TOP_ROWS
    sta mos8(Y_POSITION)
    cmp #(DROP_LAST_WHOLE_ROW + 1)
    bcs .LdrawDropWithSpritesDraw
    lda dropsListSaves
    beq .LdrawDropWithSpritesDraw

    ; next entry, unless the list is full
    ldy #SPRITE_LIST_NEXT_OFFSET
    lda (LIST_LOW),y
    ldy #SPRITE_LIST_END_OFFSET
    cmp (LIST_LOW),y
    bcs .LdrawDropNothing
    sta mos8(ENTRY)

    ; X is the shift from here
    lda dropData_drops + SPRITE_DROP_X_OFFSET,x
    sta mos8(X_POSITION)
    and #SPRITE_SHIFT_MASK
    tax

    ; unless the save buffer is full
    lda spriteSaveNext
    sta mos8(SAVE_INDEX)
    clc
    adc .LdropSaveSizes,x
    bcs .LdrawDropNothing
    sta spriteSaveNext

    ; graphics (2 byte pointers) and drawing code
    txa
    asl
    tay
    lda dropSprites,y
    sta mos8(GRAPHICS_LOW)
    lda dropSprites + 1,y
    sta mos8(GRAPHICS_HIGH)
    ldy .LdropEntryOffsets,x
    lda .LdrawEntries,y
    sta mos8(JUMP_LOW)
    lda .LdrawEntries + 1,y
    sta mos8(JUMP_HIGH)
    lda .LdropWidthIndexes,x

    ; X is the entry from here
    ldx mos8(ENTRY)
    sta spriteWidthIndex,x
    lda #SPRITE_DROP_ROWS
    sta spriteRows,x
    lda mos8(SAVE_INDEX)
    sta spriteSaveIndex,x
    inx
    txa
    ldy #SPRITE_LIST_NEXT_OFFSET
    sta (LIST_LOW),y
    dex

    ; line address with x / 4 in the low 5 bits
    ldy mos8(Y_POSITION)
    lda mos8(X_POSITION)
    .rept PIXELS_PER_BYTE_SHIFT
    lsr
    .endr
    ora lineAddressLow,y
    sta mos8(SCREEN_LOW)
    sta spriteScreenLow,x
    lda lineAddressHigh,y
    sta mos8(SCREEN_HIGH)
    sta spriteScreenHigh,x

    ; the drawing code's rts returns from .LdrawDrop
    ldx mos8(SAVE_INDEX)
    jmp (JUMP_LOW)

.LdrawDropWithSpritesDraw:
    lda dropData_drops + SPRITE_DROP_X_OFFSET,x
    and #SPRITE_SHIFT_MASK
    tay
    lda dropShiftWidths,y
    sta mos8(WIDTH)
    tya
    asl
    tay
    lda dropSprites,y
    sta mos8(GRAPHICS_LOW)
    lda dropSprites + 1,y
    sta mos8(GRAPHICS_HIGH)
    lda #SPRITE_DROP_ROWS
    sta mos8(ROWS)

    ; x in A, y in X
    lda dropData_drops + SPRITE_DROP_X_OFFSET,x
    ldx mos8(Y_POSITION)
    jmp Sprites_Draw

.section .rodata.dropShiftTables,"a",@progbits
; by shift
.LdropSaveSizes:
    .byte DROP_SAVE_SIZE(SPRITE_DROP_SHIFT0_WIDTH)
    .byte DROP_SAVE_SIZE(SPRITE_DROP_SHIFT1_WIDTH)
    .byte DROP_SAVE_SIZE(SPRITE_DROP_SHIFT2_WIDTH)
    .byte DROP_SAVE_SIZE(SPRITE_DROP_SHIFT3_WIDTH)
.LdropEntryOffsets:
    .byte DROP_ENTRY_OFFSET(SPRITE_DROP_SHIFT0_WIDTH)
    .byte DROP_ENTRY_OFFSET(SPRITE_DROP_SHIFT1_WIDTH)
    .byte DROP_ENTRY_OFFSET(SPRITE_DROP_SHIFT2_WIDTH)
    .byte DROP_ENTRY_OFFSET(SPRITE_DROP_SHIFT3_WIDTH)
.LdropWidthIndexes:
    .byte DROP_WIDTH_INDEX(SPRITE_DROP_SHIFT0_WIDTH)
    .byte DROP_WIDTH_INDEX(SPRITE_DROP_SHIFT1_WIDTH)
    .byte DROP_WIDTH_INDEX(SPRITE_DROP_SHIFT2_WIDTH)
    .byte DROP_WIDTH_INDEX(SPRITE_DROP_SHIFT3_WIDTH)

.section .bss.dropsRows,"aw",@nobits
dropsFirstRow:
    .zero 1
dropsEndRow:
    .zero 1
dropsListSaves:
    .zero 1

; void Sprites_Erase(SpriteList* list)
; list __rc2/3
.section .text.Sprites_Erase,"ax",@progbits
.global Sprites_Erase
Sprites_Erase:
    ; walk from next back to first, and empty the list
    ldy #SPRITE_LIST_FIRST_OFFSET
    lda (LIST_LOW),y
    sta mos8(FIRST_ENTRY)
    ldy #SPRITE_LIST_NEXT_OFFSET
    lda (LIST_LOW),y
    sta mos8(ENTRY)
    lda mos8(FIRST_ENTRY)
    sta (LIST_LOW),y
    ldy #SPRITE_LIST_SAVES_OFFSET
    lda (LIST_LOW),y
    sta mos8(LIST_SAVES)

.LeraseNext:
    ldx mos8(ENTRY)
    cpx mos8(FIRST_ENTRY)
    bne .LeraseSprite
    rts

.LeraseSprite:
    dex
    stx mos8(ENTRY)

    lda spriteScreenLow,x
    sta mos8(SCREEN_LOW)
    lda spriteScreenHigh,x
    sta mos8(SCREEN_HIGH)
    lda spriteWidthIndex,x
    sta mos8(WIDTH_INDEX)

    lda mos8(LIST_SAVES)
    bne .LeraseFromSaves

    ; copy the clean background back
    lda mos8(SCREEN_LOW)
    sta mos8(SOURCE_LOW)
    lda mos8(SCREEN_HIGH)
    clc
    adc #CLEAN_BACKGROUND_PAGE_OFFSET
    sta mos8(SOURCE_HIGH)
    lda spriteRows,x
    jsr .LcopyHalves
    jmp .LeraseNext

.LeraseFromSaves:
    ; put the saves back and free them
    lda spriteSaveIndex,x
    sta mos8(SAVE_INDEX)
    sta spriteSaveNext
    lda spriteRows,x

    ; same half order as the drawing
    cmp #(HALF_ROWS + 1)
    bcc .LrestoreLastHalf
    sbc #HALF_ROWS
    inc mos8(SCREEN_HIGH)
    jsr .LrestoreHalf
    stx mos8(SAVE_INDEX)
    dec mos8(SCREEN_HIGH)
    lda #HALF_ROWS
.LrestoreLastHalf:
    jsr .LrestoreHalf
    jmp .LeraseNext

; puts back A rows (1-8) from SAVE_INDEX. returns X after the last one
.LrestoreHalf:
    clc
    adc mos8(WIDTH_INDEX)
    asl
    tax
    lda .LrestoreEntries,x
    sta mos8(JUMP_LOW)
    lda .LrestoreEntries + 1,x
    sta mos8(JUMP_HIGH)
    ldx mos8(SAVE_INDEX)
    jmp (JUMP_LOW)

    RESTORE_HALF 1
    RESTORE_HALF 2
    RESTORE_HALF 3

.section .rodata.spriteRestoreEntries,"a",@progbits
.LrestoreEntries:
    HALF_ENTRIES restore, 1
    HALF_ENTRIES restore, 2
    HALF_ENTRIES restore, 3

; void Sprites_Copy(dl_u8 x, dl_u8 y, const dl_u8* graphics, dl_u8 widthInBytes, dl_u8 rows)
; x A, y X, graphics __rc2/3, widthInBytes __rc4, rows __rc5
.section .text.Sprites_Copy,"ax",@progbits
.global Sprites_Copy
Sprites_Copy:
    jsr .LcopyScreenAddress
    lda __rc2
    sta mos8(SOURCE_LOW)
    lda __rc3
    sta mos8(SOURCE_HIGH)
    jmp .LcopyRows

; void Sprites_Restore(dl_u8 x, dl_u8 y, dl_u8 widthInBytes, dl_u8 rows)
; x A, y X, widthInBytes __rc2, rows __rc3
.global Sprites_Restore
Sprites_Restore:
    ldy __rc2
    sty mos8(COPY_WIDTH)
    ldy __rc3
    sty mos8(COPY_ROWS)
    jsr .LcopyScreenAddress
    lda mos8(SCREEN_LOW)
    sta mos8(SOURCE_LOW)
    lda mos8(SCREEN_HIGH)
    clc
    adc #CLEAN_BACKGROUND_PAGE_OFFSET
    sta mos8(SOURCE_HIGH)

.LcopyRows:
    ; same checks and width index as Sprites_Draw
    ldy mos8(COPY_WIDTH)
    dey
    cpy #SPRITE_MAXIMUM_WIDTH
    bcs .LcopyNothing
    tya
    .rept HALF_ROWS_SHIFT
    asl
    .endr
    ; carry is clear, so this takes 1
    sbc #0
    sta mos8(WIDTH_INDEX)
    lda mos8(COPY_ROWS)
    beq .LcopyNothing

; copies A rows (1-16) from SOURCE to SCREEN, bottom half first
.LcopyHalves:
    cmp #(HALF_ROWS + 1)
    bcc .LcopyLastHalf
    sbc #HALF_ROWS
    inc mos8(SCREEN_HIGH)
    inc mos8(SOURCE_HIGH)
    jsr .LcopyHalf
    dec mos8(SCREEN_HIGH)
    dec mos8(SOURCE_HIGH)
    lda #HALF_ROWS
.LcopyLastHalf:
    ; falls through

; copies A rows (1-8)
.LcopyHalf:
    clc
    adc mos8(WIDTH_INDEX)
    asl
    tax
    lda .LcopyEntries,x
    sta mos8(JUMP_LOW)
    lda .LcopyEntries + 1,x
    sta mos8(JUMP_HIGH)
    jmp (JUMP_LOW)

.LcopyNothing:
    rts

; x in A, y in X
.LcopyScreenAddress:
    .rept PIXELS_PER_BYTE_SHIFT
    lsr
    .endr
    ora lineAddressLow,x
    sta mos8(SCREEN_LOW)
    lda lineAddressHigh,x
    sta mos8(SCREEN_HIGH)
    rts

    COPY_HALF 1
    COPY_HALF 2
    COPY_HALF 3

.section .rodata.spriteCopyEntries,"a",@progbits
.LcopyEntries:
    HALF_ENTRIES copy, 1
    HALF_ENTRIES copy, 2
    HALF_ENTRIES copy, 3

.section .rodata.lineAddresses,"a",@progbits
lineAddressLow:
    .set line, 0
    .rept SCREEN_HEIGHT
    .byte (SCREEN_MEMORY_ADDRESS + line * SCREEN_PITCH) & 0xff
    .set line, line + 1
    .endr
lineAddressHigh:
    .set line, 0
    .rept SCREEN_HEIGHT
    .byte (SCREEN_MEMORY_ADDRESS + line * SCREEN_PITCH) >> 8
    .set line, line + 1
    .endr

; the drawn sprites, one entry each
.section .noinit.spriteEntries,"aw",@nobits
spriteScreenLow:
    .zero SPRITE_ENTRY_COUNT
spriteScreenHigh:
    .zero SPRITE_ENTRY_COUNT
spriteSaveIndex:
    .zero SPRITE_ENTRY_COUNT
spriteWidthIndex:
    .zero SPRITE_ENTRY_COUNT
spriteRows:
    .zero SPRITE_ENTRY_COUNT

.section .bss.spriteSaveNext,"aw",@nobits
.global spriteSaveNext
spriteSaveNext:
    .zero 1

; page aligned so indexing with X never crosses a page
.section .noinit.spriteSaveBuffer,"aw",@nobits
.balign SAVE_BUFFER_SIZE
spriteSaveBuffer:
    .zero SAVE_BUFFER_SIZE
