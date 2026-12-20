"""Packs the shared 1-bit sprite sheets for the Sord M5.

Usage:  python pack_sprites.py <generated folder>

The sheets are the C files DLExporter writes into generated/temp (<name>1bpp.c). They're packed one after
another with the LZ scheme in make_m5_data.py, and the M5 unpacks them into RAM at startup, loads
them into the video chip, then uses the RAM for the background tiles.

Writes packed_sprites.c and packed_sprites.h into the generated folder: the packed sheets, how big
they are unpacked, and where each sheet starts.
"""

import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import make_m5_data  # noqa: E402

GENERATED_NOTE = "// Made by tools/pack_sprites.py from the shared sprite sheets. Don't edit."

SHEET_NAMES = ["player", "playerRegen", "playerSplat", "ball", "bird", "diamond", "moneyBag", "key", "door",
               "playerLives", "playerLivesRegen"]


def fail(message):
    print("pack_sprites: " + message, file=sys.stderr)
    sys.exit(1)


def read_sheet(generated_folder, name):
    path = os.path.join(generated_folder, "temp", name + "1bpp.c")
    if not os.path.isfile(path):
        fail("the sprite sheet was not found: " + path)
    with open(path) as file:
        text = file.read()
    return bytes(int(value, 16) for value in re.findall(r"0x([0-9A-Fa-f]{2}),", text[text.index("{"):]))


def offset_name(name):
    """playerLivesRegen gives PLAYER_LIVES_REGEN_SHEET_OFFSET."""
    return re.sub(r"([a-z])([A-Z])", r"\1_\2", name).upper() + "_SHEET_OFFSET"


def main():
    if len(sys.argv) != 2:
        fail("usage: pack_sprites.py <generated folder>")
    generated_folder = sys.argv[1]

    sheets = b""
    offsets = []
    for name in SHEET_NAMES:
        offsets.append((name, len(sheets)))
        sheets += read_sheet(generated_folder, name)

    packed = make_m5_data.pack(sheets)
    if make_m5_data.unpack(packed, len(sheets)) != (sheets, len(packed)):
        fail("the packed sprite sheets don't unpack to the sheets")

    header = [GENERATED_NOTE, "", "#ifndef PACKED_SPRITES_INCLUDE_H", "#define PACKED_SPRITES_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "#define SPRITE_SHEETS_SIZE %d" % len(sheets)]
    header += ["#define %s %d" % (offset_name(name), offset) for name, offset in offsets]
    header += ["", "extern const dl_u8 packedSpriteSheets[%d];" % len(packed), "", "#endif", ""]

    source = [GENERATED_NOTE, "", '#include "packed_sprites.h"', "",
              "const dl_u8 packedSpriteSheets[%d] =" % len(packed), "{"]
    source += make_m5_data.byte_lines(packed)
    source += ["};", ""]

    with open(os.path.join(generated_folder, "packed_sprites.h"), "w") as file:
        file.write("\n".join(header))
    with open(os.path.join(generated_folder, "packed_sprites.c"), "w") as file:
        file.write("\n".join(source))

    print("pack_sprites: %d sprite sheets packed from %d to %d bytes" % (len(SHEET_NAMES), len(sheets), len(packed)))


if __name__ == "__main__":
    main()
