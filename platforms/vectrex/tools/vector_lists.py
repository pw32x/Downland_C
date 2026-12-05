"""Follows Downland's background draw commands the way the game's plotter does and turns them
into Vectrex vector lists. Used by make_vectrex_data.py.

For each background it reads the draw commands from the rom and follows them like the game's
plotter (game/draw_utils.c): the 8 segment orientations, the 8.8 fixed point slope, the
invisible "pen up" moves. Segments that carry straight on from the one before (same orientation
and slope) are joined into one line. The lines are kept as chains of connected lines, each
starting from the center of the screen, at most CHAIN_MAXIMUM_LINES long (the Vectrex's beam
drifts). Lines longer than the BIOS can draw in one step are drawn in several.

Short lines are drawn at a smaller scale: on the Vectrex the scale is how long the beam moves
for each line, so at the full scale ($7F) every line takes as long as the longest one could.
Each chain is cut into runs of lines, each with its own scale: the smallest that fits its
longest step, its steps multiplied up to match (allowing for the time a line takes beyond its
scale), so the picture is the same. The runs are chosen to keep the estimated drawing time
lowest, as each new run costs a little.
"""

import math
import sys

ROM_SIZE = 8192
ROM_BASE_ADDRESS = 0xc000

# Background draw commands: a shape code, or a code with bit 7 set followed by a repeat count;
# $FF ends the list
BACKGROUND_END = 0xff
REPEAT_FLAG = 0x80
SHAPE_CODE_MASK = 0x7f

# A shape: its segment count, then 3 bytes per segment (subpixel increment, pixel count,
# orientation)
SEGMENT_BYTES = 3

PLOTTER_START_ROW = 16
PLOTTER_START_COLUMN = 15

# the picture is 128 columns (of 2 pixels) by 192 rows; on the Vectrex it is centered, a column
# 2 units wide and a row 1 unit high
PICTURE_COLUMNS = 128
PICTURE_ROWS = 192
UNITS_PER_COLUMN = 2

LARGEST_VECTOR_STEP = 127
CHAIN_MAXIMUM_LINES = 24
CHAIN_HEADER_BYTES = 3
LINE_BYTES = 2
BYTES_PER_OUTPUT_LINE = 16

# The scale the picture is drawn at (one unit of a step is one unit of the picture), and the
# smallest scale a run is given: at small scales the hardware's delays (below) are a large part
# of a line, and how large differs between emulators and the real Vectrex.
FULL_SCALE = 0x7f
MINIMUM_RUN_SCALE = 44
# A line is drawn for its scale plus a few cycles, so its length is in proportion to the scale
# plus this, not to the scale alone. On the real Vectrex (as Vectrexy models it, from
# measurements of the hardware) the beam starts moving 5 cycles after the timer starts and stops
# 10 cycles after it runs out: 5 more. (MAME has 3.)
SCALE_TIME_OFFSET = 5
# Estimated costs, in CPU cycles (measured in MAME), for choosing the runs: a line takes about
# LINE_CYCLES plus its scale; each run starts from the center of the screen (a beam reset and a
# full scale move to where it starts, so that a run's small errors don't move the next run),
# about RUN_CYCLES more.
LINE_CYCLES = 100
RUN_CYCLES = 300
SCALED_CHAIN_HEADER_BYTES = 3
RUN_HEADER_BYTES = 2

WALL_GOING_DOWN = 0xd60c
WALL_GOING_UP = 0xd616

VISIBLE = True
INVISIBLE = False

# the same pieces as drawPieceFunctions in game/draw_utils.c: up to 3 shapes each (ropes are
# drawn between a short piece before and after them)
ROPE_START = 0xd74c
ROPE_END = 0xd750
SHAPE_PARTS = [
    [(0xd5f7, VISIBLE)],                                            # 00 stalactite
    [(WALL_GOING_DOWN, VISIBLE)],                                   # 01 wall going down
    [(0xd625, VISIBLE)],                                            # 02 left hand corner
    [(0xd644, VISIBLE)],                                            # 03 top right hand corner
    [(0xd654, VISIBLE)],                                            # 04 top right hand corner 2
    [(0xd663, VISIBLE)],                                            # 05 floating platform side
    [(0xd697, VISIBLE)],                                            # 06 floor going right
    [(WALL_GOING_UP, VISIBLE)],                                     # 07 wall going up
    [(0xd635, VISIBLE)],                                            # 08 corner going down left
    [(0xd6a0, VISIBLE)],                                            # 09 floor going left
    [(0xd6a9, VISIBLE)],                                            # 0a short line going down
    [(0xd6b2, VISIBLE)],                                            # 0b short line going up
] + [
    [(ROPE_START, VISIBLE), (rope, VISIBLE), (ROPE_END, VISIBLE)]   # 0c-13 ropes
    for rope in (0xd6d9, 0xd6e5, 0xd6f1, 0xd6fd, 0xd709, 0xd715, 0xd721, 0xd72d)
] + [
    [(0xd67b, VISIBLE)],                                            # 14 horizontal rope start
    [(0xd68d, VISIBLE)],                                            # 15 horizontal rope end
    [(0xd697, VISIBLE)],                                            # 16 horizontal rope
    [(0xd697, INVISIBLE)],                                          # 17 blank area going right
    [(0xd6a0, INVISIBLE)],                                          # 18 blank area going left
    [(0xd6a9, INVISIBLE)],                                          # 19 blank area going down right
    [(WALL_GOING_UP, INVISIBLE)],                                   # 1a (invisible wall piece)
]

# the title screen, then chambers 0 to 9
BACKGROUNDS = [
    ("TITLE", 0xcec4),
] + [
    ("CHAMBER %d" % chamber, address)
    for chamber, address in enumerate((0xd35e, 0xd3a0, 0xd3e4, 0xd426, 0xd467,
                                       0xd4a2, 0xd4d9, 0xd4f6, 0xd52f, 0xd561))
]

# The 8 segment orientations: whether the row is the axis that moves one step per pixel (the
# column then follows the slope), which way that axis moves, and whether the other axis goes
# down (the plotter then starts its fraction at $FF, not 0)
ROW_IS_MAJOR_AXIS = (True, False, False, True, True, False, False, True)
MAJOR_AXIS_STEP = (-1, 1, 1, 1, 1, -1, -1, -1)
MINOR_AXIS_GOES_DOWN = (False, True, False, False, True, False, True, True)


def vectrex_x(column):
    return column * UNITS_PER_COLUMN - PICTURE_COLUMNS


def vectrex_y(row):
    return PICTURE_ROWS // 2 - row


class VectorListBuilder:
    """Follows a background's segments and collects its vector list."""

    def __init__(self, rom):
        self.rom = rom
        self.row = PLOTTER_START_ROW
        self.column = PLOTTER_START_COLUMN
        # the line being collected: (what can join it, start row, start column); a segment
        # joins it with the same orientation and slope
        self.line = None
        self.chains = []            # each [start y, start x, [(y step, x step), ...]]
        self.chain_end = None       # (x, y) where the last chain ends

    def rom_byte(self, address):
        return self.rom[address - ROM_BASE_ADDRESS]

    def add_line(self, start_x, start_y, end_x, end_y):
        delta_x = end_x - start_x
        delta_y = end_y - start_y
        largest = max(abs(delta_x), abs(delta_y))
        step_count = (largest + LARGEST_VECTOR_STEP - 1) // LARGEST_VECTOR_STEP
        done_x = 0
        done_y = 0

        # the integer division rounds toward zero, as in C
        for loop in range(1, step_count + 1):
            target_x = int(delta_x * loop / step_count)
            target_y = int(delta_y * loop / step_count)
            here = (start_x + done_x, start_y + done_y)

            if (not self.chains or len(self.chains[-1][2]) >= CHAIN_MAXIMUM_LINES
                    or self.chain_end != here):
                self.chains.append([here[1], here[0], []])

            self.chains[-1][2].append((target_y - done_y, target_x - done_x))
            done_x = target_x
            done_y = target_y
            self.chain_end = (start_x + done_x, start_y + done_y)

    def finish_line(self):
        if self.line is None:
            return

        _, start_row, start_column = self.line
        self.line = None
        self.add_line(vectrex_x(start_column), vectrex_y(start_row),
                      vectrex_x(self.column), vectrex_y(self.row))

    def collect(self, join_key, visible):
        """Starts a new line at the plotter, unless what comes next carries straight on from
        the line being collected (it has the same join key)."""
        joins = self.line is not None and visible and self.line[0] == join_key
        if not joins:
            self.finish_line()
            if visible:
                self.line = (join_key, self.row, self.column)

    def move_along_segment(self, address):
        """Moves the plotter along one segment: pixel count pixels, one step at a time along the
        major axis, the minor axis following the slope in 8.8 fixed point."""
        subpixel_increment = self.rom_byte(address)
        pixel_count = self.rom_byte(address + 1)
        orientation = self.rom_byte(address + 2)

        if pixel_count == 0:
            return

        steps = pixel_count - 1
        travel = steps * subpixel_increment

        if ROW_IS_MAJOR_AXIS[orientation]:
            major = self.row
            minor = self.column
        else:
            major = self.column
            minor = self.row

        if MINOR_AXIS_GOES_DOWN[orientation]:
            minor = (((minor << 8) | 0xff) - travel) >> 8
        else:
            minor = ((minor << 8) + travel) >> 8
        minor &= 0xff
        major = (major + MAJOR_AXIS_STEP[orientation] * steps) & 0xff

        if ROW_IS_MAJOR_AXIS[orientation]:
            self.row = major
            self.column = minor
        else:
            self.column = major
            self.row = minor

    def follow_segment(self, address, visible):
        if self.rom_byte(address + 1) == 0:
            return

        subpixel_increment = self.rom_byte(address)
        orientation = self.rom_byte(address + 2)
        self.collect((orientation, subpixel_increment), visible)
        self.move_along_segment(address)

    def follow_shape(self, address, visible):
        segment_count = self.rom_byte(address)

        for loop in range(segment_count):
            self.follow_segment(address + 1 + loop * SEGMENT_BYTES, visible)

    def follow_background(self, address):
        while self.rom_byte(address) != BACKGROUND_END:
            command = self.rom_byte(address)
            shape_code = command & SHAPE_CODE_MASK
            repeat_count = 1
            if command & REPEAT_FLAG:
                address += 1
                repeat_count = self.rom_byte(address)
            address += 1

            for repeat_loop in range(repeat_count):
                for part_address, visible in SHAPE_PARTS[shape_code]:
                    self.follow_shape(part_address, visible)

        self.finish_line()

    def line_count(self):
        return sum(len(steps) for _, _, steps in self.chains)


def run_scale(steps):
    """The smallest scale that draws these steps with no multiplied step larger than the largest
    the BIOS can draw, less one for the rounding (see scaled_run_bytes); at the full scale the
    steps are not multiplied, so there is nothing to round."""
    largest = max(max(abs(step_y), abs(step_x)) for step_y, step_x in steps)
    scale = math.ceil(largest * (FULL_SCALE + SCALE_TIME_OFFSET) / (LARGEST_VECTOR_STEP - 1)) - SCALE_TIME_OFFSET
    return min(max(scale, MINIMUM_RUN_SCALE), FULL_SCALE)


def run_cycles(steps):
    return RUN_CYCLES + len(steps) * (LINE_CYCLES + run_scale(steps))


def choose_runs(steps):
    """Cuts a chain's steps into runs, keeping the estimated drawing time lowest."""
    # best[index]: the cheapest cost of drawing steps[:index], and where its last run starts
    best = [(0, 0)] + [None] * len(steps)
    for end in range(1, len(steps) + 1):
        for start in range(end):
            cost = best[start][0] + run_cycles(steps[start:end])
            if best[end] is None or cost < best[end][0]:
                best[end] = (cost, start)

    runs = []
    end = len(steps)
    while end > 0:
        start = best[end][1]
        runs.insert(0, steps[start:end])
        end = start
    return runs


def scaled_run_bytes(steps):
    """A run's bytes: its line count, its scale, then its steps multiplied up for that scale.
    Each step is rounded from where the run should be by then, so the rounding doesn't add up
    along the run."""
    scale = run_scale(steps)
    multiplier = (FULL_SCALE + SCALE_TIME_OFFSET) / (scale + SCALE_TIME_OFFSET)
    values = [len(steps), scale]
    target_y = 0
    target_x = 0
    drawn_y = 0
    drawn_x = 0
    for step_y, step_x in steps:
        target_y += step_y
        target_x += step_x
        scaled_y = round(target_y * multiplier) - drawn_y
        scaled_x = round(target_x * multiplier) - drawn_x
        assert abs(scaled_y) <= LARGEST_VECTOR_STEP and abs(scaled_x) <= LARGEST_VECTOR_STEP
        values += [scaled_y, scaled_x]
        drawn_y += scaled_y
        drawn_x += scaled_x
    return values
