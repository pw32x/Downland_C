; in the common block, so we carry on at the same address in the new bank
;
; llvm-mos: the first byte argument in A, the first pointer in __rc2/3

#include "atari_hardware.h"
#include "banking.h"

#ifndef ATARI5200

; void Banking_Select(dl_u8 bank)
.section .text.common.Banking_Select,"ax",@progbits
.global Banking_Select
Banking_Select:
    sta Banking_currentBank
    sta CARTRIDGE_CONTROL_ADDRESS
    rts

; void Banking_Call(dl_u8 bank, void (*function)(void))
.section .text.common.Banking_Call,"ax",@progbits
.global Banking_Call
Banking_Call:
    ; keep the calling bank to switch back to
    tax
    lda Banking_currentBank
    pha
    txa
    jsr Banking_Select
    jsr .LcallFunction
    pla
    jmp Banking_Select

.LcallFunction:
    jmp (__rc2)

.section .bss.Banking_currentBank,"aw",@nobits
Banking_currentBank:
    .zero 1

#endif
