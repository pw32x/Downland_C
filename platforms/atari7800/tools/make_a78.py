"""Puts the A78 header on the cartridge, so emulators know what hardware it needs.

Usage:  python make_a78.py <cartridge image> <a78 file>
"""

import sys

HEADER_SIZE = 128
HEADER_VERSION = 3
CARTRIDGE_SIZE = 48 * 1024
TITLE = b"Downland"
TITLE_SIZE = 32

# no banking or extra hardware
CARTRIDGE_TYPE_FLAT = 0x0000

JOYSTICK_7800 = 1
TELEVISION_NTSC = 0


def fail(message):
    print("make_a78: " + message, file=sys.stderr)
    sys.exit(1)


def main():
    if len(sys.argv) != 3:
        fail("usage: make_a78.py <cartridge image> <a78 file>")

    with open(sys.argv[1], "rb") as file:
        cartridge = file.read()
    if len(cartridge) != CARTRIDGE_SIZE:
        fail("the cartridge image is %d bytes, not %d" % (len(cartridge), CARTRIDGE_SIZE))

    header = bytearray(HEADER_SIZE)
    header[0] = HEADER_VERSION
    header[1:17] = b"ATARI7800".ljust(16, b"\0")
    header[17:17 + TITLE_SIZE] = TITLE.ljust(TITLE_SIZE, b"\0")
    header[49:53] = len(cartridge).to_bytes(4, "big")
    header[53:55] = CARTRIDGE_TYPE_FLAT.to_bytes(2, "big")
    header[55] = JOYSTICK_7800
    header[56] = JOYSTICK_7800
    header[57] = TELEVISION_NTSC
    header[100:128] = b"ACTUAL CART DATA STARTS HERE"

    with open(sys.argv[2], "wb") as file:
        file.write(header + cartridge)


if __name__ == "__main__":
    main()
