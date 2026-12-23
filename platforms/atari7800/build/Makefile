# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile ATARI7800_TOOLS=C:/development/atari7800
#
# EXTRA_CFLAGS: more compiler options, e.g. EXTRA_CFLAGS=-DSHOW_CPU_TIME_COLORS
# EXTRA_LDFLAGS: more linker options, for MEASURE_FRAME_TIME in main.c

ifeq ($(ATARI7800_TOOLS),)
$(error ATARI7800_TOOLS is not set: it is the folder holding llvm-mos\ and a7800\)
endif

PROGNAME  ?= downland
PYTHON    ?= python

LLVM_MOS := $(subst \,/,$(ATARI7800_TOOLS))/llvm-mos
CC       := $(LLVM_MOS)/bin/clang

SOURCE_DIR    := source
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
OUT           := out

# llvm-mos has no 7800 target, so build for a plain 6502
CFLAGS := --config $(LLVM_MOS)/bin/mos-common.cfg -mcpu=mos6502 -DFIXED_PLAYER_SLOT -DCLEAN_BACKGROUND_FROM_PORT \
          -Os -std=c23 -Wall -Wextra \
          -I$(SOURCE_DIR) -I$(GENERATED_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) $(EXTRA_CFLAGS)
# the assembly goes through the C preprocessor to share constants with the C code
ASFLAGS := --config $(LLVM_MOS)/bin/mos-common.cfg -mcpu=mos6502 -x assembler-with-cpp \
           -I$(SOURCE_DIR) -I$(GENERATED_DIR)
LDFLAGS := -mlto-zp=158 -T build/link.ld -Wl,-Map,$(OUT)/$(PROGNAME).map \
           -linit-stack -lcopy-data -lzero-bss -lexit-loop $(EXTRA_LDFLAGS)

SOUND_FILES     := $(GENERATED_DIR)/sound_effects.h $(GENERATED_DIR)/sound_effects.c
SOUNDS_DIR      := $(GENERATED_DIR)/sounds

# made by build\generate.bat, and the sounds by the rule below
GENERATED_CS      := $(sort $(wildcard $(GENERATED_DIR)/*.c) $(filter %.c,$(SOUND_FILES)))
GENERATED_HEADERS := $(sort $(wildcard $(GENERATED_DIR)/*.h) $(filter %.h,$(SOUND_FILES)))

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS        := $(wildcard $(SOURCE_DIR)/*.h) $(GENERATED_HEADERS) build/Makefile
SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.o,$(wildcard $(SOURCE_DIR)/*.c))
ASM_OBJS       := $(patsubst $(SOURCE_DIR)/%.s,$(OUT)/source/%.o,$(wildcard $(SOURCE_DIR)/*.s))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.o,$(GENERATED_CS))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.o,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.o,$(wildcard $(ROOMS_SRC_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(ASM_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS)

all: $(OUT)/$(PROGNAME).a78

$(SOUND_FILES) &: $(wildcard $(SOUNDS_DIR)/*.wav) tools/make_tia_sounds.py
	$(PYTHON) tools/make_tia_sounds.py $(SOUNDS_DIR) $(GENERATED_DIR)

$(OUT)/source/%.o: $(SOURCE_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# the preprocessor needs a temp folder, and some makes don't pass TMP on
$(OUT)/source/%.o: $(SOURCE_DIR)/%.s $(HEADERS)
	@mkdir -p $(dir $@)
	TMP=$(dir $@) $(CC) $(ASFLAGS) -c $< -o $@

$(OUT)/generated/%.o: $(GENERATED_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/%.o: $(GAME_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/rooms/%.o: $(ROOMS_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(PROGNAME).bin: $(OBJS) build/link.ld
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -o $@

$(OUT)/$(PROGNAME).a78: $(OUT)/$(PROGNAME).bin tools/make_a78.py
	$(PYTHON) tools/make_a78.py $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
