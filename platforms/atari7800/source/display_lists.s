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
    iny
    lda mos8(GRAPHICS_PAGE)
    sta (DISPLAY_LIST_LOW),y
    iny
    lda mos8(HORIZONTAL_POSITION)
    sta (DISPLAY_LIST_LOW),y
    ; the width last. it replaces the end of the list, so MARIA never sees half an entry
    dey
    dey
    lda mos8(WIDTH_AND_PALETTE)
    sta (DISPLAY_LIST_LOW),y
    iny
    iny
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
#define ENTRIES_SIZE            __rc6
#define ENTRY_START             __rc7
#define ENTRY_END               __rc8
#define ADDRESS_LOW             __rc9
#define ADDRESS_HIGH            __rc10
#define SKIPPED_SIZE            __rc11
#define FIRST_SHOWN             __rc12
#define END_SHOWN               __rc13
#define END_SHOWN_PLUS_ONE      __rc14
#define WIDTH_BYTE_TWICE        __rc15
#define ENTRY_MODE              __rc16

; an entry's end is its start + this - its width byte * 2. the width byte is 32 - the width,
; and a character is two positions
#define WIDEST_ENTRY_POSITIONS  (MAXIMUM_ENTRY_WIDTH * 2)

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
    lda backgroundFirstHorizontal
    sta mos8(FIRST_SHOWN)
    ldy backgroundEndHorizontal
    sty mos8(END_SHOWN)
    iny
    sty mos8(END_SHOWN_PLUS_ONE)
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

    ; the zone's byte count, or where the entries carry on from
    ldy #0
    sty mos8(SKIPPED_SIZE)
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
    sta mos8(ENTRIES_SIZE)
    inc mos8(SOURCE_LOW)
    bne .LcopyEntry
    inc mos8(SOURCE_HIGH)

    ; y is the entry's offset in both the source and the destination
.LcopyEntry:
    cpy mos8(ENTRIES_SIZE)
    bne .LcopyNextEntry
    jmp .LcopyZoneEntriesDone
.LcopyNextEntry:

    iny
    iny
    iny
    lda (SOURCE_LOW),y
    asl
    sta mos8(WIDTH_BYTE_TWICE)
    iny
    lda (SOURCE_LOW),y
    cmp mos8(FIRST_SHOWN)
    bcc .LcopyPartOfEntry
    ; carry is set
    adc #(WIDEST_ENTRY_POSITIONS - 1)
    sec
    sbc mos8(WIDTH_BYTE_TWICE)
    cmp mos8(END_SHOWN_PLUS_ONE)
    bcs .LcopyPartOfEntry

    ; all of it is shown, so copy it as it is. most are, so this has to be fast
    lda (SOURCE_LOW),y
    sta (DESTINATION_LOW),y
    dey
    lda (SOURCE_LOW),y
    sta (DESTINATION_LOW),y
    dey
    lda (SOURCE_LOW),y
    sta (DESTINATION_LOW),y
    dey
    lda (SOURCE_LOW),y
    sta (DESTINATION_LOW),y
    dey
    lda (SOURCE_LOW),y
    sta (DESTINATION_LOW),y
    tya
    clc
    adc #CHARACTER_ENTRY_SIZE
    tay
    bne .LcopyEntry

.LcopyPartOfEntry:
    lda (SOURCE_LOW),y
    sta mos8(ENTRY_START)
    clc
    adc #WIDEST_ENTRY_POSITIONS
    sec
    sbc mos8(WIDTH_BYTE_TWICE)
    sta mos8(ENTRY_END)

    ; skip it if it's before the part shown
    lda mos8(FIRST_SHOWN)
    cmp mos8(ENTRY_END)
    bcs .LskipEntry

    ; the entries are in order, so if it's after the part shown, so are the rest
    lda mos8(ENTRY_START)
    cmp mos8(END_SHOWN)
    bcs .LskipRestOfZone

    ; the entry's address, and whether it's characters or graphics
    dey
    dey
    lda (SOURCE_LOW),y
    sta mos8(ADDRESS_HIGH)
    dey
    lda (SOURCE_LOW),y
    sta mos8(ENTRY_MODE)
    dey
    lda (SOURCE_LOW),y
    sta mos8(ADDRESS_LOW)

    ; cut off what's before the part shown. a character and a byte of graphics are the same width
    lda mos8(FIRST_SHOWN)
    sec
    sbc mos8(ENTRY_START)
    bcc .LcopyEntryStartShown
    lsr
    clc
    adc mos8(ADDRESS_LOW)
    sta mos8(ADDRESS_LOW)
    bcc .LcopyEntryAddressMoved
    inc mos8(ADDRESS_HIGH)
.LcopyEntryAddressMoved:
    lda mos8(FIRST_SHOWN)
    sta mos8(ENTRY_START)
.LcopyEntryStartShown:

    ; and the characters after it
    lda mos8(ENTRY_END)
    cmp mos8(END_SHOWN)
    bcc .LcopyEntryEndShown
    lda mos8(END_SHOWN)
    sta mos8(ENTRY_END)
.LcopyEntryEndShown:

    lda mos8(ADDRESS_LOW)
    sta (DESTINATION_LOW),y
    iny
    lda mos8(ENTRY_MODE)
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
    jmp .LcopyEntry

.LskipEntry:
    ; move the destination back, so y still works for both
    iny
    lda mos8(SKIPPED_SIZE)
    clc
    adc #CHARACTER_ENTRY_SIZE
    sta mos8(SKIPPED_SIZE)
    lda mos8(DESTINATION_LOW)
    sec
    sbc #CHARACTER_ENTRY_SIZE
    sta mos8(DESTINATION_LOW)
    bcs .LskipEntryDone
    dec mos8(DESTINATION_HIGH)
.LskipEntryDone:
    jmp .LcopyEntry

.LskipRestOfZone:
    dey
    dey
    dey
    dey

.LcopyZoneEntriesDone:
    ; the wipe's border
    lda backgroundBorderHorizontal
    cmp #NO_POSITION
    beq .LcopyBorderDone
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
.LcopyBorderDone:

    ; end the display list
    iny
    lda #0
    sta (DESTINATION_LOW),y
    dey
    tya
    sec
    sbc mos8(SKIPPED_SIZE)
    sta zoneDisplayListFill,x
    sta zoneBackgroundFill,x
    sta zoneStaticFill,x

    inx
    cpx #VISIBLE_ZONE_COUNT
    bcs .LcopyDone

    ; the next zone's entries
    lda mos8(SOURCE_LOW)
    clc
    adc mos8(ENTRIES_SIZE)
    sta mos8(SOURCE_LOW)
    bcc .LcopyNextZone
    inc mos8(SOURCE_HIGH)
.LcopyNextZone:
    jmp .LcopyZone
.LcopyDone:
    rts

; void hideDisplayLists(void)
;
; empties the display lists for a new screen. They're cleared all the way, because drawing a new
; room runs into the visible zones. Each sprite added then has a 0 after it to end the list.
.section .text_tail.hideDisplayLists,"ax",@progbits
.global hideDisplayLists
hideDisplayLists:
    lda #0
    ; end them all first, so MARIA doesn't see them half cleared
.Lzone = 0
.rept VISIBLE_ZONE_COUNT
    sta displayLists + (.Lzone * DISPLAY_LIST_SIZE) + DISPLAY_LIST_END_MARKER_OFFSET
.Lzone = .Lzone + 1
.endr

    ldx #(DISPLAY_LIST_SIZE - 1)
.LhideDisplayListsByte:
.Lzone = 0
.rept VISIBLE_ZONE_COUNT
    sta displayLists + (.Lzone * DISPLAY_LIST_SIZE),x
.Lzone = .Lzone + 1
.endr
    dex
    bmi .LhideDisplayListsDone
    jmp .LhideDisplayListsByte
.LhideDisplayListsDone:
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
