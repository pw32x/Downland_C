"""Puts the computers' cartridge code and data in banks (see source/banking.h).

Usage:
    python assign_banks.py layout <elf> <map> <bank count> <output folder>
        reads the first link (build/analysis_layout, with --emit-relocs) and writes
        bank_layout.ld and bank_sections.ld for the real link

    python assign_banks.py check <elf> <map>
        checks the real link. a bank may only take the address of another bank's entry
        function (BANKED_CALL). the common block may only call one (BANK_SELECT)

READELF is the path to llvm-readelf, if it isn't on the path.

Each function and table has its own section, and that's what gets placed. A section goes in
the bank whose entry functions reach it. If more than one bank reaches it, or main does,
it goes in the common block.

Pointers in RAM are followed through their starting values only. Pointers the game stores
while running aren't seen.
"""

import bisect
import collections
import os
import re
import subprocess
import sys

READELF = "llvm-readelf"

RAM_END = 0x4000

# bank n is at BASE + n * STEP. the low 16 bits are where the 6502 sees it
BANK_ADDRESS_BASE = 0x01000000
BANK_ADDRESS_STEP = 0x10000
BANK_WINDOW_START = 0x8000

CARTRIDGE_TRAILER_START = 0xBFFA

# every bank keeps $FF here (see build/atari800.ld), so its code goes around it
RIGHT_CARTRIDGE_MARKER = 0x9FFC
BANK_LOWER_PART_LENGTH = RIGHT_CARTRIDGE_MARKER - BANK_WINDOW_START
BANK_UPPER_PART_START = RIGHT_CARTRIDGE_MARKER + 1

# the common block starts on a page, so the display list at its start can't cross 1 KB
PAGE_SIZE = 0x100

COMMON = "common"

# taking a function's address, not calling it
ADDRESS_BYTE_RELOCATIONS = ("R_MOS_ADDR16_LO", "R_MOS_ADDR16_HI")

RELOCATION_SECTION_PREFIX = ".rela"

ENTRY_SECTION = re.compile(r"^\.text\.bank_entry_(\d+)\.(.+)$")
PLACEABLE_SECTION = re.compile(r"^\.(text|rodata)\..+$")
COMMON_SECTION = re.compile(r"^\.(text|rodata)\.common\..+$")

# address, load address, size, alignment, then the file and section
MAP_INPUT_SECTION = re.compile(r"^\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\d+ {9}(\S.*):\(([^()]+)\)\s*$")

# address, load address, size, alignment, then the name
MAP_OUTPUT_SECTION = re.compile(r"^\s*([0-9a-f]+)\s+([0-9a-f]+)\s+([0-9a-f]+)\s+\d+ (\S+)\s*$")

# offset, type, symbol value and name, addend
RELOCATION_LINE = re.compile(r"^([0-9a-f]+)\s+[0-9a-f]+\s+(R_\w+)\s+([0-9a-f]+)\s+(.*?)\s*([+-])\s*([0-9a-f]+)\s*$")

# value, size, type, binding, visibility, section index, name
SYMBOL_LINE = re.compile(r"^\s*\d+:\s+([0-9a-f]+)\s+(\d+)\s+(\w+)\s+\w+\s+\w+\s+(\w+)\s+(\S+)\s*$")


class Piece:
    """a section in the cartridge, or a variable in RAM"""

    def __init__(self, name, address, size, in_ram):
        self.name = name
        self.address = address
        self.size = size
        self.in_ram = in_ram
        self.references = []        # (piece, relocation type)
        self.referrers = []         # (piece, relocation type)
        self.entry_bank = None      # if it's an entry function

    def describe(self):
        return self.name


def fail(message):
    print("assign_banks: " + message, file=sys.stderr)
    sys.exit(1)


def run_readelf(arguments):
    readelf = os.environ.get("READELF", READELF)
    return subprocess.run([readelf] + arguments, capture_output=True, text=True, check=True).stdout


def read_cartridge_pieces(map_path):
    pieces = []
    with open(map_path) as map_file:
        for line in map_file:
            match = MAP_INPUT_SECTION.match(line)
            if not match:
                continue
            address = int(match.group(1), 16)
            size = int(match.group(3), 16)
            section_name = match.group(5)
            # --emit-relocs lists the relocations too
            if size == 0 or address < RAM_END or section_name.startswith(RELOCATION_SECTION_PREFIX):
                continue
            pieces.append(Piece(section_name, address, size, in_ram=False))
    return pieces


def read_starting_values_size(map_path):
    """the RAM variables' starting values, which sit in the common block"""
    size = 0
    with open(map_path) as map_file:
        for line in map_file:
            match = MAP_OUTPUT_SECTION.match(line)
            if not match:
                continue
            address = int(match.group(1), 16)
            load_address = int(match.group(2), 16)
            if address < RAM_END and load_address >= RAM_END:
                size += int(match.group(3), 16)
    return size


def read_ram_pieces(elf_path):
    pieces = []
    for line in run_readelf(["--symbols", "--wide", elf_path]).splitlines():
        match = SYMBOL_LINE.match(line)
        if not match:
            continue
        address = int(match.group(1), 16)
        size = int(match.group(2))
        symbol_type = match.group(3)
        section_index = match.group(4)
        name = match.group(5)
        if symbol_type == "OBJECT" and size > 0 and address < RAM_END and section_index != "ABS":
            pieces.append(Piece(name, address, size, in_ram=True))
    return pieces


class PieceFinder:
    """finds the piece an address is in"""

    def __init__(self, pieces):
        self.pieces = sorted(pieces, key=lambda piece: piece.address)
        self.starts = [piece.address for piece in self.pieces]

    def find(self, address):
        index = bisect.bisect_right(self.starts, address) - 1
        if index < 0:
            return None
        piece = self.pieces[index]
        if address < piece.address + piece.size:
            return piece
        return None


def read_references(elf_path, finder):
    for line in run_readelf(["--relocations", "--wide", elf_path]).splitlines():
        match = RELOCATION_LINE.match(line)
        if not match:
            continue
        offset = int(match.group(1), 16)
        relocation_type = match.group(2)
        symbol_value = int(match.group(3), 16)
        addend = int(match.group(6), 16)
        if match.group(5) == "-":
            addend = -addend

        referring = finder.find(offset)
        referred = finder.find(symbol_value + addend)
        if referring is None or referred is None or referring is referred:
            continue
        referring.references.append((referred, relocation_type))
        referred.referrers.append((referring, relocation_type))


def load_program(elf_path, map_path):
    cartridge_pieces = read_cartridge_pieces(map_path)
    ram_pieces = read_ram_pieces(elf_path)
    read_references(elf_path, PieceFinder(cartridge_pieces + ram_pieces))

    for piece in cartridge_pieces:
        match = ENTRY_SECTION.match(piece.name)
        if match:
            piece.entry_bank = int(match.group(1))
    return cartridge_pieces


def reach(start_pieces, stop):
    """everything reachable from start_pieces, not going into pieces where stop is true"""
    reached = set()
    waiting = [piece for piece in start_pieces]
    while waiting:
        piece = waiting.pop()
        if piece in reached:
            continue
        reached.add(piece)
        for referred, _ in piece.references:
            if referred not in reached and not stop(referred):
                waiting.append(referred)
    return reached


def assign(cartridge_pieces, bank_count):
    """each piece's bank, or COMMON"""
    name_counts = collections.Counter(piece.name for piece in cartridge_pieces)

    def placeable(piece):
        return (PLACEABLE_SECTION.match(piece.name) is not None and COMMON_SECTION.match(piece.name) is None
                and name_counts[piece.name] == 1)

    entries = [piece for piece in cartridge_pieces if piece.entry_bank is not None]
    for entry in entries:
        if entry.entry_bank >= bank_count:
            fail("%s is an entry function of bank %d, but there are only %d banks" % (entry.name, entry.entry_bank, bank_count))
        if not placeable(entry):
            fail("%s is in more than one section of that name" % entry.name)

    # main, the .common. sections, and anything the linker can't place by name
    common_roots = [piece for piece in cartridge_pieces if not placeable(piece)]
    common_reached = reach(common_roots, lambda piece: piece.entry_bank is not None)

    reached_by_bank = {}
    for bank in range(bank_count):
        bank_entries = [entry for entry in entries if entry.entry_bank == bank]
        reached_by_bank[bank] = reach(bank_entries, lambda piece, bank=bank: (piece.entry_bank is not None and piece.entry_bank != bank) or piece in common_reached)

    locations = {}
    for piece in cartridge_pieces:
        banks = [bank for bank in range(bank_count) if piece in reached_by_bank[bank]]
        if piece in common_reached or len(banks) != 1:
            locations[piece] = COMMON
        else:
            locations[piece] = banks[0]
    return locations


def split_bank(pieces, upper_part_length):
    """largest first, lower part if it fits. None if they don't fit at all"""
    lower_part = []
    upper_part = []
    lower_free = BANK_LOWER_PART_LENGTH
    upper_free = upper_part_length
    for piece in sorted(pieces, key=lambda piece: (-piece.size, piece.name)):
        if piece.size <= lower_free:
            lower_part.append(piece)
            lower_free -= piece.size
        elif piece.size <= upper_free:
            upper_part.append(piece)
            upper_free -= piece.size
        else:
            return None
    return lower_part, upper_part


def write_part(sections_file, section_name, region_name, pieces):
    sections_file.write(".%s : {\n" % section_name)
    for name in sorted(piece.name for piece in pieces):
        sections_file.write("  *(%s)\n" % name)
    sections_file.write("} >%s\n" % region_name)


def write_layout(cartridge_pieces, locations, bank_count, starting_values_size, output_folder):
    common_size = sum(piece.size for piece in cartridge_pieces if locations[piece] == COMMON) + starting_values_size
    common_start = (CARTRIDGE_TRAILER_START - common_size) & ~(PAGE_SIZE - 1)
    upper_part_length = common_start - BANK_UPPER_PART_START
    bank_length = BANK_LOWER_PART_LENGTH + upper_part_length

    bank_pieces = [[piece for piece in cartridge_pieces if locations[piece] == bank] for bank in range(bank_count)]
    bank_sizes = [sum(piece.size for piece in pieces) for pieces in bank_pieces]

    print("assign_banks: common block %d bytes, at $%04X-$%04X in every bank" % (common_size, common_start, CARTRIDGE_TRAILER_START - 1))
    for bank in range(bank_count):
        print("assign_banks: bank %d: %5d bytes, %5d free" % (bank, bank_sizes[bank], bank_length - bank_sizes[bank]))

    bank_parts = []
    for bank in range(bank_count):
        parts = split_bank(bank_pieces[bank], upper_part_length)
        if parts is None:
            fail("bank %d's %d bytes don't fit round $%04X and before the common block" % (bank, bank_sizes[bank], RIGHT_CARTRIDGE_MARKER))
        bank_parts.append(parts)

    os.makedirs(output_folder, exist_ok=True)
    with open(os.path.join(output_folder, "bank_layout.ld"), "w") as layout_file:
        layout_file.write("/* Made by tools/assign_banks.py: where the common block starts in every bank. */\n")
        layout_file.write("__common_origin = 0x%04x;\n" % common_start)
        layout_file.write("__common_length = 0x%04x - __common_origin;\n" % CARTRIDGE_TRAILER_START)
        layout_file.write("__bank_lower_length = 0x%04x;\n" % BANK_LOWER_PART_LENGTH)
        layout_file.write("__bank_upper_length = __common_origin - 0x%04x;\n" % BANK_UPPER_PART_START)

    with open(os.path.join(output_folder, "bank_sections.ld"), "w") as sections_file:
        sections_file.write("/* Made by tools/assign_banks.py: the code and data each bank holds. */\n")
        for bank in range(bank_count):
            lower_part, upper_part = bank_parts[bank]
            write_part(sections_file, "bank%d_lower" % bank, "bank%d_lower" % bank, lower_part)
            write_part(sections_file, "bank%d_upper" % bank, "bank%d_upper" % bank, upper_part)


def location_of(piece):
    if piece.address >= BANK_ADDRESS_BASE:
        return (piece.address - BANK_ADDRESS_BASE) // BANK_ADDRESS_STEP
    return COMMON


def describe_location(location):
    return "the common block" if location == COMMON else "bank %d" % location


def check(cartridge_pieces):
    problems = []

    def reaches_entry_rightly(referring_location, referred, relocation_type):
        if referred.entry_bank is None:
            return False
        if referring_location == COMMON:
            return True
        return relocation_type in ADDRESS_BYTE_RELOCATIONS

    ram_pieces = set()
    for piece in cartridge_pieces:
        location = location_of(piece)
        if location != COMMON and piece.entry_bank is not None and piece.entry_bank != location:
            problems.append("%s is an entry function of bank %d, but is in bank %d" % (piece.name, piece.entry_bank, location))
        if location != COMMON and COMMON_SECTION.match(piece.name):
            problems.append("%s must be in the common block, but is in bank %d" % (piece.name, location))
        for referred, relocation_type in piece.references:
            if referred.in_ram:
                ram_pieces.add(referred)
                continue
            referred_location = location_of(referred)
            if referred_location == COMMON or referred_location == location:
                continue
            if not reaches_entry_rightly(location, referred, relocation_type):
                problems.append("%s (in %s) refers to %s (in %s)" % (piece.name, describe_location(location), referred.name, describe_location(referred_location)))

    # a variable that starts out pointing into a bank can only be read by that bank
    for variable in ram_pieces:
        pointed_banks = set(location_of(referred) for referred, _ in variable.references if not referred.in_ram) - {COMMON}
        if not pointed_banks:
            continue
        reader_locations = set(location_of(referring) for referring, _ in variable.referrers if not referring.in_ram)
        if len(pointed_banks) > 1 or reader_locations - pointed_banks:
            problems.append("%s points into %s, but is read in %s" % (variable.name,
                                                                       ", ".join(describe_location(bank) for bank in sorted(pointed_banks)),
                                                                       ", ".join(describe_location(location) for location in sorted(reader_locations, key=str))))

    if problems:
        fail("the banked program refers across banks:\n    " + "\n    ".join(sorted(problems)))
    print("assign_banks: no code or data refers across banks")


def main():
    if len(sys.argv) == 6 and sys.argv[1] == "layout":
        elf_path, map_path, bank_count, output_folder = sys.argv[2:]
        cartridge_pieces = load_program(elf_path, map_path)
        locations = assign(cartridge_pieces, int(bank_count))
        write_layout(cartridge_pieces, locations, int(bank_count), read_starting_values_size(map_path), output_folder)
    elif len(sys.argv) == 4 and sys.argv[1] == "check":
        elf_path, map_path = sys.argv[2:]
        check(load_program(elf_path, map_path))
    else:
        fail("usage: assign_banks.py layout <elf> <map> <bank count> <output folder>\n"
             "       assign_banks.py check <elf> <map>")


if __name__ == "__main__":
    main()
