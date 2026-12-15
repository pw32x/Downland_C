#!/usr/bin/env python3
"""Converts the Intel hex file produced by SDCC into a plain 32KB MSX cartridge ROM.

The linker places the cartridge header at $4000 and the code and data after it,
up to $BFFF (see build/Makefile). The ROM file is those 32KB, unused bytes $FF.

usage: ihx2msx.py input.ihx output.rom
"""

import sys

CARTRIDGE_START = 0x4000
CARTRIDGE_END = 0xC000
CARTRIDGE_SIZE = CARTRIDGE_END - CARTRIDGE_START
EMPTY_BYTE = 0xFF
DATA_RECORD = 0
END_OF_FILE_RECORD = 1


def parse_ihx(path):
    records = []
    with open(path) as hexFile:
        for lineNumber, line in enumerate(hexFile, 1):
            line = line.strip()
            if not line:
                continue
            if not line.startswith(":"):
                raise ValueError(f"{path}:{lineNumber}: not an Intel hex record")
            recordBytes = bytes.fromhex(line[1:])
            length = recordBytes[0]
            address = (recordBytes[1] << 8) | recordBytes[2]
            recordType = recordBytes[3]
            data = recordBytes[4:4 + length]
            if (sum(recordBytes) & 0xFF) != 0:
                raise ValueError(f"{path}:{lineNumber}: bad checksum")
            if recordType == DATA_RECORD:
                records.append((address, data))
            elif recordType == END_OF_FILE_RECORD:
                break
    return records


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 1

    rom = bytearray([EMPTY_BYTE] * CARTRIDGE_SIZE)
    usedBytes = 0

    for address, data in parse_ihx(sys.argv[1]):
        end = address + len(data)
        if address < CARTRIDGE_START or end > CARTRIDGE_END:
            raise ValueError(
                f"data at {address:#06x}-{end - 1:#06x} is outside the cartridge "
                f"(everything must fit in $4000-$BFFF)")
        rom[address - CARTRIDGE_START:end - CARTRIDGE_START] = data
        usedBytes += len(data)

    if rom[0:2] != b"AB":
        raise ValueError("ROM does not start with the MSX 'AB' cartridge header")

    with open(sys.argv[2], "wb") as romFile:
        romFile.write(rom)

    print(f"{sys.argv[2]}: {len(rom)} bytes, {usedBytes} used, {CARTRIDGE_SIZE - usedBytes} free")
    return 0


if __name__ == "__main__":
    sys.exit(main())
