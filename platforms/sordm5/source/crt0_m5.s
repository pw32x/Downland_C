;--------------------------------------------------------------------------
;  crt0_m5.s - startup code for a Sord M5 cartridge.
;
;  Based on the generic SDCC Z80 crt0 (Michael Hope, GPL with the SDCC linking
;  exception) and the MSX port's crt0_msx.s.
;
;  Memory map:
;    $0000-$1FFF  the M5's BIOS (only used to start the cartridge)
;    $2000-$6FFF  this cartridge: the header, then all of the code and data
;    $7000-$7007  RAM: the interrupt mode 2 vector table, one entry per CTC channel
;    $7008-       RAM: variables
;         -$7FFF  RAM: the stack, growing down from $8000
;
;  How the BIOS starts a cartridge (its code at $00E4): if the byte at $2000 isn't
;  $FF, it calls the routine whose address is at $2003, then jumps to the address
;  at $2001. Unless the byte at $2000 is $02, it first looks for a second
;  cartridge header at $4000, which on this cartridge is code, so the byte is $02.
;
;  The BIOS is not used after startup. The video chip's frame interrupt goes
;  through channel 3 of the CTC (a Z80 counter/timer chip), set to count one
;  edge: the CTC then interrupts with its vector, in interrupt mode 2. This
;  code sets the CTC up as the BIOS does, with its own vector table, and stops
;  the BIOS's other interrupts (CTC channels 0 and 1).
;--------------------------------------------------------------------------

	.module crt0
	.globl _main
	.globl _m5_frameInterrupt

CTC_CHANNEL_0_PORT = 0x00
CTC_CHANNEL_1_PORT = 0x01
CTC_CHANNEL_3_PORT = 0x03
VIDEO_STATUS_PORT = 0x11

; A CTC control word: bit 0 set means a control word (clear, it's the vector).
; Reset, so the channel stops; no interrupt.
CTC_STOP_CHANNEL = 0x03
; Interrupt on, counter mode, count falling edges, a time constant follows, reset.
CTC_COUNT_FRAMES = 0xC7
CTC_COUNT_ONE = 1
; The vector base the CTC puts on the bus: channel n's vector is this plus n * 2.
CTC_VECTOR_BASE = 0x00

INTERRUPT_TABLE = 0x7000
INTERRUPT_TABLE_PAGE = 0x70
INTERRUPT_TABLE_ENTRIES = 4
STACK_TOP = 0x8000

; the byte at $2000 that keeps the BIOS from looking for a cartridge at $4000
ONE_CARTRIDGE_ONLY = 0x02

	;; the cartridge header, read by the BIOS
	.area _HEADER (ABS)
	.org 0x2000
	.db ONE_CARTRIDGE_ONLY
	.dw start           ; where the BIOS jumps to
	.dw bios_init       ; what the BIOS calls first

	;; Ordering of segments for the linker.
	.area _HOME
	.area _CODE
	.area _INITIALIZER
	.area _GSINIT
	.area _GSFINAL

	.area _DATA
	.area _INITIALIZED
	.area _BSEG
	.area _BSS
	.area _HEAP

	.area _CODE
bios_init:
	ret

start:
	di
	ld sp,#STACK_TOP
	im 2

	;; stop the BIOS's timer interrupts
	ld a,#CTC_STOP_CHANNEL
	out (CTC_CHANNEL_0_PORT),a
	out (CTC_CHANNEL_1_PORT),a
	out (CTC_CHANNEL_3_PORT),a

	;; clear the RAM used by uninitialized statics
	ld hl,#s__DATA
	ld (hl),#0
	ld de,#s__DATA+1
	ld bc,#l__DATA-1
	ldir

	;; initialise global variables
	call crt0_gsinit

	;; the vector table: every channel's entry leads to frame_interrupt
	ld hl,#INTERRUPT_TABLE
	ld b,#INTERRUPT_TABLE_ENTRIES
1$:
	ld (hl),#<frame_interrupt
	inc hl
	ld (hl),#>frame_interrupt
	inc hl
	djnz 1$
	ld a,#INTERRUPT_TABLE_PAGE
	ld i,a

	;; the CTC: the vector base, then channel 3 counting the video chip's frames
	ld a,#CTC_VECTOR_BASE
	out (CTC_CHANNEL_0_PORT),a
	ld a,#CTC_COUNT_FRAMES
	out (CTC_CHANNEL_3_PORT),a
	ld a,#CTC_COUNT_ONE
	out (CTC_CHANNEL_3_PORT),a
	in a,(VIDEO_STATUS_PORT)  ; drop a frame interrupt left from the BIOS

	ei
	call _main
2$:
	halt                ; main returned, stop here
	jr 2$

	;; The video chip's frame interrupt, through the CTC. Reading the video
	;; chip's status register acknowledges it; m5_frameInterrupt (m5_hardware.c)
	;; does the rest. The CTC needs the reti to know the interrupt is over.
frame_interrupt:
	push af
	push bc
	push de
	push hl
	push ix
	push iy
	in a,(VIDEO_STATUS_PORT)
	call _m5_frameInterrupt
	pop iy
	pop ix
	pop hl
	pop de
	pop bc
	pop af
	ei
	reti

	.area _GSINIT
crt0_gsinit::
	ld bc,#l__INITIALIZER
	ld a,b
	or a,c
	jr Z,crt0_gsinit_next
	ld de,#s__INITIALIZED
	ld hl,#s__INITIALIZER
	ldir
crt0_gsinit_next:
	.area _GSFINAL
	ret
