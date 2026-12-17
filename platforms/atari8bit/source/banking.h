#ifndef BANKING_INCLUDE_H
#define BANKING_INCLUDE_H

// the computers' MegaCart shows one 16 KB bank at a time at $8000-$BFFF.
// the 5200's cart is a plain 32 KB, so all this does nothing there
//
// every bank ends with the same common block: startup, the main loop, the interrupt,
// the bank switching, and anything more than one bank uses. tools/assign_banks.py
// works out where everything goes at build time. a section named .text.common.<name>
// always goes in the common block
//
// code only gets into another bank through BANKED_CALL, or BANK_SELECT from the
// common block. the build stops if anything else crosses banks
//
// what the build can't catch: a pointer into the cartridge saved by one bank and
// followed by another. that's why main.c keeps its own currentRoomNumber

#define BANK_ROOM_SETUP                 0       // drawing a room's clean background and text
#define BANK_DRAW                       1       // sprites, timer and sound, every frame
#define BANK_UPDATE                     2       // the game

#define FIRST_BANK                      0

#ifndef __ASSEMBLER__

#include "base_types.h"

#ifdef ATARI5200

#define BANK_ENTRY(bank, name)
#define BANKED_CALL(bank, function)     (function)()
#define BANK_SELECT(bank)               ((void)0)

#else

#define BANK_NUMBER_STRING(bank)        #bank
#define BANK_NUMBER_STRING_EXPANDED(bank) BANK_NUMBER_STRING(bank)

// assign_banks.py finds entry functions by their section name.
// noinline so they stay where the callers expect
#define BANK_ENTRY(bank, name)          __attribute__((noinline, section(".text.bank_entry_" BANK_NUMBER_STRING_EXPANDED(bank) "." #name)))

#define BANKED_CALL(bank, function)     Banking_Call((bank), (function))
#define BANK_SELECT(bank)               Banking_Select(bank)

// switches back to the calling bank after
void Banking_Call(dl_u8 bank, void (*function)(void));

void Banking_Select(dl_u8 bank);

#endif

#endif

#endif
