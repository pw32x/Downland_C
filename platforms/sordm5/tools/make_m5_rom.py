"""Makes the Sord M5 cartridge image from the linker's Intel HEX file.

Usage:  python make_m5_rom.py <ihx file> <rom file>

The cartridge's memory starts at $2000. A plain cartridge is 16 KB ($2000-$5FFF); the M5 has
room for 20 KB ($2000-$6FFF), up to its RAM at $7000, and MAME runs a cartridge that size. The
image is padded with $FF to 16 KB when it fits, otherwise to 20 KB.
"""

import sys

CARTRIDGE_START = 0x2000
SMALL_CARTRIDGE_SIZE = 16 * 1024
LARGEST_CARTRIDGE_SIZE = 20 * 1024
RAM_START = 0x7000
EMPTY_BYTE = 0xFF

RECORD_DATA = 0x00
RECORD_END = 0x01


def fail(message):
    print("make_m5_rom: " + message, file=sys.stderr)
    sys.exit(1)


def read_intel_hex(path):
    """The bytes of an Intel HEX file, by address. Bytes for the RAM (variables the linker places
    there, which the startup code clears) are left out."""
    memory = {}
    with open(path) as file:
        for line in file:
            line = line.strip()
            if not line:
                continue
            if not line.startswith(":"):
                fail("not an Intel HEX file: " + path)
            record = bytes.fromhex(line[1:])
            count = record[0]
            address = (record[1] << 8) | record[2]
            record_type = record[3]
            if record_type == RECORD_END:
                break
            if record_type != RECORD_DATA:
                continue
            for offset in range(count):
                memory[address + offset] = record[4 + offset]
    return memory


def main():
    if len(sys.argv) != 3:
        fail("usage: make_m5_rom.py <ihx file> <rom file>")

    memory = read_intel_hex(sys.argv[1])
    for address in memory:
        if address < CARTRIDGE_START:
            fail("the program has bytes below the cartridge, at $%04X" % address)
        if address >= RAM_START:
            fail("the program runs into the RAM: it has bytes at $%04X" % address)

    used_size = max(memory) + 1 - CARTRIDGE_START
    cartridge_size = SMALL_CARTRIDGE_SIZE if used_size <= SMALL_CARTRIDGE_SIZE else LARGEST_CARTRIDGE_SIZE
    image = bytearray([EMPTY_BYTE]) * cartridge_size
    for address, value in memory.items():
        image[address - CARTRIDGE_START] = value

    with open(sys.argv[2], "wb") as file:
        file.write(image)

    print("make_m5_rom: %d bytes used of a %d KB cartridge (%d free)%s"
          % (used_size, cartridge_size // 1024, cartridge_size - used_size,
             "" if cartridge_size == SMALL_CARTRIDGE_SIZE else "; over 16 KB by %d" % (used_size - SMALL_CARTRIDGE_SIZE)))


if __name__ == "__main__":
    main()
