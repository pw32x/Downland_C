# run from build\build_5200.bat and build_atari8bit.bat, or from the port's folder:
#     make -f build/Makefile MACHINE=atari5200 ATARI8BIT_TOOLS=C:/development/atari8bit
#
# MACHINE: atari5200 or atari800
# EXTRA_CFLAGS: more compiler options

ifeq ($(ATARI8BIT_TOOLS),)
$(error ATARI8BIT_TOOLS is not set: it is the folder holding llvm-mos\ and altirra\)
endif

MACHINE   ?= atari5200
PROGNAME  ?= Downland
PYTHON    ?= python

LLVM_MOS := $(subst \,/,$(ATARI8BIT_TOOLS))/llvm-mos
CC       := $(LLVM_MOS)/bin/clang

SOURCE_DIR    := source
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
OUT           := out/$(MACHINE)

ifeq ($(MACHINE),atari5200)
MACHINE_DEFINES := -DATARI5200 -DENABLE_CLEAN_BACKGROUND_DRAW
LINKER_SCRIPT   := build/atari5200.ld
CARTRIDGE_TYPE  := atari5200
CARTRIDGE_NAME  := dl_5200
else ifeq ($(MACHINE),atari800)
MACHINE_DEFINES := -DATARI800 -DENABLE_CLEAN_BACKGROUND_DRAW
LINKER_SCRIPT   := build/atari800.ld
CARTRIDGE_TYPE  := megacart64
# the 400 is the smallest machine it runs on
CARTRIDGE_NAME  := dl_a400
BANK_COUNT      := 4
else
$(error Unknown MACHINE '$(MACHINE)': it is atari5200 or atari800)
endif

# llvm-mos's atari targets have their own memory maps, so build for a plain 6502
CFLAGS := --config $(LLVM_MOS)/bin/mos-common.cfg -mcpu=mos6502 -DFIXED_PLAYER_SLOT \
          -Os -std=c23 -Wall -Wextra $(MACHINE_DEFINES) \
          -I$(SOURCE_DIR) -I$(GENERATED_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) $(EXTRA_CFLAGS)
# the assembly goes through the C preprocessor to share constants with the C code
ASFLAGS := --config $(LLVM_MOS)/bin/mos-common.cfg -mcpu=mos6502 -x assembler-with-cpp \
           $(MACHINE_DEFINES) -I$(SOURCE_DIR) -I$(GENERATED_DIR)
LDFLAGS := -mlto-zp=192 -T $(LINKER_SCRIPT) -linit-stack -lcopy-data -lzero-bss -lexit-loop
READELF := $(LLVM_MOS)/bin/llvm-readelf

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

all: $(OUT)/$(CARTRIDGE_NAME).car

$(SOUND_FILES) &: $(wildcard $(SOUNDS_DIR)/*.wav) tools/make_pokey_sounds.py
	$(PYTHON) tools/make_pokey_sounds.py $(SOUNDS_DIR) $(GENERATED_DIR)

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

# code that doesn't run every frame is built for size to fit the 5200's 32 KB.
# at -Os the room drawing alone is about 4 KB bigger
SIZE_OPTIMIZED_GAME_FILES := draw_utils game titlescreen getready transitions rooms string_utils
$(foreach name,$(SIZE_OPTIMIZED_GAME_FILES),$(eval $(OUT)/game/$(name).o: CFLAGS += -Oz))
$(foreach name,$(SIZE_OPTIMIZED_GAME_FILES),$(eval $(OUT)/game/rooms/$(name).o: CFLAGS += -Oz))
$(OUT)/game/rooms/%.o: $(ROOMS_SRC_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

ifeq ($(MACHINE),atari800)

# linked twice. the first link is for assign_banks.py to work out the banks,
# the second puts everything there. then assign_banks.py checks nothing crosses banks
ANALYSIS_LAYOUT_DIR := build/analysis_layout
ANALYSIS_OUT        := $(OUT)/analysis
BANK_LAYOUT_DIR     := $(OUT)/bank_layout
BANK_LAYOUT_FILES   := $(BANK_LAYOUT_DIR)/bank_layout.ld $(BANK_LAYOUT_DIR)/bank_sections.ld

$(ANALYSIS_OUT)/$(PROGNAME).bin: $(OBJS) $(LINKER_SCRIPT) $(wildcard $(ANALYSIS_LAYOUT_DIR)/*.ld)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -Wl,--emit-relocs -Wl,-L,$(ANALYSIS_LAYOUT_DIR) -Wl,-Map,$(ANALYSIS_OUT)/$(PROGNAME).map -o $@

$(BANK_LAYOUT_FILES) &: $(ANALYSIS_OUT)/$(PROGNAME).bin tools/assign_banks.py
	READELF=$(READELF) $(PYTHON) tools/assign_banks.py layout $(ANALYSIS_OUT)/$(PROGNAME).bin.elf $(ANALYSIS_OUT)/$(PROGNAME).map $(BANK_COUNT) $(BANK_LAYOUT_DIR)

$(OUT)/$(PROGNAME).bin: $(OBJS) $(LINKER_SCRIPT) $(BANK_LAYOUT_FILES)
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -Wl,--emit-relocs -Wl,-L,$(BANK_LAYOUT_DIR) -Wl,-Map,$(OUT)/$(PROGNAME).map -o $@
	READELF=$(READELF) $(PYTHON) tools/assign_banks.py check $@.elf $(OUT)/$(PROGNAME).map

else

$(OUT)/$(PROGNAME).bin: $(OBJS) $(LINKER_SCRIPT)
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -Wl,-Map,$(OUT)/$(PROGNAME).map -o $@

endif

$(OUT)/$(CARTRIDGE_NAME).car: $(OUT)/$(PROGNAME).bin tools/make_car.py
	$(PYTHON) tools/make_car.py $(CARTRIDGE_TYPE) $< $@

clean:
	rm -rf out

.PHONY: all clean

# so a failed check runs again next time
.DELETE_ON_ERROR:
