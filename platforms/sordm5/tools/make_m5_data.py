"""Makes the Sord M5 port's graphics and room data from what DLExporter -sordm5 writes.

Usage:  python make_m5_data.py <generated folder>

The M5 has 4 KB of RAM and a 16 KB to 20 KB cartridge, so it can't keep the 6 KB clean background
of each room that the game's terrain collisions read. Instead every room is a 32 x 24 map of 8 x 8
tiles, and one set of tiles serves both the screen and the collisions:

  - A tile is 8 rows of one byte of the clean background, as the game draws it. The collisions
    read those bytes as they are (cleanBackground_read in source/room_map.c).
  - The video chip shows the same tile through the CoCo's colour artifacts: the M5 makes its
    pattern and colour rows at startup through two 256-byte tables, the CoCo CRT rule applied to
    one byte. It makes the tables itself (makeCrtTables in source/main.c) with a shortcut of the
    rule that this script checks against the rule.

Writes into the generated folder:

  graphics.c, graphics.h    the packed tiles and room maps, the font (as the Downland rom has
                            it), the drop's sprite pattern, and the title screen's text that the
                            collisions read on the title and get ready screens. The other
                            sprites are the shared 1-bit ones (see tools/pack_sprites.py).

The tiles and the room maps are packed with a small LZ scheme that the M5 unpacks into RAM
(source/room_map.c). Its control bytes:

  $00-$3F   (control + 1) literal bytes follow
  $40-$7F   (control - $3F) new tiles: the next tile numbers not yet seen, one after another
  $80-$FF   copy (control - $80 + 3) bytes from (next byte + 1) bytes back in what's unpacked

The tiles use only the literals and the copies. A room map is 768 tile numbers, packed as: the first
tile number its LZ stream can call new (a byte), the number of tiles that aren't blank (a word), a
bitmap of which tiles those are (96 bytes, a bit for each, the top bit first), then the LZ stream
of those tiles. The M5 unpacks the stream into the end of the map, then spreads it out over the map
with the bitmap.

The script checks its own work: every map unpacks to what it packed, and the title screen's text
drawn over its background gives the clean backgrounds the exporter drew for the title and get
ready screens.
"""

import os
import re
import sys

SCREEN_WIDTH_IN_BYTES = 32
SCREEN_HEIGHT = 192
SCREEN_SIZE = SCREEN_WIDTH_IN_BYTES * SCREEN_HEIGHT
TILE_HEIGHT = 8
MAP_WIDTH = 32
MAP_HEIGHT = SCREEN_HEIGHT // TILE_HEIGHT
MAP_SIZE = MAP_WIDTH * MAP_HEIGHT

CHAMBER_COUNT = 10
TITLE_SCREEN = 10
GET_READY_SCREEN = 11
SCREEN_COUNT = 13
ROOM_MAP_COUNT = CHAMBER_COUNT + 1     # the chambers, then the title screen (the get ready screen uses it too)

# the video chip's pattern table holds 256 tiles: the background's, then the font, then the
# wipe transition's border
PATTERN_TABLE_TILES = 256
FONT_CHARACTER_COUNT = 39
FONT_CHARACTER_HEIGHT = 7
WIPE_BORDER_TILE_COUNT = 1

# the game draws text bytes with the CRT effect mask (draw_utils.c)
TEXT_MASK = 0x55
TEXT_END = 0xFF

# the LZ scheme
LITERAL_CONTROL = 0x00
NEW_TILES_CONTROL = 0x40
COPY_CONTROL = 0x80
LONGEST_LITERAL_RUN = NEW_TILES_CONTROL - LITERAL_CONTROL
LONGEST_NEW_TILES_RUN = COPY_CONTROL - NEW_TILES_CONTROL
SHORTEST_COPY = 3
LONGEST_COPY = 0xFF - COPY_CONTROL + SHORTEST_COPY
FARTHEST_COPY = 256
BITS_PER_BYTE = 8
MAP_BITMAP_SIZE = 768 // BITS_PER_BYTE

# sprites.bin, as DLExporter writes it
PLAYER_FRAME_COUNT = 10
PLAYER_FRAME_SIZE = 2 * 16
REGENERATION_FRAME_COUNT = 8
SPLAT_SIZE = 3 * 9
BALL_SIZE = 2 * 8 * 2
BIRD_SIZE = 2 * 6 * 2
PICKUP_SIZE = 2 * 10
DOOR_SIZE = 2 * 16
DROP_SIZE = 2 * 6
FONT_SIZE = FONT_CHARACTER_COUNT * FONT_CHARACTER_HEIGHT
SPRITE_PARTS = [
    ("playerSprites", PLAYER_FRAME_SIZE * PLAYER_FRAME_COUNT),
    ("playerRegenerationSprites", PLAYER_FRAME_SIZE * REGENERATION_FRAME_COUNT),
    ("playerSplatSprite", SPLAT_SIZE),
    ("ballSprites", BALL_SIZE),
    ("birdSprites", BIRD_SIZE),
    ("diamondSprite", PICKUP_SIZE),
    ("moneyBagSprite", PICKUP_SIZE),
    ("keySprite", PICKUP_SIZE),
    ("doorSprite", DOOR_SIZE),
    ("dropSprite", DROP_SIZE),
    ("characterFont", FONT_SIZE),
]

# the drop's sprite pattern, made as the shared DLExporter makes it for the video chip: the first
# byte of each of the drop's rows, then blank rows
DROP_ROWS = 6
DROP_PATTERN_SIZE = 8

# the CoCo's colours, from a pair of bits
BLACK = 0
BLUE = 1
ORANGE = 2
WHITE = 3
PAIR_COLOURS = {0b00: BLACK, 0b01: BLUE, 0b10: ORANGE, 0b11: WHITE}

# the M5's colour table bytes: the colour of the lit pixels in the high nibble, transparent
# (the black backdrop) in the low one
TMS_LIGHT_BLUE = 0x5
TMS_LIGHT_RED = 0x9
TMS_WHITE = 0xF
TMS_COLOUR_OF = {BLUE: TMS_LIGHT_BLUE, ORANGE: TMS_LIGHT_RED, WHITE: TMS_WHITE}
FOREGROUND_SHIFT = 4

# the title screen's text, which its clean background has (the drops land on it): the text's
# framebuffer location and its string in resources.c. The same as the exporter draws.
TITLE_SCREEN_TEXT = [
    (0x03c9, "downland"),
    (0x050a, "writtenBy"),
    (0x0647, "michaelAichlmayer"),
    (0x0789, "copyright1983"),
    (0x08c6, "spectralAssociates"),
    (0x0a0a, "licensedTo"),
    (0x0b47, "tandyCorporation"),
    (0x0c86, "allRightsReserved"),
    (0x0f05, "onePlayer"),
    (0x0f11, "twoPlayer"),
    (0x118b, "highScore"),
    (0x1406, "playerOne"),
    (0x1546, "playerTwo"),
]
# the game uses player one's get ready screen for both players
GET_READY_SCREEN_TEXT = [
    (0x0b66, "getReadyPlayerOne"),
]

GENERATED_NOTE = "// Generated by tools/make_m5_data.py from the Downland rom. Do not edit."


def fail(message):
    print("make_m5_data: " + message, file=sys.stderr)
    sys.exit(1)


def read_file(path):
    with open(path, "rb") as file:
        return file.read()


# --- the CRT rule ---------------------------------------------------------------------------

def crt_byte_colours(value):
    """The colours of a byte's 8 pixels on the CoCo, as the other ports' CRT rule makes them,
    with the pixels beyond the byte taken as black."""
    pixels = []
    for pair_loop in range(4):
        colour = PAIR_COLOURS[(value >> (6 - pair_loop * 2)) & 0b11]
        pixels += [colour, colour]

    for pixel_loop in range(0, 8, 2):
        left_pixel = pixels[pixel_loop]
        right_pixel = pixels[pixel_loop + 1]
        if right_pixel == BLUE and pixel_loop < 6:
            if pixels[pixel_loop + 2] in (ORANGE, WHITE):
                right_pixel = WHITE
                left_pixel = BLACK
        elif left_pixel == ORANGE and pixel_loop >= 2:
            if pixels[pixel_loop - 1] in (BLUE, WHITE):
                left_pixel = WHITE
                right_pixel = BLACK
        pixels[pixel_loop] = left_pixel
        pixels[pixel_loop + 1] = right_pixel
    return pixels


def crt_pattern(value):
    """The video chip's pattern byte for a CoCo byte: a bit for each pixel that isn't black."""
    pattern = 0
    for colour in crt_byte_colours(value):
        pattern = (pattern << 1) | (1 if colour != BLACK else 0)
    return pattern


def crt_colour(value):
    """The video chip's colour byte for a CoCo byte: the colour most of its lit pixels have."""
    counts = {BLUE: 0, ORANGE: 0, WHITE: 0}
    for colour in crt_byte_colours(value):
        if colour != BLACK:
            counts[colour] += 1
    if not any(counts.values()):
        return TMS_LIGHT_BLUE << FOREGROUND_SHIFT
    commonest = max((BLUE, WHITE, ORANGE), key=lambda colour: counts[colour])
    return TMS_COLOUR_OF[commonest] << FOREGROUND_SHIFT


def crt_shortcut(value):
    """The pattern and colour bytes for a CoCo byte the way makeCrtTables in source/main.c makes
    them. A pair of bits lights both its pixels in its colour, except that a blue pair before a
    pair whose left bit is set lights only its right pixel, white, and an orange pair after a pair
    whose right bit is set lights only its left pixel, white."""
    remaining = value
    previous_pair = 0b00
    pattern = 0
    counts = {BLACK: 0, BLUE: 0, ORANGE: 0, WHITE: 0}
    for _ in range(4):
        pair = remaining >> 6
        remaining = (remaining << 2) & 0xFF
        pattern = (pattern << 2) & 0xFF
        if pair == 0b01 and remaining & 0x80:
            pattern |= 0b01
            counts[WHITE] += 1
        elif pair == 0b10 and previous_pair & 0b01:
            pattern |= 0b10
            counts[WHITE] += 1
        elif pair:
            pattern |= 0b11
            counts[PAIR_COLOURS[pair]] += 2
        previous_pair = pair
    commonest = BLUE
    if counts[WHITE] > counts[commonest]:
        commonest = WHITE
    if counts[ORANGE] > counts[commonest]:
        commonest = ORANGE
    return pattern, TMS_COLOUR_OF[commonest] << FOREGROUND_SHIFT


# --- tiles and maps -------------------------------------------------------------------------

def screen_tiles(screen):
    """A screen's 768 tiles, row by row: each is 8 rows of one byte."""
    tiles = []
    for tile_row in range(MAP_HEIGHT):
        for tile_column in range(MAP_WIDTH):
            tiles.append(bytes(screen[(tile_row * TILE_HEIGHT + row_loop) * SCREEN_WIDTH_IN_BYTES + tile_column]
                               for row_loop in range(TILE_HEIGHT)))
    return tiles


def pack(values, first_new_tile=None):
    """Packs bytes with the LZ scheme, greedily: at each point the longest copy, unless a longer run
    of new tiles is there. Without first_new_tile it makes no runs of new tiles."""
    packed = bytearray()
    literals = []
    next_new_tile = first_new_tile

    def flush_literals():
        while literals:
            chunk = literals[:LONGEST_LITERAL_RUN]
            del literals[:LONGEST_LITERAL_RUN]
            packed.append(LITERAL_CONTROL + len(chunk) - 1)
            packed.extend(chunk)

    position = 0
    while position < len(values):
        new_tiles = 0
        if next_new_tile is not None:
            while (position + new_tiles < len(values) and new_tiles < LONGEST_NEW_TILES_RUN
                   and values[position + new_tiles] == next_new_tile + new_tiles):
                new_tiles += 1
        best_length = 0
        best_distance = 0
        for distance in range(1, min(FARTHEST_COPY, position) + 1):
            length = 0
            while (position + length < len(values) and length < LONGEST_COPY
                   and values[position + length - distance] == values[position + length]):
                length += 1
            if length > best_length:
                best_length = length
                best_distance = distance
        if new_tiles >= 2 and new_tiles >= best_length:
            flush_literals()
            packed.append(NEW_TILES_CONTROL + new_tiles - 1)
            position += new_tiles
            next_new_tile += new_tiles
        elif best_length >= SHORTEST_COPY:
            flush_literals()
            packed.append(COPY_CONTROL + best_length - SHORTEST_COPY)
            packed.append(best_distance - 1)
            position += best_length
        else:
            if values[position] == next_new_tile:
                next_new_tile += 1
            literals.append(values[position])
            position += 1
    flush_literals()
    return bytes(packed)


def unpack(packed, size, next_new_tile=0):
    """Unpacks the LZ scheme, as the M5 does; gives the bytes and how many packed bytes it read."""
    unpacked = bytearray()
    position = 0
    while len(unpacked) < size:
        control = packed[position]
        position += 1
        if control < NEW_TILES_CONTROL:
            for _ in range(control - LITERAL_CONTROL + 1):
                if packed[position] == next_new_tile:
                    next_new_tile += 1
                unpacked.append(packed[position])
                position += 1
        elif control < COPY_CONTROL:
            for _ in range(control - NEW_TILES_CONTROL + 1):
                unpacked.append(next_new_tile)
                next_new_tile += 1
        else:
            distance = packed[position] + 1
            position += 1
            for _ in range(control - COPY_CONTROL + SHORTEST_COPY):
                unpacked.append(unpacked[-distance])
    if len(unpacked) != size:
        fail("packed data unpacks past its end")
    return bytes(unpacked), position


def pack_map(room_map, first_new_tile):
    """Packs a room map: see the top of this file."""
    tiles = [tile for tile in room_map if tile]
    bitmap = bytearray(MAP_BITMAP_SIZE)
    for position, tile in enumerate(room_map):
        if tile:
            bitmap[position // BITS_PER_BYTE] |= 0x80 >> (position % BITS_PER_BYTE)
    return bytes([first_new_tile, len(tiles) & 0xFF, len(tiles) >> 8]) + bytes(bitmap) + pack(tiles, first_new_tile)


def unpack_map(packed):
    """Unpacks a room map, as the M5 does."""
    first_new_tile = packed[0]
    tile_count = packed[1] | (packed[2] << 8)
    bitmap = packed[3:3 + MAP_BITMAP_SIZE]
    tiles, used = unpack(packed[3 + MAP_BITMAP_SIZE:], tile_count, first_new_tile)
    if 3 + MAP_BITMAP_SIZE + used != len(packed):
        fail("a packed map has bytes left over")
    room_map = []
    tile_runner = iter(tiles)
    for position in range(MAP_SIZE):
        room_map.append(next(tile_runner) if bitmap[position // BITS_PER_BYTE] & (0x80 >> (position % BITS_PER_BYTE)) else 0)
    return bytes(room_map)


# --- text -----------------------------------------------------------------------------------

def read_strings(resources_source):
    """The res_string_ arrays of resources.c, by name."""
    strings = {}
    for name, values in re.findall(r"const dl_u8 res_string_(\w+)\[\d+\] = \{([^}]*)\}", resources_source):
        strings[name] = bytes(int(value, 0) for value in values.split(",") if value.strip())
    return strings


def draw_text(screen, font, text, location):
    """Draws text into a screen the way the game's drawText does."""
    for character in text:
        if character == TEXT_END:
            break
        for row_loop in range(FONT_CHARACTER_HEIGHT):
            screen[location + row_loop * SCREEN_WIDTH_IN_BYTES] = font[character * FONT_CHARACTER_HEIGHT + row_loop] & TEXT_MASK
        location += 1


def check_text(background, font, strings, texts, expected, name):
    screen = bytearray(background)
    for location, string_name in texts:
        text = strings[string_name]
        column = location % SCREEN_WIDTH_IN_BYTES
        if column + len(text) - 1 > SCREEN_WIDTH_IN_BYTES:
            fail("the %s text %s runs past the end of its row" % (name, string_name))
        draw_text(screen, font, text, location)
    if bytes(screen) != expected:
        fail("the %s screen's background with its text isn't the clean background the exporter drew" % name)


# --- output ---------------------------------------------------------------------------------

def byte_lines(values, indent="    ", per_line=16):
    lines = []
    for start in range(0, len(values), per_line):
        lines.append(indent + ", ".join("0x%02x" % value for value in values[start:start + per_line]) + ",")
    return lines


def write_text_table(source, header, name, texts, strings):
    header.append("extern const TextOverlay %s[%d];" % (name, len(texts)))
    source.append("const TextOverlay %s[%d] =" % (name, len(texts)))
    source.append("{")
    for location, string_name in texts:
        length = len(strings[string_name]) - 1
        source.append("    { %d, %d, %d, res_string_%s }," % (location // SCREEN_WIDTH_IN_BYTES,
                                                              location % SCREEN_WIDTH_IN_BYTES, length, string_name))
    source.append("};")
    source.append("")


def main():
    if len(sys.argv) != 2:
        fail("usage: make_m5_data.py <generated folder>")
    generated_folder = sys.argv[1]
    temp_folder = os.path.join(generated_folder, "temp")

    screen_data = read_file(os.path.join(temp_folder, "screens.bin"))
    if len(screen_data) != SCREEN_COUNT * SCREEN_SIZE:
        fail("screens.bin is not the size the exporter writes")
    screens = [screen_data[screen * SCREEN_SIZE:(screen + 1) * SCREEN_SIZE] for screen in range(SCREEN_COUNT)]

    title_background = read_file(os.path.join(temp_folder, "title_screen_background.bin"))
    if len(title_background) != SCREEN_SIZE:
        fail("title_screen_background.bin is not the size the exporter writes")

    sprite_data = read_file(os.path.join(temp_folder, "sprites.bin"))
    if len(sprite_data) != sum(size for _, size in SPRITE_PARTS):
        fail("sprites.bin is not the size the exporter writes")
    sprite_parts = {}
    offset = 0
    for name, size in SPRITE_PARTS:
        sprite_parts[name] = sprite_data[offset:offset + size]
        offset += size
    font = sprite_parts["characterFont"]

    with open(os.path.join(generated_folder, "resources.c")) as file:
        strings = read_strings(file.read())
    for _, string_name in TITLE_SCREEN_TEXT + GET_READY_SCREEN_TEXT:
        if string_name not in strings:
            fail("resources.c has no res_string_" + string_name)

    for value in range(256):
        if crt_shortcut(value) != (crt_pattern(value), crt_colour(value)):
            fail("the M5's shortcut of the CRT rule is wrong for the byte $%02x" % value)

    # the title screen's text over its background gives the clean backgrounds the game reads
    check_text(title_background, font, strings, TITLE_SCREEN_TEXT, screens[TITLE_SCREEN], "title")
    check_text(title_background, font, strings, GET_READY_SCREEN_TEXT, screens[GET_READY_SCREEN], "get ready")

    # the tiles, the blank tile first, then each in the order it first appears
    room_screens = [screens[chamber] for chamber in range(CHAMBER_COUNT)] + [title_background]
    blank_tile = bytes(TILE_HEIGHT)
    tile_numbers = {blank_tile: 0}
    tiles = [blank_tile]
    room_maps = []
    for screen in room_screens:
        room_map = []
        for tile in screen_tiles(screen):
            if tile not in tile_numbers:
                tile_numbers[tile] = len(tiles)
                tiles.append(tile)
            room_map.append(tile_numbers[tile])
        room_maps.append(room_map)

    background_tile_count = len(tiles)
    if background_tile_count + FONT_CHARACTER_COUNT + WIPE_BORDER_TILE_COUNT > PATTERN_TABLE_TILES:
        fail("the rooms have %d tiles: with the font they don't fit in the video chip's %d"
             % (background_tile_count, PATTERN_TABLE_TILES))

    packed_maps = []
    first_new_tile = 1
    for room_map in room_maps:
        packed = pack_map(room_map, first_new_tile)
        if unpack_map(packed) != bytes(room_map):
            fail("a packed map doesn't unpack to the map")
        packed_maps.append(packed)
        first_new_tile = max(first_new_tile, max(room_map) + 1)

    tile_bytes = b"".join(tiles)
    packed_tiles = pack(tile_bytes)
    if unpack(packed_tiles, len(tile_bytes)) != (tile_bytes, len(packed_tiles)):
        fail("the packed tiles don't unpack to the tiles")

    # graphics.h
    header = [GENERATED_NOTE, "", "#ifndef GRAPHICS_INCLUDE_H", "#define GRAPHICS_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "#define BACKGROUND_TILE_COUNT %d" % background_tile_count,
              "#define FONT_FIRST_TILE BACKGROUND_TILE_COUNT",
              "#define FONT_CHARACTER_COUNT %d" % FONT_CHARACTER_COUNT,
              "#define FONT_CHARACTER_HEIGHT %d" % FONT_CHARACTER_HEIGHT,
              "#define WIPE_BORDER_TILE (FONT_FIRST_TILE + FONT_CHARACTER_COUNT)",
              "#define ROOM_MAP_COUNT %d" % ROOM_MAP_COUNT,
              "#define ROOM_MAP_SIZE %d" % MAP_SIZE,
              "#define ROOM_MAP_BITMAP_SIZE %d" % MAP_BITMAP_SIZE,
              "#define BACKGROUND_TILES_SIZE (BACKGROUND_TILE_COUNT * TILE_HEIGHT)",
              "#define TILE_HEIGHT %d" % TILE_HEIGHT,
              "",
              "// text in a clean background: the font's characters from row firstRow and byte",
              "// firstColumn, as the game's drawText draws them",
              "typedef struct",
              "{",
              "    dl_u8 firstRow;",
              "    dl_u8 firstColumn;",
              "    dl_u8 length;",
              "    const dl_u8* text;",
              "} TextOverlay;",
              "",
              "#define TITLE_SCREEN_TEXT_COUNT %d" % len(TITLE_SCREEN_TEXT),
              "#define GET_READY_SCREEN_TEXT_COUNT %d" % len(GET_READY_SCREEN_TEXT),
              "",
              "extern const dl_u8 packedBackgroundTiles[%d];" % len(packed_tiles),
              "extern const dl_u8* const roomMaps[ROOM_MAP_COUNT];",
              "extern const dl_u8 characterFont[%d];" % FONT_SIZE,
              "extern const dl_u8 drop1bpp[%d];" % DROP_PATTERN_SIZE]

    # graphics.c
    source = [GENERATED_NOTE, "", '#include "graphics.h"', '#include "resources.h"', "",
              "// the tiles, packed: 8 rows of a byte of the clean background each"]
    source.append("const dl_u8 packedBackgroundTiles[%d] =" % len(packed_tiles))
    source.append("{")
    source += byte_lines(packed_tiles)
    source.append("};")
    source.append("")

    for map_loop, packed in enumerate(packed_maps):
        source.append("static const dl_u8 roomMap%d[%d] =" % (map_loop, len(packed)))
        source.append("{")
        source += byte_lines(packed)
        source.append("};")
        source.append("")
    source.append("// the chambers, then the title screen")
    source.append("const dl_u8* const roomMaps[ROOM_MAP_COUNT] =")
    source.append("{")
    source.append("    " + ", ".join("roomMap%d" % map_loop for map_loop in range(ROOM_MAP_COUNT)) + ",")
    source.append("};")
    source.append("")


    source.append("const dl_u8 characterFont[%d] =" % FONT_SIZE)
    source.append("{")
    source += byte_lines(font)
    source.append("};")
    source.append("")

    drop = sprite_parts["dropSprite"]
    drop_pattern = bytes(drop[row * 2] for row in range(DROP_ROWS)) + bytes(DROP_PATTERN_SIZE - DROP_ROWS)
    source.append("const dl_u8 drop1bpp[%d] =" % DROP_PATTERN_SIZE)
    source.append("{")
    source += byte_lines(drop_pattern)
    source.append("};")
    source.append("")

    write_text_table(source, header, "titleScreenText", TITLE_SCREEN_TEXT, strings)
    write_text_table(source, header, "getReadyScreenText", GET_READY_SCREEN_TEXT, strings)

    header += ["", "#endif", ""]

    with open(os.path.join(generated_folder, "graphics.h"), "w") as file:
        file.write("\n".join(header))
    with open(os.path.join(generated_folder, "graphics.c"), "w") as file:
        file.write("\n".join(source) + "\n")

    print("make_m5_data: %d background tiles packed from %d to %d bytes, room maps packed from %d to %d bytes (%s)"
          % (background_tile_count, len(tile_bytes), len(packed_tiles), MAP_SIZE * ROOM_MAP_COUNT,
             sum(len(packed) for packed in packed_maps), ", ".join(str(len(packed)) for packed in packed_maps)))


if __name__ == "__main__":
    main()
