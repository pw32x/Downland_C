; runs first, before llvm-mos sets up the soft stack (.init.100) and the C data (.init.200)
;
; we take the machine over from the BIOS or OS. all we use of them is the IRQ vector

#include "atari_hardware.h"
#include "banking.h"

#ifndef ATARI5200
; the OS calls this before starting the cart (see the trailer in build/atari800.ld).
; it can be called from any bank, so it's in the common block
.section .text.common.Cartridge_Initialize,"ax",@progbits
.global Cartridge_Initialize
Cartridge_Initialize:
    lda #FIRST_BANK
    sta CARTRIDGE_CONTROL_ADDRESS
    rts
#endif

.section .init.050,"ax",@progbits
    sei
    cld
    ldx #$ff
    txs
    lda #0
    ; no NMIs and no POKEY IRQs
    sta ANTIC_NMI_ENABLE_ADDRESS
    sta POKEY_IRQ_ENABLE_ADDRESS
    ; ANTIC off until the display list is set up
    sta ANTIC_DMA_CONTROL_ADDRESS
    ; no player missile graphics, normal priorities
    sta GTIA_GRAPHICS_CONTROL_ADDRESS
    sta GTIA_PRIORITY_ADDRESS
    ; silence
    sta POKEY_AUDIO_CONTROL_ADDRESS
