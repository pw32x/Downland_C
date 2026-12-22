; psgdac.s - plays the splat's square waves for the shared AY player (the wave is in
; soundSquareWaveLevel, soundSquareWaveWait and soundSquareWavePeriods, see sound_player.h).
;
; Channel A's volume register is used as a DAC: switched between the level and 0, with the CPU
; waiting in between, as the original does. A turn of the wait loop is 30 cycles: 26, plus the
; MSX's wait on each instruction fetch. The NABU's copy of this routine takes the same time.

AY_REGISTER = 0xA0
AY_WRITE = 0xA1
CHANNEL_A_VOLUME = 8

	.module psgdac
	.globl _playSquareWave
	.globl _soundSquareWaveLevel
	.globl _soundSquareWaveWait
	.globl _soundSquareWavePeriods

	.area _CODE
_playSquareWave::
	ld a,#CHANNEL_A_VOLUME
	out (AY_REGISTER),a     ; stays selected for the writes below
	ld a,(_soundSquareWaveLevel)
	ld d,a
	ld bc,(_soundSquareWaveWait)
	ld a,(_soundSquareWavePeriods)
	ld e,a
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
	ret
