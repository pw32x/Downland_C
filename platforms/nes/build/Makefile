# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile LLVM_MOS_PATH=C:/development/nes/llvm-mos-windows/llvm-mos
#
# Pass PROGNAME as a parameter to set a new rom name:
#     make -f build/Makefile PROGNAME=my_new_name

ifeq ($(LLVM_MOS_PATH),)
$(error LLVM_MOS_PATH is not set: it is the llvm-mos SDK folder)
endif

PROGNAME ?= Downland

# forward slashes, since make's shell reads a backslash as an escape
LLVM_MOS := $(subst \,/,$(LLVM_MOS_PATH))
CC       := $(LLVM_MOS)/bin/clang

SOURCE_DIR    := source
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
OUT           := out

CFLAGS  := -target mos-nes-nrom -Oz -g -gdwarf-4 -Wall -Wextra -std=c23 \
           -DNES -DFIXED_PLAYER_SLOT -DCLEAN_BACKGROUND_FROM_TILES \
           -I. -I$(SOURCE_DIR) -I$(GENERATED_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) $(EXTRA_CFLAGS)
LDFLAGS := -g -gdwarf-4 -Wall -Wextra -Werror -Wl,-Map,$(OUT)/$(PROGNAME).map \
           -L$(LLVM_MOS)/mos-platform/nes/lib

# made by build\generate.bat
GENERATED_HEADERS := $(wildcard $(GENERATED_DIR)/*.h)
# chr-rom.s includes the tileset, so it rebuilds when the tileset changes
CHR_FILE := $(GENERATED_DIR)/downlandTileset.chr

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS := $(wildcard $(SOURCE_DIR)/*.h $(GAME_SRC_DIR)/*.h $(ROOMS_SRC_DIR)/*.h) \
           $(GENERATED_HEADERS) build/Makefile

SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.o,$(wildcard $(SOURCE_DIR)/*.c))
ASM_OBJS       := $(patsubst $(SOURCE_DIR)/%.s,$(OUT)/source/%.o,$(wildcard $(SOURCE_DIR)/*.s))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.o,$(wildcard $(GENERATED_DIR)/*.c))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.o,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.o,$(wildcard $(ROOMS_SRC_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(ASM_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(GENERATED_OBJS)

all: $(OUT)/$(PROGNAME).nes

$(OUT)/source/%.o: $(SOURCE_DIR)/%.c $(HEADERS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/source/%.o: $(SOURCE_DIR)/%.s $(CHR_FILE) $(HEADERS)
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

$(OUT)/$(PROGNAME).nes: $(OBJS)
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) $(OBJS) $(LDFLAGS) -lneslib -lnesdoug -lfamitone2 -o $@

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
