# MSX1 build for Downland_C (SDCC 4.6 + a small ROM packer).
# Run build.bat (it puts SDCC on the path from MSX_TOOLS first), or from this folder's parent:
#     make -f build/Makefile
#
# Pass PROGNAME as a parameter to set a new rom name:
#     make -f build/Makefile PROGNAME=my_new_name

PROGNAME ?= Downland_msx
CC       := sdcc
PYTHON   ?= python

SOURCE_DIR    := source
HARDWARE_DIR  := source/msx_hw
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
# the sound effects' player, shared with the other Z80 AY ports
SOUND_PLAYER_DIR := ../shared/sound_8bit/ay/player
OUT           := out

# A plain 32 KB cartridge: the code and data run from $4010 (after the 16 byte
# cartridge header) to $BFFF.

CFLAGS  := -mz80 -DFIXED_PLAYER_SLOT -DCLEAN_BACKGROUND_FROM_TILES --opt-code-size --peep-file build/peep-rules.txt \
           -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(HARDWARE_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) -I$(SOUND_PLAYER_DIR)
LDFLAGS := -mz80 --no-std-crt0 --code-loc 0x4010 --data-loc 0xC000

# made by build\generate.bat
GENERATED_HEADERS := $(wildcard $(GENERATED_DIR)/*.h)

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS := $(wildcard $(SOURCE_DIR)/*.h $(HARDWARE_DIR)/*.h $(GAME_SRC_DIR)/*.h $(ROOMS_SRC_DIR)/*.h \
                      $(SOUND_PLAYER_DIR)/*.h) $(GENERATED_HEADERS) build/Makefile

CRT0 := $(OUT)/crt0_msx.rel
SOUND := $(OUT)/psgdac.rel

SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.rel,$(wildcard $(SOURCE_DIR)/*.c) $(wildcard $(HARDWARE_DIR)/*.c))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/*.c))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.rel,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.rel,$(wildcard $(ROOMS_SRC_DIR)/*.c))
SOUND_PLAYER_OBJS := $(patsubst $(SOUND_PLAYER_DIR)/%.c,$(OUT)/sound/%.rel,$(wildcard $(SOUND_PLAYER_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(SOUND_PLAYER_OBJS)

all: $(OUT)/$(PROGNAME).rom

# sdasz80 writes the object file next to the source, so assemble a copy in the output folder
$(CRT0): $(HARDWARE_DIR)/crt0_msx.s
	@mkdir -p $(dir $@)
	cp $< $(OUT)/crt0_msx.s
	sdasz80 -g -o $(OUT)/crt0_msx.s

$(SOUND): $(HARDWARE_DIR)/psgdac.s
	@mkdir -p $(dir $@)
	cp $< $(OUT)/psgdac.s
	sdasz80 -g -o $(OUT)/psgdac.s

$(OUT)/source/%.rel: $(SOURCE_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/generated/%.rel: $(GENERATED_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/%.rel: $(GAME_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/rooms/%.rel: $(ROOMS_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/sound/%.rel: $(SOUND_PLAYER_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(PROGNAME).ihx: $(CRT0) $(SOUND) $(OBJS)
	$(CC) -o $@ $(LDFLAGS) $(CRT0) $(SOUND) $(OBJS)

$(OUT)/$(PROGNAME).rom: $(OUT)/$(PROGNAME).ihx tools/ihx2msx.py
	$(PYTHON) tools/ihx2msx.py $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
