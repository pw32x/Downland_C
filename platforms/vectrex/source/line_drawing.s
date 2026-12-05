; The port's own versions of the BIOS's Draw_VLcs (vectrex_bios.h calls drawRunOverlapped). Each
; draws one run of lines in Draw_VLcs's format:
;
;       [line count - 1] [scale] then (rel y, rel x) for each line
;
; ENTRY: DP = $D0 (the VIA), X points to the run. EXIT: D, X and Y changed.
;
; How a line is drawn (as the BIOS does it): the line's y goes to the DAC and, with the
; multiplexer enabled for a moment, into the y sample and hold; the line's x goes to the DAC,
; which drives the x integrator directly; the shift register set to $FF turns the beam on; writing
; timer 1's high byte starts the timer and, through port B line 7, the integrators' ramp, which
; the timer stops when it runs out (after "scale" cycles). The CPU only waits while a line draws.
;
; drawRunSafe makes the same writes to the VIA as the BIOS, with the same number of cycles
; between them, so the beam does exactly what it does for Draw_VLcs; it only does less between
; the end of one line and the start of the next (the count is kept in Y rather than in RAM, and
; there is no Check0Ref at the end: every caller moves the beam back to the center itself).

        .module line_drawing

; the VIA's registers, in the direct page
VIA_PORT_B              = 0x00          ; bit 0: the multiplexer (0 enabled), bits 1-2: its channel
VIA_PORT_A              = 0x01          ; the DAC
VIA_TIMER_1_LOW         = 0x04          ; writing it sets the latch: the scale
VIA_TIMER_1_HIGH        = 0x05          ; writing it starts timer 1 and the ramp
VIA_SHIFT_REGISTER      = 0x0a          ; $FF: the beam on, 0: off
VIA_INTERRUPT_FLAGS     = 0x0d
TIMER_1_FLAG            = 0x40
BEAM_ON                 = 0xff

        .area   .bss
linesLeft:
        .blkb   1

        .area   .text

        .globl  _drawRunSafe
_drawRunSafe:
        ldd     ,x++                    ; the line count - 1 and the scale
        stb     *VIA_TIMER_1_LOW
        inca
        tfr     a,b
        clra
        tfr     d,y                     ; Y = the number of lines
safeLine:
        ldd     ,x++                    ; the line's y and x
        sta     *VIA_PORT_A             ; y to the DAC
        clr     *VIA_PORT_B             ; the multiplexer on: y into its sample and hold
        leay    -1,y                    ; (5 + 2 cycles, as the BIOS's LEAX and NOP)
        nop
        inc     *VIA_PORT_B             ; the multiplexer off
        stb     *VIA_PORT_A             ; x to the DAC
        ldd     #BEAM_ON * 256          ; A = the beam on, B = timer 1 high byte 0
        sta     *VIA_SHIFT_REGISTER     ; the beam on
        stb     *VIA_TIMER_1_HIGH       ; the ramp starts
        ldd     #TIMER_1_FLAG           ; A = 0 (the beam off, below), B = the flag to wait for
safeWait:
        bitb    *VIA_INTERRUPT_FLAGS
        beq     safeWait
        nop                             ; as the BIOS: a moment more before the beam goes off
        sta     *VIA_SHIFT_REGISTER     ; the beam off
        leay    ,y
        bne     safeLine
        rts

; drawRunOverlapped counts the line and fetches the next one while a line draws, rather than
; between lines, and turns the beam off at the end of every line and on again just before the
; next starts, as the BIOS does, so a corner is lit no longer than with Draw_VLcs.
;
; The counting and fetching take about 25 cycles before the first look at timer 1's flag (the
; BIOS looks after about 7). A line shorter than that would end, and stand lit at its end, until
; the routine got round to turning the beam off, longer than with the BIOS; so a run whose scale
; is below OVERLAP_MINIMUM_SCALE (object shapes and text) is drawn by drawRunSafe instead, which
; has the BIOS's timing.
OVERLAP_MINIMUM_SCALE   = 32

        .globl  _drawRunOverlapped
_drawRunOverlapped:
        ldb     1,x                     ; the scale
        cmpb    #OVERLAP_MINIMUM_SCALE
        lblo    _drawRunSafe
        ldd     ,x++                    ; the line count - 1 and the scale
        stb     *VIA_TIMER_1_LOW
        inca
        sta     linesLeft
        ldy     ,x++                    ; the first line's y and x
overlappedLine:
        tfr     y,d
        sta     *VIA_PORT_A             ; y to the DAC
        clr     *VIA_PORT_B             ; the multiplexer on
        brn     .                       ; 3 + 2 + 2 cycles, as the BIOS's LEAX and NOP
        nop
        nop
        inc     *VIA_PORT_B             ; the multiplexer off
        stb     *VIA_PORT_A             ; x to the DAC
        ldd     #BEAM_ON * 256
        sta     *VIA_SHIFT_REGISTER     ; the beam on
        stb     *VIA_TIMER_1_HIGH       ; the ramp starts
        ; while the line draws: count it and fetch the next one
        dec     linesLeft
        beq     overlappedLastLine
        ldy     ,x++                    ; the next line's y and x
        ldb     #TIMER_1_FLAG
overlappedWait:
        bitb    *VIA_INTERRUPT_FLAGS
        beq     overlappedWait
        clra                            ; (2 cycles, in place of the BIOS's NOP)
        sta     *VIA_SHIFT_REGISTER     ; the beam off
        bra     overlappedLine
overlappedLastLine:
        ldb     #TIMER_1_FLAG
overlappedLastWait:
        bitb    *VIA_INTERRUPT_FLAGS
        beq     overlappedLastWait
        clra
        sta     *VIA_SHIFT_REGISTER     ; the beam off
        rts
