"""Makes the 7800's graphics and room data from DLExporter's -atari7800 files.

Usage:  python make_atari7800_data.py <generated folder>

Reads screens.bin, chamber_screens.bin, sprites.bin and terrain_tiles.c from generated/temp, and
resources.c, and writes:
  character_sets.c   the chambers' characters, and the title and get ready screens'
  sprite_graphics.c  the sprites, with a page for each row, and the zones drawn as graphics
  room_data.c        each room's display lists and collision tile map, and the terrain tiles
  graphics.h         where everything is

A 320C byte is four pixels. Bits 7 to 4 light them, bits 3-2 are the left two's palette and bits
1-0 the right two's. The palettes are blue, orange and white.
"""

import os
import re
import sys

SCREEN_WIDTH_IN_BYTES = 32
SCREEN_HEIGHT = 192
SCREEN_SIZE = SCREEN_WIDTH_IN_BYTES * SCREEN_HEIGHT
TILE_HEIGHT = 8
ZONE_COUNT = SCREEN_HEIGHT // TILE_HEIGHT
CHARACTERS_PER_ZONE = 64
PAGE_SIZE = 256
CHARACTER_SET_SIZE = TILE_HEIGHT * PAGE_SIZE
CHAMBER_CHARACTER_SET_ADDRESS = 0xC000
TITLE_CHARACTER_SET_ADDRESS = 0xC800

CHAMBER_COUNT = 10
TITLE_SCREEN = 10
GET_READY_PLAYER_ONE_SCREEN = 11
GET_READY_PLAYER_TWO_SCREEN = 12
SCREEN_COUNT = 13

FONT_CHARACTER_COUNT = 39
FONT_CHARACTER_HEIGHT = 7
DIGIT_COUNT = 10
CHARACTERS_PER_DIGIT = 2
BLANK_CHARACTER = 0
WIPE_BORDER_CHARACTER = 255
FIRST_DIGIT_CHARACTER = WIPE_BORDER_CHARACTER - DIGIT_COUNT * CHARACTERS_PER_DIGIT

SPRITE_GRAPHICS_ADDRESS = 0xE000
SPRITE_PAGE_COUNT = 16
SPRITE_GRAPHICS_SIZE = SPRITE_PAGE_COUNT * PAGE_SIZE

ROOM_NAMES = ["chamber%d" % number for number in range(CHAMBER_COUNT)] + ["titleScreen"]

ROOMS_ADDRESS = 0x8000
ROOMS_SIZE = 0x4000

# the background's display list entries. the second byte is write mode 1 (for 320C), five byte
# entry, then characters, or graphics read straight from the address
CHARACTER_ENTRY_MODE = 0xE0
GRAPHICS_ENTRY_MODE = 0xC0
ENTRY_WIDTH_MASK = 0x1F
MAXIMUM_ENTRY_WIDTH = 32
HORIZONTAL_OFFSET = 16
HORIZONTAL_UNITS_PER_CHARACTER = 2
# an entry takes MARIA as long as about two characters, so a gap of one isn't worth skipping
LARGEST_GAP_SHOWN = 1
MAXIMUM_RUNS_PER_ZONE = 4 # so the sprites have room

# about how long MARIA takes on a line, in its cycles. a sprite is a four byte entry
FIVE_BYTE_ENTRY_CYCLES = 12
SPRITE_ENTRY_CYCLES = 8
CHARACTER_CYCLES = 6
GRAPHICS_BYTE_CYCLES = 3
SPRITE_WIDTH_IN_BYTES = 4
# when a line runs over, MARIA stops partway through and the last sprite loses its right side.
# chamber 3's top corridor, both doors and the player came to 426 by this count and the player
# was cut. with one door, 406 was fine.
LINE_CYCLES = 410

# colours
BLACK = 0
BLUE = 1
ORANGE = 2
WHITE = 3
PAIR_COLOURS = {0b00: BLACK, 0b01: BLUE, 0b10: ORANGE, 0b11: WHITE}

# 320C palettes
PALETTE_OF_COLOUR = {BLUE: 0, ORANGE: 1, WHITE: 2}
PIXELS_PER_320C_BYTE = 4
PIXEL_BITS_SHIFT = 4
LEFT_PAIR_PALETTE_SHIFT = 2
RIGHT_PAIR_PALETTE_SHIFT = 0

# the wipe transition's border: a dotted white line
WIPE_BORDER_LIT = 0x80 | (PALETTE_OF_COLOUR[WHITE] << LEFT_PAIR_PALETTE_SHIFT)
WIPE_BORDER_ROWS = [WIPE_BORDER_LIT, 0, WIPE_BORDER_LIT, 0, WIPE_BORDER_LIT, 0, WIPE_BORDER_LIT, 0]


def fail(message):
    print("make_atari7800_data: " + message, file=sys.stderr)
    sys.exit(1)


def read_file(path):
    with open(path, "rb") as file:
        return file.read()


def crt_colours(row):
    """A row of CoCo bytes as pixel colours. Does the same as DLExporter's
    convert1bppImageTo8bppCrtEffectImage."""
    width = len(row) * 8
    pixels = []
    for byte in row:
        for shift in (6, 4, 2, 0):
            colour = PAIR_COLOURS[(byte >> shift) & 0b11]
            pixels += [colour, colour]

    for x in range(0, width, 2):
        left = pixels[x]
        right = pixels[x + 1]
        if right == BLUE and x < width - 2:
            if pixels[x + 2] in (ORANGE, WHITE):
                right = WHITE
                left = BLACK
        elif left == ORANGE and x >= 2:
            if pixels[x - 1] in (BLUE, WHITE):
                left = WHITE
                right = BLACK
        pixels[x] = left
        pixels[x + 1] = right
    return pixels


def encode_320c(pixels):
    """Pixel colours as 320C bytes, four pixels each."""
    result = bytearray()
    for start in range(0, len(pixels), PIXELS_PER_320C_BYTE):
        four_pixels = pixels[start: start + PIXELS_PER_320C_BYTE]
        lit_bits = 0
        for index, colour in enumerate(four_pixels):
            if colour != BLACK:
                lit_bits |= 0x8 >> index
        palettes = 0
        for pair, shift in ((0, LEFT_PAIR_PALETTE_SHIFT), (1, RIGHT_PAIR_PALETTE_SHIFT)):
            colours = set(colour for colour in four_pixels[pair * 2: pair * 2 + 2] if colour != BLACK)
            if len(colours) > 1:
                fail("two colours in one 320C pixel pair")
            if colours:
                palettes |= PALETTE_OF_COLOUR[colours.pop()] << shift
        result.append((lit_bits << PIXEL_BITS_SHIFT) | palettes)
    return bytes(result)


def image_320c(data, width_in_bytes):
    """A CoCo image in 320C. It's twice as many bytes wide."""
    result = bytearray()
    for row_start in range(0, len(data), width_in_bytes):
        result += encode_320c(crt_colours(data[row_start: row_start + width_in_bytes]))
    return bytes(result)


class CharacterSet:
    """Up to 256 characters, one byte wide. The blank one is first. The score and timer's digits
    and the wipe's border are last."""

    def __init__(self, name, digit_tiles, wipe_border_tile):
        self.name = name
        self.tiles = [bytes(TILE_HEIGHT)]
        self.index_of_tile = {bytes(TILE_HEIGHT): BLANK_CHARACTER}
        self.digit_tiles = digit_tiles
        self.wipe_border_tile = wipe_border_tile

    def index(self, tile):
        if tile not in self.index_of_tile:
            if len(self.tiles) >= FIRST_DIGIT_CHARACTER:
                fail("the %s screens need more than %d characters" % (self.name, FIRST_DIGIT_CHARACTER))
            self.index_of_tile[tile] = len(self.tiles)
            self.tiles.append(tile)
        return self.index_of_tile[tile]

    def zone_rows(self, screen):
        """A screen as 24 rows of 64 characters."""
        lines = [encode_320c(crt_colours(screen[line * SCREEN_WIDTH_IN_BYTES: (line + 1) * SCREEN_WIDTH_IN_BYTES]))
                 for line in range(SCREEN_HEIGHT)]
        rows = []
        for zone in range(ZONE_COUNT):
            rows.append([self.index(bytes(lines[zone * TILE_HEIGHT + row][column] for row in range(TILE_HEIGHT)))
                         for column in range(CHARACTERS_PER_ZONE)])
        return rows

    def layout(self):
        """The set as MARIA reads it: a page for each row, the top row last."""
        all_tiles = self.tiles + [bytes(TILE_HEIGHT)] * (FIRST_DIGIT_CHARACTER - len(self.tiles))
        all_tiles += self.digit_tiles + [self.wipe_border_tile]
        data = bytearray(CHARACTER_SET_SIZE)
        for character, tile in enumerate(all_tiles):
            for row in range(TILE_HEIGHT):
                data[(TILE_HEIGHT - 1 - row) * PAGE_SIZE + character] = tile[row]
        return data


def zone_runs(row):
    """The zone's runs of characters, as (start, end) columns, without the blank gaps."""
    runs = []
    column = 0
    while column < CHARACTERS_PER_ZONE:
        if row[column] != BLANK_CHARACTER:
            start = column
            while column < CHARACTERS_PER_ZONE and row[column] != BLANK_CHARACTER:
                column += 1
            runs.append([start, column])
        else:
            column += 1

    # join runs across the smallest gaps, until the gaps left are worth skipping
    while len(runs) > 1:
        gap, index = min((runs[index + 1][0] - runs[index][1], index) for index in range(len(runs) - 1))
        if gap > LARGEST_GAP_SHOWN and len(runs) <= MAXIMUM_RUNS_PER_ZONE:
            break
        runs[index][1] = runs[index + 1][1]
        del runs[index + 1]

    # an entry shows at most 32 characters
    entries = []
    for start, end in runs:
        while end - start > MAXIMUM_ENTRY_WIDTH:
            entries.append((start, start + MAXIMUM_ENTRY_WIDTH))
            start += MAXIMUM_ENTRY_WIDTH
        entries.append((start, end))
    return entries


def overlap_size(contents, data):
    """How many bytes at the end of contents match the start of data."""
    for size in range(min(len(data), len(contents)), 0, -1):
        if contents.endswith(data[:size]):
            return size
    return 0


class RoomArea:
    """The rooms' data at $8000."""

    def __init__(self):
        self.contents = bytearray()

    def place(self, data):
        address = ROOMS_ADDRESS + len(self.contents)
        self.contents += data
        if len(self.contents) > ROOMS_SIZE:
            fail("the rooms need more than %d bytes" % ROOMS_SIZE)
        return address

    def place_shared(self, data):
        """Places data, or finds the same bytes already there."""
        found = self.contents.find(data)
        if found >= 0:
            return ROOMS_ADDRESS + found
        return self.place(data)

    def place_overlapping(self, data):
        """Places data, sharing its start with the end of what's there if they match."""
        overlap = overlap_size(self.contents, data)
        address = ROOMS_ADDRESS + len(self.contents) - overlap
        self.place(data[overlap:])
        return address


# the same as in display_list_layout.h
ZONE_ENTRIES_CONTINUE_AT = 0xFF


def zone_cycles(entries, sprite_count):
    """About how long MARIA takes on a line of the zone."""
    cycles = sprite_count * (SPRITE_ENTRY_CYCLES + SPRITE_WIDTH_IN_BYTES * GRAPHICS_BYTE_CYCLES)
    for start, end, as_graphics in entries:
        cycles += FIVE_BYTE_ENTRY_CYCLES + (end - start) * (GRAPHICS_BYTE_CYCLES if as_graphics else CHARACTER_CYCLES)
    return cycles


def fit_in_line_time(runs, sprite_count):
    """The zone's entries as [start, end, as graphics]. MARIA reads graphics twice as fast as
    characters, so the widest runs become graphics until the zone fits in a line."""
    entries = [[start, end, False] for start, end in runs]
    while zone_cycles(entries, sprite_count) > LINE_CYCLES:
        characters = [entry for entry in entries if not entry[2]]
        if not characters:
            fail("a zone takes MARIA too long, even as graphics")
        max(characters, key=lambda entry: entry[1] - entry[0])[2] = True
    return entries


def zone_blocks(rooms, character_set, screen, sprites=None, zone_sprite_counts=None):
    """Places a screen's characters. Returns each zone's byte count and entries. With the
    sprite counts, a zone MARIA would take too long on gets some of its entries as graphics."""
    blocks = []
    for zone, row in enumerate(character_set.zone_rows(screen)):
        runs = zone_runs(row)
        if zone_sprite_counts:
            entries = fit_in_line_time(runs, zone_sprite_counts[zone])
        else:
            entries = [[start, end, False] for start, end in runs]

        entry_data = bytearray()
        for start, end, as_graphics in entries:
            if as_graphics:
                lines = [bytes(character_set.tiles[row[column]][line] for column in range(start, end))
                         for line in range(TILE_HEIGHT)]
                address = sprites.add_zone_graphics(lines)
                mode = GRAPHICS_ENTRY_MODE
            else:
                address = rooms.place_shared(bytes(row[start:end]))
                mode = CHARACTER_ENTRY_MODE
            entry_data += bytes([address & 0xFF,
                                 mode,
                                 address >> 8,
                                 (-(end - start)) & ENTRY_WIDTH_MASK,
                                 HORIZONTAL_OFFSET + start * HORIZONTAL_UNITS_PER_CHARACTER])
        if len(entry_data) >= ZONE_ENTRIES_CONTINUE_AT:
            fail("a zone has too many entries")
        blocks.append(bytes([len(entry_data)]) + bytes(entry_data))
    return blocks


def place_display_lists(rooms, character_set, screen):
    """Places a screen's characters and display list entries. Returns the entries' address."""
    return rooms.place(b"".join(zone_blocks(rooms, character_set, screen)))


def place_display_list_pair(rooms, character_set, screen_one, screen_two, sprites=None, zone_sprite_counts=None):
    """Places two screens' display list entries. The second carries on in the first's once the
    rest of their zones are the same. Returns both addresses."""
    blocks_one = zone_blocks(rooms, character_set, screen_one, sprites, zone_sprite_counts)
    blocks_two = zone_blocks(rooms, character_set, screen_two, sprites, zone_sprite_counts)
    address_one = rooms.place(b"".join(blocks_one))
    shared_from = len(blocks_one)
    while shared_from > 0 and blocks_one[shared_from - 1] == blocks_two[shared_from - 1]:
        shared_from -= 1
    if shared_from == 0:
        return address_one, address_one
    continue_at = address_one + sum(len(block) for block in blocks_one[:shared_from])
    own = b"".join(blocks_two[:shared_from])
    if shared_from < len(blocks_two):
        own += bytes([ZONE_ENTRIES_CONTINUE_AT, continue_at & 0xFF, continue_at >> 8])
    return address_one, rooms.place(own)


class SpriteGraphics:
    """The 16 sprite pages, one for each row, the top row last. The frames are side by side."""

    def __init__(self):
        self.data = bytearray(SPRITE_GRAPHICS_SIZE)
        self.next_column = 0
        self.definitions = []
        # zone graphics go in the columns the sprites leave free, in the top eight pages or the
        # bottom eight
        self.zone_graphics_columns = None
        self.zone_graphics_addresses = {}
        self.zone_graphics_bytes = 0

    def rows(self, name):
        for definition_name, first_column, width_in_bytes, rows in self.definitions:
            if definition_name == name:
                return rows
        fail("there's no %s sprite" % name)

    def add_zone_graphics(self, lines):
        """Places a zone's eight lines of graphics. Returns the address for its entry."""
        key = b"".join(lines)
        if key in self.zone_graphics_addresses:
            return self.zone_graphics_addresses[key]

        if self.zone_graphics_columns is None:
            self.zone_graphics_columns = [self.next_column] * (SPRITE_PAGE_COUNT // TILE_HEIGHT)
        width = len(lines[0])
        for band, column in enumerate(self.zone_graphics_columns):
            if column + width <= PAGE_SIZE:
                break
        else:
            fail("the zones drawn as graphics don't fit in the sprite pages")
        self.zone_graphics_columns[band] += width
        self.zone_graphics_bytes += width

        for line, line_data in enumerate(lines):
            page = SPRITE_PAGE_COUNT - 1 - (band * TILE_HEIGHT + line)
            self.data[page * PAGE_SIZE + column: page * PAGE_SIZE + column + width] = line_data

        # MARIA reads a zone's bottom line from the entry's page
        bottom_page = SPRITE_PAGE_COUNT - 1 - (band * TILE_HEIGHT + TILE_HEIGHT - 1)
        address = SPRITE_GRAPHICS_ADDRESS + bottom_page * PAGE_SIZE + column
        self.zone_graphics_addresses[key] = address
        return address

    def add_frames(self, name, frames, width_in_bytes, rows):
        first_column = self.next_column
        for frame in frames:
            if self.next_column + width_in_bytes > PAGE_SIZE:
                fail("the sprite frames don't fit in a page")
            for row in range(rows):
                page = SPRITE_PAGE_COUNT - 1 - row
                for byte_index in range(width_in_bytes):
                    self.data[page * PAGE_SIZE + self.next_column + byte_index] = frame[row * width_in_bytes + byte_index]
            self.next_column += width_in_bytes
        self.definitions.append((name, first_column, width_in_bytes, rows))


def split_frames(data, offset, frame_count, width_in_bytes, rows):
    frame_size = width_in_bytes * rows
    frames = [data[offset + frame * frame_size: offset + (frame + 1) * frame_size] for frame in range(frame_count)]
    return frames, offset + frame_count * frame_size


def frames_320c(frames, width_in_bytes):
    return [image_320c(frame, width_in_bytes) for frame in frames]


def make_sprites(sprite_data):
    """The sprite graphics, and the digits' characters for the score and timer."""
    sprites = SpriteGraphics()
    offset = 0

    player_frames, offset = split_frames(sprite_data, offset, 10, 2, 16)
    regeneration_frames, offset = split_frames(sprite_data, offset, 8, 2, 16)
    splat_frames, offset = split_frames(sprite_data, offset, 1, 3, 9)
    ball_frames, offset = split_frames(sprite_data, offset, 2, 2, 8)
    bird_frames, offset = split_frames(sprite_data, offset, 2, 2, 6)
    pickup_frames, offset = split_frames(sprite_data, offset, 3, 2, 10)
    door_frames, offset = split_frames(sprite_data, offset, 1, 2, 16)
    drop_frames, offset = split_frames(sprite_data, offset, 1, 2, 6)
    font_data = sprite_data[offset: offset + FONT_CHARACTER_COUNT * FONT_CHARACTER_HEIGHT]
    offset += FONT_CHARACTER_COUNT * FONT_CHARACTER_HEIGHT
    if offset != len(sprite_data):
        fail("sprites.bin is not the size the exporter writes")

    # in 320C every sprite is twice as many bytes wide
    player_frames = frames_320c(player_frames, 2)
    regeneration_frames = frames_320c(regeneration_frames, 2)
    splat_frames = frames_320c(splat_frames, 3)
    ball_frames = frames_320c(ball_frames, 2)
    bird_frames = frames_320c(bird_frames, 2)
    pickup_frames = frames_320c(pickup_frames, 2)
    door_frames = frames_320c(door_frames, 2)
    drop_frames = frames_320c(drop_frames, 2)

    # the splat's second frame doesn't have the top five rows
    splat_second_frame = bytes(6 * 5) + splat_frames[0][6 * 5:]

    # the lives icons are the top seven rows of the player's frames
    icon_rows = 7
    player_icon_frames = [frame[:4 * icon_rows] for frame in player_frames]
    regeneration_icon_frames = [frame[:4 * icon_rows] for frame in regeneration_frames]

    sprites.add_frames("PLAYER", player_frames, 4, 16)
    sprites.add_frames("PLAYER_REGENERATION", regeneration_frames, 4, 16)
    sprites.add_frames("PLAYER_SPLAT", [splat_frames[0], splat_second_frame], 6, 9)
    sprites.add_frames("PLAYER_ICON", player_icon_frames, 4, icon_rows)
    sprites.add_frames("PLAYER_REGENERATION_ICON", regeneration_icon_frames, 4, icon_rows)
    sprites.add_frames("BALL", ball_frames, 4, 8)
    sprites.add_frames("BIRD", bird_frames, 4, 6)
    sprites.add_frames("PICKUP", pickup_frames, 4, 10)
    sprites.add_frames("DOOR", door_frames, 4, 16)
    sprites.add_frames("DROP", drop_frames, 4, 6)
    # the title screen's cursor, eight CoCo pixels wide
    sprites.add_frames("CURSOR", [encode_320c([WHITE] * 8)], 2, 1)

    # digit sprites for the title screen's scores, with a blank one for a space
    digit_glyphs = [image_320c(font_data[digit * FONT_CHARACTER_HEIGHT: (digit + 1) * FONT_CHARACTER_HEIGHT], 1)
                    for digit in range(DIGIT_COUNT)]
    sprites.add_frames("DIGIT", digit_glyphs + [bytes(2 * FONT_CHARACTER_HEIGHT)], 2, FONT_CHARACTER_HEIGHT)

    # digit characters for the chambers' score and timer
    digit_tiles = []
    blank_rows = bytes(TILE_HEIGHT - FONT_CHARACTER_HEIGHT)
    for glyph in digit_glyphs:
        digit_tiles.append(bytes(glyph[row * 2] for row in range(FONT_CHARACTER_HEIGHT)) + blank_rows)
        digit_tiles.append(bytes(glyph[row * 2 + 1] for row in range(FONT_CHARACTER_HEIGHT)) + blank_rows)

    return sprites, digit_tiles


def byte_lines(data, bytes_per_line=32):
    lines = []
    for start in range(0, len(data), bytes_per_line):
        lines.append("    " + "".join("%d," % value for value in data[start: start + bytes_per_line]))
    return "\n".join(lines)


GENERATED_NOTICE = "// Generated by tools/make_atari7800_data.py from the Downland rom. Do not edit.\n\n"


def write_text(path, text):
    with open(path, "w", newline="\n") as file:
        file.write(text)


def write_character_sets(folder, chamber_set, title_set):
    text = GENERATED_NOTICE + '#include "base_types.h"\n\n'
    text += "// the chambers' characters ($C000), then the title and get ready screens' ($C800)\n"
    text += '__attribute__((section(".character_sets"), used))\n'
    text += "const dl_u8 characterSets[%d] =\n{\n" % (2 * CHARACTER_SET_SIZE)
    text += byte_lines(chamber_set.layout() + title_set.layout()) + "\n};\n"
    write_text(os.path.join(folder, "character_sets.c"), text)


def write_sprite_graphics(folder, sprites):
    text = GENERATED_NOTICE + '#include "base_types.h"\n\n'
    text += '__attribute__((section(".sprite_graphics"), used))\n'
    text += "const dl_u8 spriteGraphics[%d] =\n{\n" % SPRITE_GRAPHICS_SIZE
    text += byte_lines(sprites.data) + "\n};\n"
    write_text(os.path.join(folder, "sprite_graphics.c"), text)


def write_graphics_header(folder, sprites, chamber_set, title_set):
    text = GENERATED_NOTICE
    text += "#ifndef GRAPHICS_INCLUDE_H\n#define GRAPHICS_INCLUDE_H\n\n"
    text += "// character sets: the high byte of each set's address, for MARIA's CHARBASE\n"
    text += "#define CHAMBER_CHARACTER_SET_PAGE    0x%02X\n" % (CHAMBER_CHARACTER_SET_ADDRESS >> 8)
    text += "#define TITLE_CHARACTER_SET_PAGE      0x%02X\n" % (TITLE_CHARACTER_SET_ADDRESS >> 8)
    text += "#define BLANK_CHARACTER               %d\n" % BLANK_CHARACTER
    text += "#define WIPE_BORDER_CHARACTER         %d\n" % WIPE_BORDER_CHARACTER
    text += "#define FIRST_DIGIT_CHARACTER         %d\n" % FIRST_DIGIT_CHARACTER
    text += "#define CHARACTERS_PER_DIGIT          %d\n" % CHARACTERS_PER_DIGIT
    text += "// characters used: chambers %d, title and get ready screens %d (of %d before the digits)\n\n" % (
        len(chamber_set.tiles), len(title_set.tiles), FIRST_DIGIT_CHARACTER)
    text += "// sprites: the page holding every frame's top row, and each sprite's first column,\n"
    text += "// width in bytes (four 320C pixels each) and rows. A sprite's frames are side by side.\n"
    text += "#define SPRITE_TOP_ROW_PAGE           0x%02X\n" % ((SPRITE_GRAPHICS_ADDRESS >> 8) + SPRITE_PAGE_COUNT - 1)
    for name, first_column, width_in_bytes, rows in sprites.definitions:
        text += "#define SPRITE_%s_COLUMN %s%d\n" % (name, " " * (26 - len(name)), first_column)
        text += "#define SPRITE_%s_WIDTH %s%d\n" % (name, " " * (27 - len(name)), width_in_bytes)
        text += "#define SPRITE_%s_ROWS %s%d\n" % (name, " " * (28 - len(name)), rows)
    text += "// the digit sprites' frame for a space\n"
    text += "#define SPRITE_DIGIT_BLANK_FRAME      %d\n" % DIGIT_COUNT
    text += "\n#endif\n"
    write_text(os.path.join(folder, "graphics.h"), text)


TILE_MAP_WIDTH = 32
TILE_MAP_HEIGHT = 24
TILE_MAP_SIZE = TILE_MAP_WIDTH * TILE_MAP_HEIGHT
# the tile maps that don't fit at $8000 go here, with how many each takes
OVERFLOW_PLACES = [(".text_tail.tile_maps", 3), (".text.tile_maps", 99)]


def read_terrain_tiles(terrain_tiles_path):
    """Reads terrain_tiles.c. Returns the tile number for each tile's eight bytes, and
    rows[row][tile]."""
    source = read_file(terrain_tiles_path).decode()
    rows = re.findall(r"// row \d+\s*\{([^}]*)\}", source)
    if len(rows) != TILE_HEIGHT:
        fail("terrain_tiles.c doesn't have the %d rows this reads" % TILE_HEIGHT)
    values = [[int(value, 16) for value in re.findall(r"0x[0-9a-fA-F]+", row)] for row in rows]
    tiles = {}
    for tile in range(len(values[0])):
        tiles.setdefault(bytes(values[row][tile] for row in range(TILE_HEIGHT)), tile)
    return tiles, values


def make_tile_map(screen, tiles, allow_text):
    """A screen's terrain tiles. The title screen's text becomes blank. The drops land on it
    with game_8bit's drop fall table, so they don't need it here."""
    blank = tiles[bytes(TILE_HEIGHT)]
    tile_map = bytearray()
    for tile_row in range(TILE_MAP_HEIGHT):
        for column in range(TILE_MAP_WIDTH):
            key = bytes(screen[(tile_row * TILE_HEIGHT + row) * TILE_MAP_WIDTH + column] for row in range(TILE_HEIGHT))
            if key not in tiles and not allow_text:
                fail("a chamber has a block with no terrain tile")
            tile_map.append(tiles.get(key, blank))
    return bytes(tile_map)


PICKUPS_PER_ROOM = 5
DOOR_NOT_DRAWN_X = 0xFF


def read_zone_sprite_counts(resources_path, sprites):
    """For each chamber, the most sprites each zone can have before the moving ones: the doors
    and pickups from DLExporter's resources.c, and the player."""
    source = read_file(resources_path).decode()
    pickup_block = re.search(r"res_roomPickupPositions\[\d+\] =\s*\{(.*?)\};", source, re.S)
    if not pickup_block:
        fail("resources.c has no pickup positions")
    pickups = [(int(y), int(x)) for y, x in re.findall(r"\{\s*(\d+),\s*(\d+)\s*\}", pickup_block.group(1))]

    door_rows = sprites.rows("DOOR")
    pickup_rows = sprites.rows("PICKUP")
    counts = []
    for chamber in range(CHAMBER_COUNT):
        door_block = re.search(r"doorInfo%d_array\[\d+\] =\s*\{(.*?)\};" % chamber, source, re.S)
        if not door_block:
            fail("resources.c has no doors for chamber %d" % chamber)
        doors = [(int(y), int(x)) for y, x in re.findall(r"\{\s*(\d+),\s*(\d+),", door_block.group(1))]

        zone_counts = [1] * ZONE_COUNT # the player
        sprite_spans = [(y, door_rows) for y, x in doors if x != DOOR_NOT_DRAWN_X]
        sprite_spans += [(y, pickup_rows) for y, x in pickups[chamber * PICKUPS_PER_ROOM: (chamber + 1) * PICKUPS_PER_ROOM]]
        for y, rows in sprite_spans:
            for zone in range(y // TILE_HEIGHT, min((y + rows - 1) // TILE_HEIGHT + 1, ZONE_COUNT)):
                zone_counts[zone] += 1
        counts.append(zone_counts)
    return counts


def write_room_data(folder, screens, chamber_screens, chamber_set, title_set, terrain_tiles_path, sprites, zone_sprite_counts):
    rooms = RoomArea()
    backgrounds = []
    tiles, tile_rows = read_terrain_tiles(terrain_tiles_path)

    def address_text(address):
        return "room_contents + 0x%04X" % (address - ROOMS_ADDRESS)

    display_lists = []
    for room, name in enumerate(ROOM_NAMES):
        if room == TITLE_SCREEN:
            # the title screen shows its text the same for either player
            player_one = place_display_lists(rooms, title_set, screens[room])
            player_two = player_one
        else:
            player_one, player_two = place_display_list_pair(rooms, chamber_set, chamber_screens[room * 2], chamber_screens[room * 2 + 1],
                                                             sprites, zone_sprite_counts[room])
        display_lists.append((name, player_one, player_two))
    get_ready_one, get_ready_two = place_display_list_pair(rooms, title_set, screens[GET_READY_PLAYER_ONE_SCREEN], screens[GET_READY_PLAYER_TWO_SCREEN])
    display_bytes = len(rooms.contents)

    # maps placed one after the other share their blank rows
    tile_maps = [make_tile_map(screens[room], tiles, room == TITLE_SCREEN) for room in range(len(ROOM_NAMES))]
    map_names = []
    places = list(OVERFLOW_PLACES)
    packed = {}
    for room, tile_map in enumerate(tile_maps):
        if len(rooms.contents) + TILE_MAP_SIZE <= ROOMS_SIZE:
            map_names.append(address_text(rooms.place_overlapping(tile_map)))
        else:
            section, room_left = places[0]
            places[0] = (section, room_left - 1)
            if places[0][1] == 0:
                places.pop(0)
            contents = packed.setdefault(section, bytearray())
            overlap = overlap_size(contents, tile_map)
            offset = len(contents) - overlap
            contents += tile_map[overlap:]
            map_names.append("%s + 0x%04X" % (section.strip(".").replace(".", "_"), offset))
    overflow = [(section, section.strip(".").replace(".", "_"), bytes(contents)) for section, contents in packed.items()]

    for room, (name, player_one, player_two) in enumerate(display_lists):
        backgrounds.append((name, map_names[room], address_text(player_one), address_text(player_two)))
    # get ready uses the title screen's terrain
    get_ready_background = (map_names[TITLE_SCREEN], address_text(get_ready_one), address_text(get_ready_two))

    text = GENERATED_NOTICE + '#include "base_types.h"\n#include "room_backgrounds.h"\n\n'
    text += "// The rooms' display list entries, characters and collision tile maps, at $8000\n\n"
    text += '__attribute__((section(".rooms")))\n'
    text += "const dl_u8 room_contents[%d] =\n{\n" % len(rooms.contents)
    text += byte_lines(rooms.contents) + "\n};\n\n"
    for section, array_name, tile_map in overflow:
        text += '__attribute__((section("%s.%s")))\n' % (section, array_name)
        text += "const dl_u8 %s[%d] =\n{\n" % (array_name, len(tile_map))
        text += byte_lines(tile_map) + "\n};\n\n"
    text += "const RoomBackground roomBackgrounds[%d] =\n{\n" % len(backgrounds)
    for name, tile_map, player_one, player_two in backgrounds:
        text += "    { %s, %s, %s }, // %s\n" % (tile_map, player_one, player_two, name)
    text += "};\n\n"
    text += "const RoomBackground getReadyBackground = { %s, %s, %s };\n" % get_ready_background

    text += "\n// the terrain tiles, row by row: collisionTileRows[row][tile]\n"
    text += "const dl_u8 collisionTileRows[%d][%d] =\n{\n" % (len(tile_rows), len(tile_rows[0]))
    for row in tile_rows:
        text += "    {\n" + byte_lines(row) + "\n    },\n"
    text += "};\n\n"
    text += "const dl_u8* const collisionTileRowStarts[%d] = { %s };\n" % (
        len(tile_rows), ", ".join("collisionTileRows[%d]" % row for row in range(len(tile_rows))))
    write_text(os.path.join(folder, "room_data.c"), text)

    return display_bytes, len(rooms.contents), [array_name for _, array_name, _ in overflow]


def main():
    if len(sys.argv) != 2:
        fail("usage: make_atari7800_data.py <generated folder>")
    generated_folder = sys.argv[1]
    temp_folder = os.path.join(generated_folder, "temp")
    terrain_tiles_path = os.path.join(temp_folder, "terrain_tiles.c")

    screen_data = read_file(os.path.join(temp_folder, "screens.bin"))
    if len(screen_data) != SCREEN_COUNT * SCREEN_SIZE:
        fail("screens.bin is not the size the exporter writes")
    screens = [screen_data[screen * SCREEN_SIZE: (screen + 1) * SCREEN_SIZE] for screen in range(SCREEN_COUNT)]

    chamber_screen_data = read_file(os.path.join(temp_folder, "chamber_screens.bin"))
    if len(chamber_screen_data) != CHAMBER_COUNT * 2 * SCREEN_SIZE:
        fail("chamber_screens.bin is not the size the exporter writes")
    chamber_screens = [chamber_screen_data[screen * SCREEN_SIZE: (screen + 1) * SCREEN_SIZE] for screen in range(CHAMBER_COUNT * 2)]

    sprites, digit_tiles = make_sprites(read_file(os.path.join(temp_folder, "sprites.bin")))

    wipe_border_tile = bytes(WIPE_BORDER_ROWS)
    chamber_set = CharacterSet("chamber", digit_tiles, wipe_border_tile)
    title_set = CharacterSet("title and get ready", digit_tiles, wipe_border_tile)

    zone_sprite_counts = read_zone_sprite_counts(os.path.join(generated_folder, "resources.c"), sprites)
    display_bytes, room_bytes, tile_maps_elsewhere = write_room_data(generated_folder, screens, chamber_screens, chamber_set, title_set, terrain_tiles_path,
                                                                     sprites, zone_sprite_counts)
    write_character_sets(generated_folder, chamber_set, title_set)
    write_sprite_graphics(generated_folder, sprites)
    write_graphics_header(generated_folder, sprites, chamber_set, title_set)

    print("make_atari7800_data: chamber characters %d, title characters %d, sprite columns %d, zone graphics %d bytes wide"
          % (len(chamber_set.tiles), len(title_set.tiles), sprites.next_column, sprites.zone_graphics_bytes))
    print("make_atari7800_data: display lists and characters %d bytes, all at $8000 %d of %d bytes, tile maps also in %s"
          % (display_bytes, room_bytes, ROOMS_SIZE, ", ".join(tile_maps_elsewhere) or "nothing"))


if __name__ == "__main__":
    main()
