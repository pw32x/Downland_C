"""Builds the bank switched TI-99/4A cartridge image from the linked downland.elf.

Usage: make_cartridge.py <objcopy> <downland.elf> <cartridge.bin>

Every 8KB bank starts with the same cartridge header and loader (the .loader section,
LOADER_SIZE bytes). After it:
  banks 0 to 3     the program (.text, then .data's initial values), which the
                   loader copies to >A000->FFFF
  banks 4 and up   data the program shows at >6000, from the .bank04, .bank05... sections
                   (a bank with no section is left empty)
The cartridge is padded to CARTRIDGE_BANK_COUNT banks, a power of two.

The banks are switched with the non-inverted "378" scheme (a write to >6000 + 2 * n shows
bank n). Classic99 recognises that scheme from a file name ending in 8.bin.
"""

import os
import subprocess
import sys
import tempfile

BANK_SIZE = 0x2000
LOADER_SIZE = 0x80
BANK_DATA_SIZE = BANK_SIZE - LOADER_SIZE
PROGRAM_SIZE = 0x6000           # the 24KB high memory expansion, >A000->FFFF
PROGRAM_BANK_COUNT = 4
FIRST_DATA_BANK = 4
CARTRIDGE_BANK_COUNT = 8
EMPTY_BYTE = b"\x00"


def extract_sections(objcopy_path, elf_path, section_names, output_path):
    command = [objcopy_path, "-O", "binary"]

    for section_name in section_names:
        command += ["-j", section_name]

    command += [elf_path, output_path]
    subprocess.run(command, check=True)

    with open(output_path, "rb") as section_file:
        return section_file.read()


def build_bank(loader, bank_data, bank_number):
    if len(bank_data) > BANK_DATA_SIZE:
        raise SystemExit("bank %d holds %d bytes, more than the %d that fit" % (bank_number, len(bank_data), BANK_DATA_SIZE))

    padded_loader = loader + EMPTY_BYTE * (LOADER_SIZE - len(loader))
    padded_data = bank_data + EMPTY_BYTE * (BANK_DATA_SIZE - len(bank_data))
    return padded_loader + padded_data


def main():
    if len(sys.argv) != 4:
        raise SystemExit(__doc__)

    objcopy_path = sys.argv[1]
    elf_path = sys.argv[2]
    cartridge_path = sys.argv[3]

    with tempfile.TemporaryDirectory() as temporary_directory:
        def section_path(name):
            return os.path.join(temporary_directory, name + ".bin")

        loader = extract_sections(objcopy_path, elf_path, [".loader"], section_path("loader"))
        program = extract_sections(objcopy_path, elf_path, [".text", ".data"], section_path("program"))

        data_banks = []
        for bank_number in range(FIRST_DATA_BANK, CARTRIDGE_BANK_COUNT):
            section_name = ".bank%02d" % bank_number
            data_banks.append(extract_sections(objcopy_path, elf_path, [section_name], section_path(section_name)))

    if len(loader) > LOADER_SIZE:
        raise SystemExit("the loader is %d bytes, more than LOADER_SIZE (%d)" % (len(loader), LOADER_SIZE))

    if len(program) > PROGRAM_SIZE:
        raise SystemExit("the program is %d bytes, more than the %d of the high memory expansion" % (len(program), PROGRAM_SIZE))

    cartridge = bytearray()

    for bank_number in range(PROGRAM_BANK_COUNT):
        program_part = program[bank_number * BANK_DATA_SIZE:(bank_number + 1) * BANK_DATA_SIZE]
        cartridge += build_bank(loader, program_part, bank_number)

    for bank_offset, data_bank in enumerate(data_banks):
        cartridge += build_bank(loader, data_bank, FIRST_DATA_BANK + bank_offset)

    with open(cartridge_path, "wb") as cartridge_file:
        cartridge_file.write(cartridge)

    print("%s: %d banks, program %d of %d bytes (%d free)" % (cartridge_path, len(cartridge) // BANK_SIZE, len(program), PROGRAM_SIZE, PROGRAM_SIZE - len(program)))


main()
