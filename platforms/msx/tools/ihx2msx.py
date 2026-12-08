#!/usr/bin/env python3
"""Converts the Intel hex file produced by SDCC into an MSX ASCII16 cartridge ROM.

Memory layout produced by the linker (see build/Makefile):
    $4000-$7FFF   the always visible code, written to ROM bank 0
    $8000-$BFFF   switchable data. Like devkitSMS' ihx2sms, every time the hex
                  file starts writing at exactly $8000 a new ROM bank is started.
                  The first one becomes bank FIRST_BANK (2), the next one 3 and so
                  on, which is what the game's SG_mapROMBank() calls expect.
                  Bank 1 is left empty.

usage: ihx2msx.py input.ihx output.rom
"""

import sys

BANK_SIZE = 0x4000
FIRST_BANK = 2


def parse_ihx(path):
    records = []
    with open(path) as f:
        for number, line in enumerate(f, 1):
            line = line.strip()
            if not line:
                continue
            if not line.startswith(":"):
                raise ValueError(f"{path}:{number}: not an Intel hex record")
            raw = bytes.fromhex(line[1:])
            length, address, kind = raw[0], (raw[1] << 8) | raw[2], raw[3]
            data = raw[4:4 + length]
            if (sum(raw) & 0xFF) != 0:
                raise ValueError(f"{path}:{number}: bad checksum")
            if kind == 0:
                records.append((address, data))
            elif kind == 1:
                break
    return records


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1

    records = parse_ihx(sys.argv[1])

    bank0 = bytearray(b"\xff" * BANK_SIZE)
    banks = []
    current = None

    for address, data in records:
        end = address + len(data)

        if 0x4000 <= address and end <= 0x8000:
            bank0[address - 0x4000:end - 0x4000] = data
        elif 0x8000 <= address and end <= 0xC000:
            if address == 0x8000:
                current = bytearray(b"\xff" * BANK_SIZE)
                banks.append(current)
            if current is None:
                raise ValueError(f"data at {address:#06x} before any bank started at 0x8000")
            current[address - 0x8000:end - 0x8000] = data
        else:
            raise ValueError(
                f"data at {address:#06x}-{end - 1:#06x} is outside the cartridge "
                f"(code must fit in $4000-$7FFF, banks in $8000-$BFFF)")

    total = FIRST_BANK + len(banks)
    size = 1
    while size < total:
        size *= 2  # power of two number of banks, as emulators and flash carts expect

    rom = bytearray(b"\xff" * (size * BANK_SIZE))
    rom[0:BANK_SIZE] = bank0
    for i, bank in enumerate(banks):
        offset = (FIRST_BANK + i) * BANK_SIZE
        rom[offset:offset + BANK_SIZE] = bank

    if rom[0:2] != b"AB":
        raise ValueError("ROM does not start with the MSX 'AB' cartridge header")

    with open(sys.argv[2], "wb") as f:
        f.write(rom)

    used = sum(1 for b in bank0 if b != 0xFF)
    print(f"{sys.argv[2]}: {len(rom)} bytes, {size} banks of 16KB "
          f"({len(banks)} data banks starting at bank {FIRST_BANK}), code uses about {used} of 16384 bytes")
    return 0


if __name__ == "__main__":
    sys.exit(main())
