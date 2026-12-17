; the display list work, in assembly because it has to finish while MARIA is below the visible
; zones
;
; llvm-mos passes the first byte arguments in A, X, then __rc2, __rc3 and on. A, X, Y and
; __rc2 to __rc19 are free for a function to use.

#include "display_list_layout.h"
#include "graphics.h"

; addSprite's arguments and working values
#define GRAPHICS_COLUMN         __rc2
#define WIDTH_AND_PALETTE       __rc3
#define ZONE_END                __rc4
#define HORIZONTAL_POSITION     __rc5
#define GRAPHICS_PAGE           __rc6
#define DISPLAY_LIST_LOW        __rc8
#define DISPLAY_LIST_HIGH       __rc9

; void addSprite(dl_u8 x, dl_u8 y, dl_u8 graphicsColumn, dl_u8 widthInBytes, dl_u8 rows)
;
; adds an entry to each zone the sprite covers. Full zones are skipped.
;
; x is in A, y in X, graphicsColumn in __rc2, widthInBytes in __rc3, rows in __rc4
.section .text.addSprite,"ax",@progbits
.global addSprite
addSprite:
    cpx #SCREEN_HEIGHT
    bcs .LaddSpriteDone

    clc
    adc #HORIZONTAL_OFFSET
    sta mos8(HORIZONTAL_POSITION)

    ; the width, negated, with palette 0
    lda #0
    sec
    sbc mos8(WIDTH_AND_PALETTE)
    and #DISPLAY_LIST_WIDTH_MASK
    sta mos8(WIDTH_AND_PALETTE)

    ; MARIA reads a zone's bottom line from the entry's page and its top line from 7 pages up.
    ; The pages around the sprite graphics read as zeros (holey DMA), so a sprite can start on
    ; any line of the zone by picking the page.
    txa
    and #(ZONE_HEIGHT - 1)
    tay
    clc
    adc #(SPRITE_TOP_ROW_PAGE - (ZONE_HEIGHT - 1))
    sta mos8(GRAPHICS_PAGE)

    ; zones covered: (line in the first zone + rows + 7) / 8
    tya
    clc
    adc mos8(ZONE_END)
    adc #(ZONE_HEIGHT - 1)
    lsr
    lsr
    lsr
    sta mos8(ZONE_END)

    ; the zone after the last one, kept on the screen
    txa
    lsr
    lsr
    lsr
    tax
    clc
    adc mos8(ZONE_END)
    cmp #(VISIBLE_ZONE_COUNT + 1)
    bcc .LaddSpriteZoneEndOnScreen
    lda #VISIBLE_ZONE_COUNT
.LaddSpriteZoneEndOnScreen:
    sta mos8(ZONE_END)

    ; the first zone's display list
    txa
    asl
    tay
    lda displayListAddresses,y
    sta mos8(DISPLAY_LIST_LOW)
    lda displayListAddresses+1,y
    sta mos8(DISPLAY_LIST_HIGH)

.LaddSpriteZone:
    ldy zoneDisplayListFill,x
    cpy #(LAST_SPRITE_ENTRY_START + 1)
    bcs .LaddSpriteNextZone
    lda mos8(GRAPHICS_COLUMN)
    sta (DISPLAY_LIST_LOW),y
    iny
    lda mos8(WIDTH_AND_PALETTE)
    sta (DISPLAY_LIST_LOW),y
    iny
    lda mos8(GRAPHICS_PAGE)
    sta (DISPLAY_LIST_LOW),y
    iny
    lda mos8(HORIZONTAL_POSITION)
    sta (DISPLAY_LIST_LOW),y
    iny
    tya
    sta zoneDisplayListFill,x
.LaddSpriteNextZone:
    inx
    cpx mos8(ZONE_END)
    bcs .LaddSpriteDone

    ; next zone, 8 rows further down the frame
    lda mos8(DISPLAY_LIST_LOW)
    clc
    adc #DISPLAY_LIST_SIZE
    sta mos8(DISPLAY_LIST_LOW)
    bcc .LaddSpriteSamePage
    inc mos8(DISPLAY_LIST_HIGH)
.LaddSpriteSamePage:
    lda mos8(GRAPHICS_PAGE)
    sec
    sbc #ZONE_HEIGHT
    sta mos8(GRAPHICS_PAGE)
    jmp .LaddSpriteZone
.LaddSpriteDone:
    rts

; void resetSprites(void)
;
; takes out the moving sprites
.section .text.resetSprites,"ax",@progbits
.global resetSprites
resetSprites:
    ldx #(VISIBLE_ZONE_COUNT - 1)
.LresetSpritesZone:
    lda zoneStaticFill,x
    sta zoneDisplayListFill,x
    dex
    bpl .LresetSpritesZone
    rts

; void finishSprites(void)
;
; ends every zone's display list. unrolled for speed
.section .text.finishSprites,"ax",@progbits
.global finishSprites
finishSprites:
    lda #0
.Lzone = 0
.rept VISIBLE_ZONE_COUNT
    ldy zoneDisplayListFill + .Lzone
    sta displayLists + (.Lzone * DISPLAY_LIST_SIZE) + DISPLAY_LIST_END_MARKER_OFFSET,y
.Lzone = .Lzone + 1
.endr
    rts

; each zone's display list
.section .rodata.displayListAddresses,"a",@progbits
displayListAddresses:
.Lzone = 0
.rept VISIBLE_ZONE_COUNT
    .short displayLists + (.Lzone * DISPLAY_LIST_SIZE)
.Lzone = .Lzone + 1
.endr

; copyBackgroundEntries's working values
#define SOURCE_LOW              __rc2
#define SOURCE_HIGH             __rc3
#define DESTINATION_LOW         __rc4
#define DESTINATION_HIGH        __rc5
#define BYTES_LEFT              __rc6
#define ENTRY_START             __rc7
#define ENTRY_END               __rc8
#define ADDRESS_LOW             __rc9
#define ADDRESS_HIGH            __rc10
#define FILL                    __rc11

; void copyBackgroundEntries(const dl_u8* source)
;
; copies the part of the background between backgroundFirstHorizontal and
; backgroundEndHorizontal, then the wipe's border. Each zone is ended as soon as it's copied,
; from the top down, so MARIA never catches up with a half copied one.
;
; source is in __rc2 and __rc3. room_backgrounds.h has its layout.
.section .text.copyBackgroundEntries,"ax",@progbits
.global copyBackgroundEntries
copyBackgroundEntries:
    ldx #0

.LcopyZone:
    ; the zone's display list
    txa
    asl
    tay
    lda displayListAddresses,y
    sta mos8(DESTINATION_LOW)
    lda displayListAddresses+1,y
    sta mos8(DESTINATION_HIGH)
    lda #0
    sta mos8(FILL)

    ; the zone's byte count, or where the entries carry on from
    ldy #0
.LreadZoneCount:
    lda (SOURCE_LOW),y
    cmp #ZONE_ENTRIES_CONTINUE_AT
    bne .LzoneCountRead
    iny
    lda (SOURCE_LOW),y
    pha
    iny
    lda (SOURCE_LOW),y
    sta mos8(SOURCE_HIGH)
    pla
    sta mos8(SOURCE_LOW)
    ldy #0
    beq .LreadZoneCount
.LzoneCountRead:
    sta mos8(BYTES_LEFT)
    inc mos8(SOURCE_LOW)
    bne .LcopyEntry
    inc mos8(SOURCE_HIGH)

.LcopyEntry:
    lda mos8(BYTES_LEFT)
    bne .LcopyEntryHorizontalSpan
    jmp .LcopyZoneEntriesDone

.LcopyEntryHorizontalSpan:
    ; where the entry starts and ends. a width of 0 means 32, and a character is two positions
    ldy #3
    lda #0
    sec
    sbc (SOURCE_LOW),y
    and #DISPLAY_LIST_WIDTH_MASK
    bne .LcopyEntryWidthKnown
    lda #MAXIMUM_ENTRY_WIDTH
.LcopyEntryWidthKnown:
    asl
    ldy #4
    clc
    adc (SOURCE_LOW),y
    sta mos8(ENTRY_END)
    lda (SOURCE_LOW),y
    sta mos8(ENTRY_START)

    ; skip it if none of it is shown
    lda backgroundFirstHorizontal
    cmp mos8(ENTRY_END)
    bcs .LcopyNextEntry
    lda mos8(ENTRY_START)
    cmp backgroundEndHorizontal
    bcs .LcopyNextEntry

    ; the characters' address
    ldy #0
    lda (SOURCE_LOW),y
    sta mos8(ADDRESS_LOW)
    ldy #2
    lda (SOURCE_LOW),y
    sta mos8(ADDRESS_HIGH)

    ; cut off the characters before what is shown
    lda mos8(ENTRY_START)
    cmp backgroundFirstHorizontal
    bcs .LcopyEntryStartShown
    lda backgroundFirstHorizontal
    sec
    sbc mos8(ENTRY_START)
    lsr
    clc
    adc mos8(ADDRESS_LOW)
    sta mos8(ADDRESS_LOW)
    bcc .LcopyEntryAddressMoved
    inc mos8(ADDRESS_HIGH)
.LcopyEntryAddressMoved:
    lda backgroundFirstHorizontal
    sta mos8(ENTRY_START)
.LcopyEntryStartShown:

    ; and the characters after it
    lda mos8(ENTRY_END)
    cmp backgroundEndHorizontal
    bcc .LcopyEntryEndShown
    lda backgroundEndHorizontal
    sta mos8(ENTRY_END)
.LcopyEntryEndShown:

    ldy mos8(FILL)
    lda mos8(ADDRESS_LOW)
    sta (DESTINATION_LOW),y
    iny
    lda #DISPLAY_LIST_CHARACTER_MODE
    sta (DESTINATION_LOW),y
    iny
    lda mos8(ADDRESS_HIGH)
    sta (DESTINATION_LOW),y
    iny
    ; the width, negated: (start - end) / 2, keeping the sign
    lda mos8(ENTRY_START)
    sec
    sbc mos8(ENTRY_END)
    cmp #0x80
    ror
    and #DISPLAY_LIST_WIDTH_MASK
    sta (DESTINATION_LOW),y
    iny
    lda mos8(ENTRY_START)
    sta (DESTINATION_LOW),y
    iny
    sty mos8(FILL)

.LcopyNextEntry:
    lda mos8(SOURCE_LOW)
    clc
    adc #CHARACTER_ENTRY_SIZE
    sta mos8(SOURCE_LOW)
    bcc .LcopyNextEntrySourceMoved
    inc mos8(SOURCE_HIGH)
.LcopyNextEntrySourceMoved:
    lda mos8(BYTES_LEFT)
    sec
    sbc #CHARACTER_ENTRY_SIZE
    sta mos8(BYTES_LEFT)
    jmp .LcopyEntry

.LcopyZoneEntriesDone:
    ; the wipe's border
    lda backgroundBorderHorizontal
    cmp #NO_POSITION
    beq .LcopyBorderDone
    ldy mos8(FILL)
    lda #mos16lo(wipeBorderCharacter)
    sta (DESTINATION_LOW),y
    iny
    lda #DISPLAY_LIST_CHARACTER_MODE
    sta (DESTINATION_LOW),y
    iny
    lda #mos16hi(wipeBorderCharacter)
    sta (DESTINATION_LOW),y
    iny
    ; one character wide
    lda #DISPLAY_LIST_WIDTH_MASK
    sta (DESTINATION_LOW),y
    iny
    lda backgroundBorderHorizontal
    sta (DESTINATION_LOW),y
    iny
    sty mos8(FILL)
.LcopyBorderDone:

    ; end the display list
    ldy mos8(FILL)
    iny
    lda #0
    sta (DESTINATION_LOW),y
    lda mos8(FILL)
    sta zoneDisplayListFill,x
    sta zoneBackgroundFill,x
    sta zoneStaticFill,x

    inx
    cpx #VISIBLE_ZONE_COUNT
    bcs .LcopyDone
    jmp .LcopyZone
.LcopyDone:
    rts

; void startStaticSprites(void)
;
; takes out all the sprites, to build the static ones again
.section .text.startStaticSprites,"ax",@progbits
.global startStaticSprites
startStaticSprites:
    ldx #(VISIBLE_ZONE_COUNT - 1)
.LstartStaticSpritesZone:
    lda zoneBackgroundFill,x
    sta zoneDisplayListFill,x
    dex
    bpl .LstartStaticSpritesZone
    rts

; void keepStaticSprites(void)
;
; makes the sprites added so far the static ones
.section .text.keepStaticSprites,"ax",@progbits
.global keepStaticSprites
keepStaticSprites:
    ldx #(VISIBLE_ZONE_COUNT - 1)
.LkeepStaticSpritesZone:
    lda zoneDisplayListFill,x
    sta zoneStaticFill,x
    dex
    bpl .LkeepStaticSpritesZone
    rts
