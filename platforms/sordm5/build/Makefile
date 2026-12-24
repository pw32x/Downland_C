# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile M5_SDCC_PATH=C:/development/msx/sdcc
#
# M5_SDCC_PATH is the SDCC 4.6 folder. 4.6 makes the game about 150 bytes smaller than the 4.3.0
# the other SDCC ports use.

ifeq ($(M5_SDCC_PATH),)
$(error M5_SDCC_PATH is not set: it is the SDCC 4.6 folder)
endif

PROGNAME  ?= downland_m5
PYTHON    ?= python -B
SDCC      := $(subst \,/,$(M5_SDCC_PATH))
CC        := $(SDCC)/bin/sdcc
AS        := $(SDCC)/bin/sdasz80

SOURCE_DIR    := source
GENERATED_DIR := generated
GAME_SRC_DIR  := game_m5
ROOMS_SRC_DIR := game_m5/rooms
SOUND_DIR     := ../shared/sound_8bit/sn76489
SOUND_PLAYER_DIR := $(SOUND_DIR)/player
OUT           := out

# The cartridge is at $2000: its 5 byte header, then the code and data. The RAM is $7000-$7FFF:
# the interrupt vector table at $7000, the variables from $7008 and the stack at the top.
CFLAGS  = -mz80 --opt-code-size --peep-file build/peep-rules.txt $(ALLOCATION_SEARCH) \
          -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) \
          -I$(SOUND_DIR) -I$(SOUND_PLAYER_DIR) $(EXTRA_CFLAGS)
LDFLAGS := -mz80 --no-std-crt0 --code-loc 0x2005 --data-loc 0x7008

# made by build\generate.bat
GENERATED_HEADERS := $(wildcard $(GENERATED_DIR)/*.h)

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS := $(wildcard $(SOURCE_DIR)/*.h $(GAME_SRC_DIR)/*.h $(ROOMS_SRC_DIR)/*.h \
                      $(SOUND_DIR)/*.h $(SOUND_PLAYER_DIR)/*.h) $(GENERATED_HEADERS) build/Makefile

CRT0 := $(OUT)/crt0_m5.rel

# draw_utils.c draws into a framebuffer, which the M5 hasn't got
GAME_SOURCES := $(filter-out $(GAME_SRC_DIR)/draw_utils.c,$(wildcard $(GAME_SRC_DIR)/*.c))

SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.rel,$(wildcard $(SOURCE_DIR)/*.c))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/*.c))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.rel,$(GAME_SOURCES))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.rel,$(wildcard $(ROOMS_SRC_DIR)/*.c))
SOUND_OBJS     := $(patsubst $(SOUND_DIR)/%.c,$(OUT)/sound/%.rel,$(wildcard $(SOUND_DIR)/*.c $(SOUND_PLAYER_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(SOUND_OBJS)

# SDCC's register allocator finds smaller code for these with a deeper search (the cartridge is
# 16 KB); for the others it finds the same code, or larger
DEEP_SEARCH_OBJS := $(OUT)/source/room_map.rel $(OUT)/source/main.rel $(OUT)/sound/player/sound_player.rel \
                    $(OUT)/game/player.rel $(OUT)/game/player_collisions.rel \
                    $(OUT)/game/physics_utils.rel $(OUT)/game/string_utils.rel \
                    $(OUT)/game/drops_manager.rel $(OUT)/game/bird.rel \
                    $(OUT)/game/rooms/chambers.rel
$(DEEP_SEARCH_OBJS): ALLOCATION_SEARCH := --max-allocs-per-node 200000

all: $(OUT)/$(PROGNAME).rom

# sdasz80 writes the object file next to the source, so assemble a copy in the output folder
$(CRT0): $(SOURCE_DIR)/crt0_m5.s
	@mkdir -p $(dir $@)
	cp $< $(OUT)/crt0_m5.s
	$(AS) -g -o $(OUT)/crt0_m5.s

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

$(OUT)/sound/%.rel: $(SOUND_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(PROGNAME).ihx: $(CRT0) $(OBJS)
	$(CC) -o $@ $(LDFLAGS) $(CRT0) $(OBJS)

$(OUT)/$(PROGNAME).rom: $(OUT)/$(PROGNAME).ihx tools/make_m5_rom.py
	$(PYTHON) tools/make_m5_rom.py $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
