"""Makes the Vectrex port's data from the Downland rom and what DLExporter -vectrex writes
into generated/temp (screens.bin and sprites.bin).

Writes, into the generated folder:

  room_vectors.c, room_vectors.h
      The vector lists of the 10 chambers and the title screen (see vector_lists.py), in the
      form main.c draws: chains of [run count][start y][start x], each run [line count - 1]
      [scale] then (y, x) per line, which is what the BIOS's Draw_VLcs reads; a run count of
      0 ends the list. Each run is a chain of its own, started from the center of the screen
      at its exact place, so that a run's small errors at its scale don't move the next.

  collision_maps.c, collision_maps.h, collision_maps.bin
      The chambers' clean backgrounds (what the game's terrain collisions read) as tiled maps,
      which the build puts at the end of the cartridge (COLLISION_REGION_ADDRESS in the
      platform code). The title screen and the get ready screen have none: nothing tests their
      terrain but the drops' rope test as they spawn, which finds nothing there either, so they
      read as empty (COLLISION_NO_MAP). Only the part of the 32 x 192 byte background the levels
      use is kept: COLLISION_ROWS rows from COLLISION_FIRST_ROW, COLLISION_COLUMNS bytes from
      COLLISION_FIRST_COLUMN. The region holds the chambers' tiles of 8 rows of 1 byte (8 bytes
      each, from offset 0; at most 256, as a map's tile numbers are bytes), then one map per
      chamber (from COLLISION_MAPS_OFFSET): a tile number per 8 rows of each byte column.
      collision_maps.c says which map slot each screen's map is in.

  object_shapes.c, object_shapes.h
      The objects' shapes (OBJECT_SHAPES below): each a path of lines and moves in the sprite's
      own pixels (x across, y down from its top left corner), turned into steps at the smallest
      scale that fits them. A path without moves is drawn with the BIOS's Draw_VLcs ([line count
      - 1][scale] then (y, x) per line), which is faster; one with moves with Draw_VL_mode.
      The player's 10 frames (playerShapes) are the outlines of the rom's sprites
      (from sprites.bin), traced here: see player_outline. While it
      regenerates, the original draws the player as static; here that is a random zigzag across
      the standing frame's silhouette, a different one each frame (playerRegenShapes: see
      player_static).

  text_font.c, text_font.h
      The font of the text and the numbers (FONT_GLYPHS below), in the game's character
      codes: each character a path of lines (and moves, where it can't be one line) in a cell
      5 pixels wide and 8 rows high, drawn at scale FONT_SCALE from where its path starts to
      where it ends, as steps from the cell's bottom left corner.

Usage:  python make_vectrex_data.py <downland.rom> <generated folder>
"""

import math
import random
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import vector_lists

ROM_SIZE = 8192

# the clean backgrounds used, the first screens of screens.bin: chambers 0 to 9, the title screen,
# the get ready screen, 32 bytes x 192 rows each
SCREEN_NAMES = ["chamber %d" % chamber for chamber in range(10)] + ["title screen", "get ready screen"]
SCREENS_FILE_COUNT = len(SCREEN_NAMES) + 1 # then get ready player two, which the Vectrex doesn't need
BACKGROUND_PITCH = 32
BACKGROUND_ROWS = 192
BACKGROUND_SIZE = BACKGROUND_PITCH * BACKGROUND_ROWS

# the part of the background the levels use
COLLISION_FIRST_ROW = 13
COLLISION_ROWS = 169
COLLISION_FIRST_COLUMN = 1
COLLISION_COLUMNS = 29

TILE_ROWS = 8
TILE_COLUMN_COUNT = COLLISION_COLUMNS
TILE_ROW_COUNT = (COLLISION_ROWS + TILE_ROWS - 1) // TILE_ROWS
MAP_BYTES = TILE_COLUMN_COUNT * TILE_ROW_COUNT
MAXIMUM_TILES = 256
# the screens with maps: the chambers (room numbers 0 to 9)
MAPPED_SCREENS = list(range(10))
COLLISION_NO_MAP = 255

BYTES_PER_OUTPUT_LINE = 16

# The objects' shapes: (name, path). A path starts where the pen is put down, then each point
# is ("draw", x, y) or ("move", x, y), in pixels from the sprite's top left corner (the
# Vectrex picture is one unit a pixel across and a row down).
OBJECT_SHAPES = [
    # a drop: a V pointing down
    ("drop", [(0, 0), ("draw", 2, 6), ("draw", 4, 0)]),
    # the ball: a flat diamond
    ("ball", [(2, 4), ("draw", 7, 1), ("draw", 12, 4), ("draw", 7, 7), ("draw", 2, 4)]),
    # the ball squished as it lands (the rom's second ball frame, rows 2 to 7 and wider): a
    # flatter, wider diamond on the same bottom row
    ("ballSquished", [(1, 5), ("draw", 7, 2), ("draw", 13, 5), ("draw", 7, 7), ("draw", 1, 5)]),
    # the bird: a thick V
    ("bird", [(2, 0), ("draw", 8, 6), ("draw", 14, 0), ("draw", 8, 3), ("draw", 2, 0)]),
    # the key: a small diamond with a shaft out of its right side and two teeth down
    ("key", [(11, 8), ("draw", 11, 5), ("draw", 6, 5), ("draw", 3, 2), ("draw", 0, 5), ("draw", 3, 8),
             ("draw", 6, 5), ("move", 11, 5), ("draw", 15, 5), ("draw", 15, 8)]),
    # the diamond: a cut gem, flat on top
    ("diamond", [(3, 0), ("draw", 11, 0), ("draw", 14, 3), ("draw", 7, 9), ("draw", 0, 3), ("draw", 3, 0)]),
    # the money bag: a round body with the tied top as a triangle
    ("moneyBag", [(7, 3), ("draw", 10, 4), ("draw", 11, 6), ("draw", 10, 8), ("draw", 7, 9),
                  ("draw", 4, 8), ("draw", 3, 6), ("draw", 4, 4), ("draw", 7, 3),
                  ("draw", 5, 0), ("draw", 9, 0), ("draw", 7, 3)]),
    # a door: its sides and a top with the corners cut off (the floor is its bottom)
    ("door", [(0, 16), ("draw", 0, 2), ("draw", 2, 0), ("draw", 8, 0), ("draw", 10, 2), ("draw", 10, 16)]),
    # the player's splat. The rom has one splat sprite, 9 rows drawn 7 rows below the player's
    # top (rows 7 to 15): a splash with drops thrown up on the left, in the middle and on the
    # right; 70 ticks before the player comes back, the original erases the player's top 12 rows,
    # which leaves only the splat's bottom 4 rows (12 to 15), flat. First the splash:
    ("splat", [(0, 15), ("draw", 2, 10), ("draw", 4, 14), ("draw", 6, 7), ("draw", 8, 14),
               ("draw", 13, 8), ("draw", 12, 14), ("draw", 16, 15)]),
    # then what is left of it, rows 12 to 15
    ("splatFlat", [(0, 15), ("draw", 4, 12), ("draw", 8, 15), ("draw", 12, 12), ("draw", 16, 15)]),
]
# The objects' smallest scale: smaller than the rooms' (vector_lists.MINIMUM_RUN_SCALE), as each
# object is drawn from its own place, so the hardware's delays at a small scale only make it a
# little bigger or smaller, without moving anything else
OBJECT_MINIMUM_SCALE = 16
# The font, in the game's character codes: 0 to 9 the digits, $0A to $23 the letters A to Z,
# $26 a full stop; each a path like the objects' shapes, in a cell 5 pixels wide and 8 rows high
# (x across, y down from its top left corner). Each is one unbroken path, drawing a short piece
# twice where it has to (E's middle bar, half of T's top), as Draw_VLcs is faster than
# Draw_VL_mode and its lines are brighter.
FONT_SCALE = 16
FONT_GLYPHS = {
    0x00: [(0, 8), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 8), ("draw", 0, 8)],
    0x01: [(3, 8), ("draw", 3, 0)],
    0x02: [(0, 0), ("draw", 5, 0), ("draw", 5, 4), ("draw", 0, 4), ("draw", 0, 8), ("draw", 5, 8)],
    0x03: [(0, 0), ("draw", 5, 0), ("draw", 5, 4), ("draw", 0, 4), ("draw", 5, 4), ("draw", 5, 8), ("draw", 0, 8)],
    0x04: [(0, 0), ("draw", 0, 4), ("draw", 5, 4), ("draw", 5, 0), ("draw", 5, 8)],
    0x05: [(5, 0), ("draw", 0, 0), ("draw", 0, 4), ("draw", 5, 4), ("draw", 5, 8), ("draw", 0, 8)],
    0x06: [(5, 0), ("draw", 0, 0), ("draw", 0, 8), ("draw", 5, 8), ("draw", 5, 4), ("draw", 0, 4)],
    0x07: [(0, 0), ("draw", 5, 0), ("draw", 5, 8)],
    0x08: [(0, 4), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 8), ("draw", 0, 8), ("draw", 0, 4), ("draw", 5, 4)],
    0x09: [(5, 4), ("draw", 0, 4), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 8)],
    0x0a: [(0, 8), ("draw", 2.5, 0), ("draw", 4, 5), ("draw", 1, 5), ("draw", 4, 5), ("draw", 5, 8)],      # A
    0x0b: [(0, 4), ("draw", 4, 4), ("draw", 5, 6), ("draw", 4, 8), ("draw", 0, 8), ("draw", 0, 0),
           ("draw", 4, 0), ("draw", 5, 2), ("draw", 4, 4)],                                                 # B
    0x0c: [(5, 0), ("draw", 0, 0), ("draw", 0, 8), ("draw", 5, 8)],                                         # C
    0x0d: [(0, 0), ("draw", 3, 0), ("draw", 5, 2), ("draw", 5, 6), ("draw", 3, 8), ("draw", 0, 8), ("draw", 0, 0)],  # D
    0x0e: [(5, 0), ("draw", 0, 0), ("draw", 0, 4), ("draw", 4, 4), ("draw", 0, 4), ("draw", 0, 8), ("draw", 5, 8)],  # E
    0x0f: [(5, 0), ("draw", 0, 0), ("draw", 0, 4), ("draw", 4, 4), ("draw", 0, 4), ("draw", 0, 8)],      # F
    0x10: [(5, 0), ("draw", 0, 0), ("draw", 0, 8), ("draw", 5, 8), ("draw", 5, 4), ("draw", 3, 4)],        # G
    0x11: [(0, 0), ("draw", 0, 8), ("draw", 0, 4), ("draw", 5, 4), ("draw", 5, 0), ("draw", 5, 8)],      # H
    0x12: [(2.5, 0), ("draw", 2.5, 8)],                                                                     # I
    0x13: [(5, 0), ("draw", 5, 8), ("draw", 0, 8), ("draw", 0, 6)],                                        # J
    0x14: [(0, 0), ("draw", 0, 8), ("draw", 0, 4), ("draw", 5, 0), ("draw", 0, 4), ("draw", 5, 8)],      # K
    0x15: [(0, 0), ("draw", 0, 8), ("draw", 5, 8)],                                                         # L
    0x16: [(0, 8), ("draw", 0, 0), ("draw", 2.5, 4), ("draw", 5, 0), ("draw", 5, 8)],                      # M
    0x17: [(0, 8), ("draw", 0, 0), ("draw", 5, 8), ("draw", 5, 0)],                                        # N
    0x18: [(0, 0), ("draw", 5, 0), ("draw", 5, 8), ("draw", 0, 8), ("draw", 0, 0)],                        # O
    0x19: [(0, 8), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 4), ("draw", 0, 4)],                        # P
    0x1a: [(3, 6), ("draw", 5, 8), ("draw", 0, 8), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 8)],      # Q
    0x1b: [(0, 8), ("draw", 0, 0), ("draw", 5, 0), ("draw", 5, 4), ("draw", 0, 4), ("draw", 5, 8)],        # R
    0x1c: [(5, 0), ("draw", 0, 0), ("draw", 0, 4), ("draw", 5, 4), ("draw", 5, 8), ("draw", 0, 8)],        # S
    0x1d: [(0, 0), ("draw", 5, 0), ("draw", 2.5, 0), ("draw", 2.5, 8)],                                  # T
    0x1e: [(0, 0), ("draw", 0, 8), ("draw", 5, 8), ("draw", 5, 0)],                                        # U
    0x1f: [(0, 0), ("draw", 2.5, 8), ("draw", 5, 0)],                                                       # V
    0x20: [(0, 0), ("draw", 1.25, 8), ("draw", 2.5, 4), ("draw", 3.75, 8), ("draw", 5, 0)],                # W
    0x21: [(0, 0), ("draw", 5, 8), ("draw", 2.5, 4), ("draw", 5, 0), ("draw", 0, 8)],                    # X
    0x22: [(0, 0), ("draw", 2.5, 4), ("draw", 5, 0), ("draw", 2.5, 4), ("draw", 2.5, 8)],                # Y
    0x23: [(0, 0), ("draw", 5, 0), ("draw", 0, 8), ("draw", 5, 8)],                                        # Z
    0x26: [(2, 8), ("draw", 2, 7)],                                                                         # .
}
FONT_FIRST_CODE = 0
FONT_LAST_CODE = 0x26
FONT_CELL_HEIGHT = 8
SHAPE_MODE_DRAW = -1        # $FF
SHAPE_MODE_MOVE = 0
SHAPE_END = 1
GENERATED_NOTE = "// Generated by tools/make_vectrex_data.py from the Downland rom. Do not edit."


def fail(message):
    sys.exit("make_vectrex_data: " + message)


def c_identifier(name):
    return "".join(part.capitalize() for part in name.split())


def write_byte_rows(lines, values):
    for start in range(0, len(values), BYTES_PER_OUTPUT_LINE):
        lines.append("    " + " ".join("%d," % value for value in values[start:start + BYTES_PER_OUTPUT_LINE]))


def room_vector_list(rom, address):
    """A background's vector list in the form main.c draws (see the top of the file)."""
    builder = vector_lists.VectorListBuilder(rom)
    builder.follow_background(address)
    values = []
    chain_count = 0
    for start_y, start_x, steps in builder.chains:
        y = start_y
        x = start_x
        for run_steps in vector_lists.choose_runs(steps):
            run_values = vector_lists.scaled_run_bytes(run_steps)
            # a chain of its own, from where the run starts; Draw_VLcs takes the number of lines
            # less one
            values += [1, y, x, run_values[0] - 1] + run_values[1:]
            chain_count += 1
            for step_y, step_x in run_steps:
                y += step_y
                x += step_x
    values.append(0)
    return values, builder.line_count(), chain_count


def write_room_vectors(rom, folder):
    source = [GENERATED_NOTE, "", '#include "room_vectors.h"', ""]
    table = []
    ends = []
    chain_counts = []
    # the game's room numbers: chambers 0 to 9, then the title screen
    backgrounds = vector_lists.BACKGROUNDS[1:] + vector_lists.BACKGROUNDS[:1]
    for name, address in backgrounds:
        values, line_count, chain_count = room_vector_list(rom, address)
        array_name = "roomVectors_" + c_identifier(name)
        source.append("// %s: %d lines, %d bytes" % (name.lower(), line_count, len(values)))
        source.append("static const dl_s8 %s[%d] =" % (array_name, len(values)))
        source.append("{")
        write_byte_rows(source, values)
        source.append("};")
        source.append("")
        table.append("    %s," % array_name)
        ends.append("    %s + %d," % (array_name, len(values) - 1))
        chain_counts.append(str(chain_count))

    source.append("const dl_s8* const roomVectorLists[ROOM_VECTOR_LIST_COUNT] =")
    source.append("{")
    source += table
    source.append("};")
    source.append("")
    source.append("const dl_s8* const roomVectorListEnds[ROOM_VECTOR_LIST_COUNT] =")
    source.append("{")
    source += ends
    source.append("};")
    source.append("")
    source.append("const dl_u8 roomVectorChainCounts[ROOM_VECTOR_LIST_COUNT] = { %s };" % ", ".join(chain_counts))

    header = [GENERATED_NOTE, "",
              "#ifndef ROOM_VECTORS_INCLUDE_H", "#define ROOM_VECTORS_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "// chambers 0 to 9, then the title screen",
              "#define ROOM_VECTOR_LIST_COUNT %d" % len(backgrounds), "",
              "extern const dl_s8* const roomVectorLists[ROOM_VECTOR_LIST_COUNT];", "",
              "// where each list ends (its closing 0), and how many chains it has",
              "extern const dl_s8* const roomVectorListEnds[ROOM_VECTOR_LIST_COUNT];",
              "extern const dl_u8 roomVectorChainCounts[ROOM_VECTOR_LIST_COUNT];", "",
              "#endif"]

    with open(os.path.join(folder, "room_vectors.c"), "w", newline="\n") as output:
        output.write("\n".join(source) + "\n")
    with open(os.path.join(folder, "room_vectors.h"), "w", newline="\n") as output:
        output.write("\n".join(header) + "\n")


def screen_tiles(background, name):
    """A screen's tiles, column by column within each row of tiles."""
    for row in range(BACKGROUND_ROWS):
        for column in range(BACKGROUND_PITCH):
            inside = (COLLISION_FIRST_ROW <= row < COLLISION_FIRST_ROW + COLLISION_ROWS
                      and COLLISION_FIRST_COLUMN <= column < COLLISION_FIRST_COLUMN + COLLISION_COLUMNS)
            if background[row * BACKGROUND_PITCH + column] and not inside:
                fail("the %s's background has terrain outside the collision area (row %d, byte %d)" % (name, row, column))

    tiles = []
    for tile_row in range(TILE_ROW_COUNT):
        for tile_column in range(TILE_COLUMN_COUNT):
            tile = []
            for row_loop in range(TILE_ROWS):
                row = COLLISION_FIRST_ROW + tile_row * TILE_ROWS + row_loop
                column = COLLISION_FIRST_COLUMN + tile_column
                tile.append(background[row * BACKGROUND_PITCH + column] if row < COLLISION_FIRST_ROW + COLLISION_ROWS else 0)
            tiles.append(tuple(tile))
    return tiles


def write_collision_maps(backgrounds, folder):
    """The chambers' tiles and maps, as one region:
    collision_maps.bin, and the sources that say where each screen's map is (collision_maps.c,
    .h). Returns the region."""
    tiles_by_screen = [screen_tiles(backgrounds[index * BACKGROUND_SIZE:(index + 1) * BACKGROUND_SIZE], name)
                       for index, name in enumerate(SCREEN_NAMES)]
    mapped_screens = MAPPED_SCREENS

    # the chambers' tiles, each once, in the order they first appear
    tile_set = []
    for screen in mapped_screens:
        for tile in tiles_by_screen[screen]:
            if tile not in tile_set:
                tile_set.append(tile)
    if len(tile_set) > MAXIMUM_TILES:
        fail("the chambers have %d collision tiles, more than the %d a byte can number" % (len(tile_set), MAXIMUM_TILES))
    tile_numbers = {tile: number for number, tile in enumerate(tile_set)}

    screen_slot = [COLLISION_NO_MAP] * len(SCREEN_NAMES)

    maps_offset = len(tile_set) * TILE_ROWS
    region = bytearray(maps_offset + MAP_BYTES * len(mapped_screens))
    for number, tile in enumerate(tile_set):
        region[number * TILE_ROWS:(number + 1) * TILE_ROWS] = bytes(tile)
    for slot, screen in enumerate(mapped_screens):
        offset = maps_offset + slot * MAP_BYTES
        region[offset:offset + MAP_BYTES] = bytes(tile_numbers[tile] for tile in tiles_by_screen[screen])
        screen_slot[screen] = slot

    with open(os.path.join(folder, "collision_maps.bin"), "wb") as output:
        output.write(region)

    source = [GENERATED_NOTE, "", '#include "collision_maps.h"', "",
              "// %d tiles, then the maps of %s (%d bytes)" %
              (len(tile_set), ", ".join(SCREEN_NAMES[screen] for screen in mapped_screens), len(region)), "",
              "const dl_u8 collisionMapSlots[COLLISION_SCREEN_COUNT] = { %s };" % ", ".join(str(slot) for slot in screen_slot)]
    header = [GENERATED_NOTE, "",
              "#ifndef COLLISION_MAPS_INCLUDE_H", "#define COLLISION_MAPS_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "// the screens: chambers 0 to 9, the title screen, the get ready screen",
              "#define COLLISION_SCREEN_COUNT %d" % len(SCREEN_NAMES),
              "#define COLLISION_SCREEN_GET_READY %d" % (len(SCREEN_NAMES) - 1), "",
              "// the part of the clean background the maps keep (in rows and bytes)",
              "#define COLLISION_FIRST_ROW %d" % COLLISION_FIRST_ROW,
              "#define COLLISION_ROWS %d" % COLLISION_ROWS,
              "#define COLLISION_FIRST_COLUMN %d" % COLLISION_FIRST_COLUMN,
              "#define COLLISION_COLUMNS %d" % COLLISION_COLUMNS, "",
              "// the region: the tiles (8 rows of 1 byte each), then a map per chamber",
              "#define COLLISION_TILE_ROWS %d" % TILE_ROWS,
              "#define COLLISION_TILE_ROW_COUNT %d" % TILE_ROW_COUNT,
              "#define COLLISION_MAPS_OFFSET %d" % maps_offset,
              "#define COLLISION_MAP_BYTES %d" % MAP_BYTES, "",
              "// for each screen: its map's slot, or COLLISION_NO_MAP (the title and get ready screens)",
              "#define COLLISION_NO_MAP %d" % COLLISION_NO_MAP,
              "extern const dl_u8 collisionMapSlots[COLLISION_SCREEN_COUNT];", "",
              "#endif"]
    with open(os.path.join(folder, "collision_maps.c"), "w", newline="\n") as output:
        output.write("\n".join(source) + "\n")
    with open(os.path.join(folder, "collision_maps.h"), "w", newline="\n") as output:
        output.write("\n".join(header) + "\n")
    print("collision maps: %d bytes, %d tiles, %s" %
          (len(region), len(tile_set), ", ".join(SCREEN_NAMES[screen] for screen in mapped_screens)))
    return region


def font_steps(points, scale):
    """A glyph's path as steps for its drawing routine, its start and end (steps from the cell's
    bottom left corner, y up), and whether it has no moves (Draw_VLcs) or has (Draw_VL_mode)."""
    multiplier = (vector_lists.FULL_SCALE + vector_lists.SCALE_TIME_OFFSET) / (scale + vector_lists.SCALE_TIME_OFFSET)

    def step_position(point):
        x, y = point
        return round(x * multiplier), round((FONT_CELL_HEIGHT - y) * multiplier)

    start_x, start_y = step_position(points[0])
    lines_only = all(mode == "draw" for mode, _, _ in points[1:])
    values = [len(points) - 2, scale] if lines_only else []
    beam_x, beam_y = start_x, start_y
    for mode, x, y in points[1:]:
        target_x, target_y = step_position((x, y))
        if not lines_only:
            values.append(SHAPE_MODE_DRAW if mode == "draw" else SHAPE_MODE_MOVE)
        values += [target_y - beam_y, target_x - beam_x]
        beam_x, beam_y = target_x, target_y
    if not lines_only:
        values.append(SHAPE_END)
    return values, (start_x, start_y), (beam_x, beam_y), lines_only


def write_font(folder):
    advance = round(8 * (vector_lists.FULL_SCALE + vector_lists.SCALE_TIME_OFFSET) / (FONT_SCALE + vector_lists.SCALE_TIME_OFFSET))
    source = [GENERATED_NOTE, "", '#include "text_font.h"', ""]
    table = []
    for code in range(FONT_FIRST_CODE, FONT_LAST_CODE + 1):
        if code not in FONT_GLYPHS:
            table.append("    { 0, 0, 0, 0, 0, 0 },")
            continue
        values, (start_x, start_y), (end_x, end_y), lines_only = font_steps(FONT_GLYPHS[code], FONT_SCALE)
        source.append("static const dl_s8 glyph%02xPath[%d] = { %s };" % (code, len(values), ", ".join(str(value) for value in values)))
        table.append("    { %d, %d, %d, %d, %d, glyph%02xPath }," % (start_y, start_x, end_y, end_x, int(lines_only), code))
    source += ["", "const TextGlyph textGlyphs[TEXT_GLYPH_COUNT] =", "{"] + table + ["};"]

    header = [GENERATED_NOTE, "",
              "#ifndef TEXT_FONT_INCLUDE_H", "#define TEXT_FONT_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "// The font, by the game's character codes (0 to 9 the digits, $0A to $23 the letters, $26 a",
              "// full stop; a glyph without a path is a space). Each glyph's start and end are in steps at",
              "// TEXT_FONT_SCALE from its cell's bottom left corner (y up); its path is for Draw_VLcs if",
              "// linesOnly ([line count - 1][scale] then (y, x) per line), otherwise for Draw_VL_mode",
              "// ([mode][y][x] per step, ending with 1, at the scale already set).",
              "#define TEXT_FONT_SCALE %d" % FONT_SCALE,
              "#define TEXT_GLYPH_COUNT %d" % (FONT_LAST_CODE + 1 - FONT_FIRST_CODE),
              "#define TEXT_GLYPH_ADVANCE %d      // steps from one character to the next (8 pixels)" % advance,
              "#define TEXT_GLYPH_PIXEL_ADVANCE 8",
              "#define TEXT_GLYPH_HEIGHT %d" % FONT_CELL_HEIGHT, "",
              "typedef struct",
              "{",
              "    dl_s8 startY;",
              "    dl_s8 startX;",
              "    dl_s8 endY;",
              "    dl_s8 endX;",
              "    dl_u8 linesOnly;",
              "    const dl_s8* path;",
              "} TextGlyph;", "",
              "extern const TextGlyph textGlyphs[TEXT_GLYPH_COUNT];", "",
              "#endif"]
    with open(os.path.join(folder, "text_font.c"), "w", newline="\n") as output:
        output.write("\n".join(source) + "\n")
    with open(os.path.join(folder, "text_font.h"), "w", newline="\n") as output:
        output.write("\n".join(header) + "\n")


# The player's sprite frames (the start of sprites.bin): 16 rows of 2 bytes each. The
# Color Computer shows each pair of bits as one pixel of colour, and the sprite is drawn in
# stripes of colour (bit patterns like 1010), so its silhouette is made of those pairs: a pair is
# filled if either of its bits is.
PLAYER_FRAME_COUNT = 10
PLAYER_ROWS = 16
PLAYER_BYTES_PER_ROW = 2
PLAYER_PAIRS_PER_ROW = 8
PIXELS_PER_PAIR = 2
PAIR_MASK = 3


def player_silhouette(sprites, frame):
    """The filled pairs of a frame, as (pair across, row), with any holes inside filled."""
    frame_start = frame * PLAYER_ROWS * PLAYER_BYTES_PER_ROW
    filled = set()
    for row in range(PLAYER_ROWS):
        row_start = frame_start + row * PLAYER_BYTES_PER_ROW
        bits = (sprites[row_start] << 8) | sprites[row_start + 1]
        for pair in range(PLAYER_PAIRS_PER_ROW):
            if (bits >> ((PLAYER_PAIRS_PER_ROW - 1 - pair) * 2)) & PAIR_MASK:
                filled.add((pair, row))

    # the empty pairs reachable from outside the sprite; any others are holes
    outside = set()
    waiting = [(-1, -1)]
    while waiting:
        pair, row = waiting.pop()
        if (pair, row) in outside or (pair, row) in filled:
            continue
        if not (-1 <= pair <= PLAYER_PAIRS_PER_ROW and -1 <= row <= PLAYER_ROWS):
            continue
        outside.add((pair, row))
        waiting += [(pair + 1, row), (pair - 1, row), (pair, row + 1), (pair, row - 1)]
    return {(pair, row) for pair in range(PLAYER_PAIRS_PER_ROW) for row in range(PLAYER_ROWS)
            if (pair, row) not in outside}


def player_outline(sprites, frame):
    """A frame's outline as a path for shape_bytes: the edges between filled and empty pairs,
    followed clockwise all the way round, keeping only the corners. A frame whose silhouette is in
    more than one piece is an error (each must be one unbroken path)."""
    filled = player_silhouette(sprites, frame)

    # each edge goes from corner to corner with its filled pair on the right
    edges = {}
    for pair, row in filled:
        if (pair, row - 1) not in filled:
            edges.setdefault((pair, row), []).append((pair + 1, row))
        if (pair + 1, row) not in filled:
            edges.setdefault((pair + 1, row), []).append((pair + 1, row + 1))
        if (pair, row + 1) not in filled:
            edges.setdefault((pair + 1, row + 1), []).append((pair, row + 1))
        if (pair - 1, row) not in filled:
            edges.setdefault((pair, row + 1), []).append((pair, row))

    start = min(edges)
    corners = [start]
    corner = start
    direction = None
    while True:
        choices = edges[corner]
        next_corner = choices[0]
        if len(choices) > 1:
            # two pairs touch only at this corner: turn right, round the one being followed
            right_turn = (corner[0] - direction[1], corner[1] + direction[0])
            if right_turn in choices:
                next_corner = right_turn
        choices.remove(next_corner)
        if not choices:
            del edges[corner]
        direction = (next_corner[0] - corner[0], next_corner[1] - corner[1])
        corner = next_corner
        if corner == start and start not in edges:
            break
        corners.append(corner)
    if edges:
        fail("the player's frame %d is in more than one piece" % frame)

    # only the corners where the outline turns
    turns = []
    for index, corner in enumerate(corners):
        before = corners[index - 1]
        after = corners[(index + 1) % len(corners)]
        if (corner[0] - before[0]) * (after[1] - corner[1]) != (corner[1] - before[1]) * (after[0] - corner[0]):
            turns.append(corner)

    points = [(pair * PIXELS_PER_PAIR, row) for pair, row in turns]
    return [points[0]] + [("draw", x, y) for x, y in points[1:] + [points[0]]]


# The regeneration's static: zigzags for each way the player faces (the standing frames: 0
# facing right, 6 facing left), made with a fixed seed so that every build has the same ones
PLAYER_STATIC_FRAMES = (0, 6)
PLAYER_STATIC_VARIANTS = 4
PLAYER_STATIC_SEED = 1983


def player_static(sprites, frame, generator):
    """A random zigzag down a frame's silhouette: a point in each of its rows, at a random place
    in the outer third of the row's span, on its left one row and its right the next, so that
    each line crosses most of the shape."""
    filled = player_silhouette(sprites, frame)
    points = []
    left_half = generator.random() < 0.5
    for row in range(PLAYER_ROWS):
        pairs = [pair for pair, filled_row in filled if filled_row == row]
        if not pairs:
            continue
        left = min(pairs) * PIXELS_PER_PAIR
        right = (max(pairs) + 1) * PIXELS_PER_PAIR
        third = (right - left) // 3
        x = generator.randint(left, left + third) if left_half else generator.randint(right - third, right)
        points.append((x, row))
        left_half = not left_half
    return [points[0]] + [("draw", x, y) for x, y in points[1:]]


def shape_bytes(points):
    """A shape's path: for Draw_VLcs if it has no moves ([line count - 1][scale] then (y, x)
    per line, y up), otherwise for Draw_VL_mode ([scale] then [mode][y][x] per step, ending
    with 1); and whether it is for Draw_VLcs. Each step is rounded from where the path should
    be by then, so the rounding doesn't add up along it."""
    start_x, start_y = points[0]
    steps = []
    x = start_x
    y = start_y
    for mode, next_x, next_y in points[1:]:
        steps.append((mode, -(next_y - y), next_x - x))
        x = next_x
        y = next_y

    largest = max(max(abs(step_y), abs(step_x)) for _, step_y, step_x in steps)
    scale = min(max(math.ceil(largest * (vector_lists.FULL_SCALE + vector_lists.SCALE_TIME_OFFSET)
                              / (vector_lists.LARGEST_VECTOR_STEP - 1)) - vector_lists.SCALE_TIME_OFFSET,
                    OBJECT_MINIMUM_SCALE), vector_lists.FULL_SCALE)
    multiplier = (vector_lists.FULL_SCALE + vector_lists.SCALE_TIME_OFFSET) / (scale + vector_lists.SCALE_TIME_OFFSET)

    lines_only = all(mode == "draw" for mode, _, _ in steps)
    values = [len(steps) - 1, scale] if lines_only else [scale]
    target_y = 0
    target_x = 0
    drawn_y = 0
    drawn_x = 0
    for mode, step_y, step_x in steps:
        target_y += step_y
        target_x += step_x
        scaled_y = round(target_y * multiplier) - drawn_y
        scaled_x = round(target_x * multiplier) - drawn_x
        if not lines_only:
            values.append(SHAPE_MODE_DRAW if mode == "draw" else SHAPE_MODE_MOVE)
        values += [scaled_y, scaled_x]
        drawn_y += scaled_y
        drawn_x += scaled_x
    if not lines_only:
        values.append(SHAPE_END)
    return values, lines_only


def write_object_shapes(folder, sprites):
    source = [GENERATED_NOTE, "", '#include "object_shapes.h"', ""]
    header = [GENERATED_NOTE, "",
              "#ifndef OBJECT_SHAPES_INCLUDE_H", "#define OBJECT_SHAPES_INCLUDE_H", "",
              '#include "base_types.h"', "",
              "// An object's shape: where its path starts and ends (in pixels from the sprite's top left",
              "// corner) and the path: if linesOnly, for Draw_VLcs ([line count - 1][scale] then (y, x)",
              "// per line), otherwise for Draw_VL_mode ([scale] then [mode][y][x] per step, ending with 1)",
              "typedef struct",
              "{",
              "    dl_s8 startX;",
              "    dl_s8 startY;",
              "    dl_s8 endX;",
              "    dl_s8 endY;",
              "    dl_u8 linesOnly;",
              "    const dl_s8* path;",
              "} ObjectShape;", ""]
    player_shapes = [("player%d" % frame, player_outline(sprites, frame)) for frame in range(PLAYER_FRAME_COUNT)]
    generator = random.Random(PLAYER_STATIC_SEED)
    static_shapes = [("playerStatic%d_%d" % (frame, variant), player_static(sprites, frame, generator))
                     for frame in PLAYER_STATIC_FRAMES for variant in range(PLAYER_STATIC_VARIANTS)]
    for name, points in OBJECT_SHAPES + player_shapes + static_shapes:
        values, lines_only = shape_bytes(points)
        start_x, start_y = points[0]
        _, end_x, end_y = points[-1]
        source.append("static const dl_s8 %sPath[%d] = { %s };" % (name, len(values), ", ".join(str(value) for value in values)))
        source.append("const ObjectShape %sShape = { %d, %d, %d, %d, %d, %sPath };" % (name, round(start_x), round(start_y),
                                                                                  round(end_x), round(end_y), int(lines_only), name))
        source.append("")
        header.append("extern const ObjectShape %sShape;" % name)
    source.append("const ObjectShape* const playerShapes[PLAYER_SHAPE_COUNT] = { %s };"
                  % ", ".join("&%sShape" % name for name, _ in player_shapes))
    source.append("const ObjectShape* const playerStaticShapes[PLAYER_STATIC_SHAPE_COUNT] = { %s };"
                  % ", ".join("&%sShape" % name for name, _ in static_shapes))
    header += ["", "// the player's frames, by its sprite number (0 to 3 running right, 4 and 5 climbing, 6 to 9",
               "// running left): the outlines of the rom's sprites",
               "#define PLAYER_SHAPE_COUNT %d" % PLAYER_FRAME_COUNT,
               "extern const ObjectShape* const playerShapes[PLAYER_SHAPE_COUNT];", "",
               "// the regeneration's static: random zigzags across the standing player, PLAYER_STATIC_VARIANTS",
               "// facing right, then as many facing left",
               "#define PLAYER_STATIC_VARIANTS %d" % PLAYER_STATIC_VARIANTS,
               "#define PLAYER_STATIC_SHAPE_COUNT %d" % len(static_shapes),
               "extern const ObjectShape* const playerStaticShapes[PLAYER_STATIC_SHAPE_COUNT];", "", "#endif"]

    with open(os.path.join(folder, "object_shapes.c"), "w", newline="\n") as output:
        output.write("\n".join(source) + "\n")
    with open(os.path.join(folder, "object_shapes.h"), "w", newline="\n") as output:
        output.write("\n".join(header) + "\n")


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)

    with open(sys.argv[1], "rb") as source:
        rom = source.read()
    if len(rom) != ROM_SIZE:
        fail("%s is %d bytes, not the %d of the Downland V1.1 rom" % (sys.argv[1], len(rom), ROM_SIZE))

    folder = sys.argv[2]
    screens_path = os.path.join(folder, "temp", "screens.bin")
    with open(screens_path, "rb") as source:
        backgrounds = source.read()
    if len(backgrounds) != BACKGROUND_SIZE * SCREENS_FILE_COUNT:
        fail("%s is not DLExporter's %d screens" % (screens_path, SCREENS_FILE_COUNT))
    backgrounds = backgrounds[:BACKGROUND_SIZE * len(SCREEN_NAMES)]

    sprites_path = os.path.join(folder, "temp", "sprites.bin")
    with open(sprites_path, "rb") as source:
        sprites = source.read()
    player_sprites_size = PLAYER_FRAME_COUNT * PLAYER_ROWS * PLAYER_BYTES_PER_ROW
    if len(sprites) < player_sprites_size:
        fail("%s is too short for the %d player sprite frames" % (sprites_path, PLAYER_FRAME_COUNT))
    sprites = sprites[:player_sprites_size]

    write_room_vectors(rom, folder)
    write_object_shapes(folder, sprites)
    write_font(folder)
    write_collision_maps(backgrounds, folder)


if __name__ == "__main__":
    main()
