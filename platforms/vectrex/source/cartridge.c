// The Vectrex cartridge header, which the BIOS reads at address 0: the copyright line, the
// music the BIOS plays at power-on, and the title it shows. It goes first in the cartridge
// (the .cartridge section of VIDE's PeerC startup code, crt0).

#include "base_types.h"

// the BIOS's first tune
#define BIOS_MUSIC_1                0xfd0d

typedef struct
{
    char copyright[11];         // must start with "g GCE" and end with $80
    const void* music;
    dl_s8 titleHeight;
    dl_u8 titleWidth;
    dl_s8 titleY;
    dl_s8 titleX;
    char title[10];             // ends with $80, then 0
} CartridgeHeader;

const CartridgeHeader cartridgeHeader __attribute__((section(".cartridge"), used)) =
{
    "g GCE 2026\x80",
    (const void*)BIOS_MUSIC_1,
    -8,
    80,
    -16,
    -64,
    "DOWNLAND\x80",
};
