; psgdac.s - plays the sound effects: one frame of AY-3-8910 register writes at a time.
;
; The original game on the Color Computer makes its sounds by writing values to the machine's DAC
; and waiting a precise number of cycles between the writes. The MSX's AY-3-8910 sound chip has no
; DAC, but a channel with its tone and noise switched off in the mixer stays on, and its volume
; register works as one. The MSX1 has no timer or line interrupt to time pulses with, and waiting
; for them with the CPU takes too much of a frame, so the sound chip is only changed once a frame:
; at the start of every frame, the frame interrupt (through msx_playSoundFrame in main.c) calls
;
;     psg_start_frame();
;
; with psg_ptr pointing at the frame to play. An effect is a stream of frames made from the
; recordings of the original by tools/coco2ay.py (the same sounds as the NABU port). A frame is
;
;     n  (r v) ... (r v)       n register writes: register r (0 to 15) gets the value v
;                              (n = $FF ends the effect)
;     then, once if there is   $02 level lo hi count
;     one                      a square wave of 'count' periods on channel A: the volume register as
;                              a DAC at 'level', waits (hi * 256 + lo) * 30 cycles (26, plus the
;                              MSX's wait on each instruction fetch), 0, waits the same, and
;                              again. The CPU waits.
;     and $00 to end the frame
;
; psg_start_frame plays the frame and leaves the start of the next frame in psg_next. psg_done is 1
; when the effect has ended. The only effect with a square wave is the splat.
;
; The AY is at ports $A0 (register), $A1 (write) and $A2 (read). The joystick code in msxlib.c uses
; the same chip (registers 14 and 15) and selects its register every time, so nothing here is left
; for it to trip on. The mixer value in register 7 always keeps bit 7 set and bit 6 clear.

AY_REGISTER = 0xA0
AY_WRITE = 0xA1

	.module psgdac
	.globl _psg_start_frame
	.globl _psg_ptr
	.globl _psg_next
	.globl _psg_done

	.area _DATA
_psg_ptr::
	.ds 2                   ; the frame to play (set by the caller)
_psg_next::
	.ds 2                   ; the frame after it
_psg_done::
	.ds 1

	.area _CODE
_psg_start_frame::
	xor a
	ld (_psg_done),a
	ld hl,(_psg_ptr)
	ld a,(hl)
	inc hl
	cp #0xFF
	jr z,end_effect
	or a
	jr z,square_record
	ld b,a
write_loop:
	ld a,(hl)               ; the register
	inc hl
	out (AY_REGISTER),a
	ld a,(hl)               ; the value
	inc hl
	out (AY_WRITE),a
	djnz write_loop
square_record:
	ld a,(hl)               ; 2 for a square wave, 0 for the end of the frame
	inc hl
	or a
	jr z,frame_end
	ld d,(hl)               ; the level
	inc hl
	ld c,(hl)               ; BC = iterations of the wait in half a period
	inc hl
	ld b,(hl)
	inc hl
	ld e,(hl)               ; the number of periods
	inc hl
	push hl                 ; HL is the wait counter below
	ld a,#8
	out (AY_REGISTER),a     ; volume of channel A: stays selected for the writes below
square_loop:
	ld a,d
	out (AY_WRITE),a
	ld h,b
	ld l,c
square_on:
	dec hl                  ; 6
	ld a,h                  ; 4
	or l                    ; 4
	jr nz,square_on         ; 12 (7 on the last)
	xor a
	out (AY_WRITE),a
	ld h,b
	ld l,c
square_off:
	dec hl
	ld a,h
	or l
	jr nz,square_off
	dec e
	jr nz,square_loop
	pop hl
	jr square_record
frame_end:
	ld (_psg_next),hl
	ret
end_effect:
	ld a,#1
	ld (_psg_done),a
	ret
