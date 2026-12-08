;--------------------------------------------------------------------------
;  crt0_msx.s - startup code for a 16KB+ASCII16 MSX1 cartridge.
;
;  Based on the generic SDCC Z80 crt0 (Michael Hope, GPL with the SDCC linking
;  exception) and the devkitSMS crt0_sg.s (sverx).
;
;  Memory map:
;    $4000-$7FFF  ROM bank 0: this header and all of the code
;    $8000-$BFFF  switchable ROM bank (ASCII16 mapper, register at $7000)
;    $C000-$DFFF  RAM: variables
;    $E000-$E100  RAM: the interrupt mode 2 table (257 bytes, all $E1)
;    $E1E1-$E1E3  RAM: a jump to frame_interrupt, where the table sends the CPU
;    up to $F37F  RAM: the stack, growing down from $F380
;
;  The BIOS is not used after startup. The video chip's frame interrupt runs
;  frame_interrupt through interrupt mode 2, which doesn't need the BIOS: the
;  CPU reads its address from the table at I * 256 + (the byte on the data bus),
;  and as every byte of the table is $E1, that is $E1E1 whatever the byte is.
;--------------------------------------------------------------------------

	.module crt0
	.globl _main
	.globl _SG_init
	.globl _msx_frameInterrupt

VDP_STATUS_PORT = 0x99
INTERRUPT_TABLE = 0xE000
INTERRUPT_TABLE_PAGE = 0xE0
INTERRUPT_TABLE_SIZE = 257
INTERRUPT_TABLE_BYTE = 0xE1
INTERRUPT_JUMP = 0xE1E1
JUMP_INSTRUCTION = 0xC3

	;; MSX cartridge header, found by the BIOS at $4000
	.area _HEADER (ABS)
	.org 0x4000
	.db 0x41, 0x42      ; 'AB'
	.dw init            ; INIT: called by the BIOS at startup
	.dw 0               ; STATEMENT
	.dw 0               ; DEVICE
	.dw 0               ; TEXT
	.ds 6               ; reserved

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
init:
	di
	ld sp,#0xF380

	;; Page 2 ($8000) still has RAM selected: switch it to this cartridge's
	;; slot, which is the slot the BIOS found us in for page 1 ($4000).
	call 0x0138         ; RSLREG: read the primary slot register
	rrca
	rrca
	and a,#3            ; primary slot of page 1
	ld c,a
	add a,#0xC1
	ld l,a
	ld h,#0xFC          ; EXPTBL + slot
	ld a,(hl)
	and a,#0x80         ; is the slot expanded?
	or a,c
	ld c,a
	inc l
	inc l
	inc l
	inc l               ; SLTTBL + slot
	ld a,(hl)
	and a,#0x0C         ; secondary slot of page 1
	or a,c
	ld h,#0x80
	call 0x0024         ; ENASLT: select the slot for page 2
	di                  ; ENASLT leaves interrupts off, but make sure (they are turned on once the frame interrupt is set up)

	;; ASCII16 mapper: bank 0 at $4000 and $8000
	xor a,a
	ld (#0x6000),a
	ld (#0x7000),a

	;; clear the RAM used by uninitialized statics
	ld hl,#0xC000
	ld (hl),a
	ld de,#0xC001
	ld bc,#l__DATA-1
	ldir

	;; initialise global variables
	call crt0_gsinit

	;; the interrupt mode 2 table and the jump it leads to
	ld hl,#INTERRUPT_TABLE
	ld (hl),#INTERRUPT_TABLE_BYTE
	ld de,#INTERRUPT_TABLE+1
	ld bc,#INTERRUPT_TABLE_SIZE-1
	ldir
	ld a,#JUMP_INSTRUCTION
	ld (#INTERRUPT_JUMP),a
	ld hl,#frame_interrupt
	ld (#INTERRUPT_JUMP+1),hl
	ld a,#INTERRUPT_TABLE_PAGE
	ld i,a
	im 2
	in a,(VDP_STATUS_PORT)  ; drop a frame interrupt left from the BIOS

	call _SG_init
	ei
	call _main
1$:
	halt                ; main returned, stop here
	jr 1$

	;; The video chip's frame interrupt. Reading the status register
	;; acknowledges it; msx_frameInterrupt (msxlib.c) does the rest.
frame_interrupt:
	push af
	push bc
	push de
	push hl
	push ix
	push iy
	in a,(VDP_STATUS_PORT)
	call _msx_frameInterrupt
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
