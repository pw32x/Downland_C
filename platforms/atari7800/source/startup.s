#include "display_list_layout.h"
#include "sound.h"

; TIA's first sound register
#define AUDC0                   0x15

; llvm-mos runs the .init sections in order at reset. This one is first, before the soft stack
; (.init.100) and the C data and bss (.init.200) are set up.

.section .init.050,"ax",@progbits
    sei
    cld
    ; INPTCTRL: lock the console in 7800 mode, MARIA on, BIOS off. Has to be done right away.
    lda #$07
    sta $01
    ; CTRL: MARIA off until the display lists are ready
    lda #$7f
    sta $3c
    ; OFFSET is reserved and has to be 0
    lda #$00
    sta $38
    ; CTLSWA and CTLSWB: everything is an input. This also keeps the joysticks in one button
    ; mode, where either button is fire.
    sta $281
    sta $283
    ldx #$ff
    txs

; MARIA's display list interrupt. The last visible zone's counts the frame. While there's a sound
; pulse, the first one in the frame starts it and the second ends it.
.section .text.atari7800_nmi,"ax",@progbits
.global atari7800_nmi
atari7800_nmi:
    pha
    lda soundPulseStage
    bne .Lpulse
    inc atari7800_frameCounter
    pla
    rti

.Lpulse:
    txa
    pha
    ldx soundPulseRegister
    dec soundPulseStage
    beq .LendPulse

    ; start it, and turn this zone's interrupt off again
    lda soundPulseVolume
    sta AUDC0,x
    lda #PULSE_START_FLAGS_AND_HEIGHT
    sta displayListList + PULSE_START_DLL_ENTRY
    pla
    tax
    pla
    rti

.LendPulse:
    lda #0
    sta AUDC0,x
    ldx soundPulseEndEntry
    lda #VISIBLE_ZONE_FLAGS_AND_HEIGHT
    sta displayListList,x
    pla
    tax
    pla
    rti

.section .text.atari7800_irq,"ax",@progbits
.global atari7800_irq
atari7800_irq:
    rti

.section .bss.atari7800_frameCounter,"aw",@nobits
.global atari7800_frameCounter
atari7800_frameCounter:
    .zero 1

; set by sound.c. the register is an offset from AUDC0, the end entry from displayListList
.section .bss.soundPulse,"aw",@nobits
.global soundPulseStage
soundPulseStage:
    .zero 1
.global soundPulseRegister
soundPulseRegister:
    .zero 1
.global soundPulseVolume
soundPulseVolume:
    .zero 1
.global soundPulseEndEntry
soundPulseEndEntry:
    .zero 1
