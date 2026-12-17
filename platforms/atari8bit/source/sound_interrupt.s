; ends a sound pulse when POKEY's timer runs out (see sound.c)
;
; the BIOS/OS IRQ vector pushes nothing, so we save our own registers.
; in the common block, since the IRQ can come in any bank

#include "atari_hardware.h"
#include "sound.h"

.section .text.common.soundPulseInterrupt,"ax",@progbits
.global soundPulseInterrupt
soundPulseInterrupt:
    pha
    txa
    pha

    ; timer interrupt off, which also clears it
    lda #0
    sta POKEY_IRQ_ENABLE_ADDRESS

    ; zero the pulse's register
    ldx soundPulseRegister
    cpx #SOUND_NO_PULSE
    beq .LnoPulse
    sta POKEY_BASE,x
    lda #SOUND_NO_PULSE
    sta soundPulseRegister
.LnoPulse:

    pla
    tax
    pla
    rti

.section .bss.soundPulseRegister,"aw",@nobits
.global soundPulseRegister
soundPulseRegister:
    .zero 1
