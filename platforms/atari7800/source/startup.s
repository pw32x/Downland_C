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

; MARIA's display list interrupt, from the last visible zone
.section .text.atari7800_nmi,"ax",@progbits
.global atari7800_nmi
atari7800_nmi:
    inc atari7800_frameCounter
    rti

.section .text.atari7800_irq,"ax",@progbits
.global atari7800_irq
atari7800_irq:
    rti

.section .bss.atari7800_frameCounter,"aw",@nobits
.global atari7800_frameCounter
atari7800_frameCounter:
    .zero 1
