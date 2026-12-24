# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile NABU_COMPILER=C:/development/NABU/z88dk
#
# Pass PROGNAME as a parameter to set a new rom name:
#     make -f build/Makefile PROGNAME=my_new_name
#
# A real NABU, and the Marduk emulator, boots segment 000001, so the rom is copied there as well.

ifeq ($(NABU_COMPILER),)
$(error NABU_COMPILER is not set: it is z88dk's root folder)
endif

PROGNAME ?= Downland

# forward slashes, since make's shell reads a backslash as an escape
Z88DK := $(subst \,/,$(NABU_COMPILER))
CC    := $(Z88DK)/bin/zcc
export ZCCCFG := $(Z88DK)/lib/config
# sdcc, because z88dk's own compiler makes far worse code
MACHINE := +nabu -compiler=sdcc

SOURCE_DIR    := source
# the NABU's own sound code, next to the shared player
HARDWARE_SOUND_DIR := source/sound
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
# the sound effects' player, shared with the other Z80 AY ports
SOUND_PLAYER_DIR := ../shared/sound_8bit/ay/player
OUT           := out

# ENABLE_CLEAN_BACKGROUND_DRAW: the NABU has enough ram to draw into a clean background buffer
CFLAGS  := $(MACHINE) -vn -SO3 -Cs--opt-code-speed -DENABLE_CLEAN_BACKGROUND_DRAW -DFIXED_PLAYER_SLOT \
           -I$(SOURCE_DIR) -I$(GENERATED_DIR) -I$(GAME_SRC_DIR) -I$(SOUND_PLAYER_DIR) $(EXTRA_CFLAGS)
# the ram variables land in the rom as a bss section, so the pragma moves them to their own file
LDFLAGS := $(MACHINE) -vn -m -pragma-define:__crt_org_bss=0xB800

# made by build\generate.bat
GENERATED_HEADERS := $(wildcard $(GENERATED_DIR)/*.h)

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS := $(wildcard $(SOURCE_DIR)/*.h $(HARDWARE_SOUND_DIR)/*.h $(GAME_SRC_DIR)/*.h $(ROOMS_SRC_DIR)/*.h \
                      $(SOUND_PLAYER_DIR)/*.h) $(GENERATED_HEADERS) build/Makefile

SOURCE_OBJS       := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.o,$(wildcard $(SOURCE_DIR)/*.c $(HARDWARE_SOUND_DIR)/*.c))
GENERATED_OBJS    := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.o,$(wildcard $(GENERATED_DIR)/*.c))
GAME_OBJS         := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.o,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS        := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.o,$(wildcard $(ROOMS_SRC_DIR)/*.c))
SOUND_PLAYER_OBJS := $(patsubst $(SOUND_PLAYER_DIR)/%.c,$(OUT)/sound_player/%.o,$(wildcard $(SOUND_PLAYER_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(GENERATED_OBJS) $(SOUND_PLAYER_OBJS)

all: $(OUT)/$(PROGNAME).nabu

$(OUT)/source/%.o: $(SOURCE_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/generated/%.o: $(GENERATED_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/%.o: $(GAME_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/rooms/%.o: $(ROOMS_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/sound_player/%.o: $(SOUND_PLAYER_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(PROGNAME).nabu: $(OBJS)
	$(CC) $(LDFLAGS) $(OBJS) -o $(OUT)/$(PROGNAME) -create-app
	cp $@ $(OUT)/000001.nabu
	cp $(OUT)/000001.nabu "C:\NABU Segments"

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
