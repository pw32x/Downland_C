# MSX1 build for Downland_C (SDCC 4.6 + a small ASCII16 ROM packer).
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
OUT           := out

# The always visible code lives at $4000 (after the 16 byte cartridge header)
# and the static room geometry and graphics are in ROM banks 2 to 8, shown at
# $8000 one at a time (ASCII16 mapper).
BANKS := 2 3 4 5 6 7 8

CFLAGS  := -mz80 -DFIXED_PLAYER_SLOT --opt-code-size --peep-file build/peep-rules.txt \
           -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(HARDWARE_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR)
LDFLAGS := -mz80 --no-std-crt0 --code-loc 0x4010 --data-loc 0xC000 \
           $(foreach b,$(BANKS),-Wl-b_BANK$(b)=0x8000)

CRT0 := $(OUT)/crt0_msx.rel
SOUND := $(OUT)/psgdac.rel

SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.rel,$(wildcard $(SOURCE_DIR)/*.c) $(wildcard $(HARDWARE_DIR)/*.c))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/*.c))
BANK_OBJS      := $(foreach b,$(BANKS),$(patsubst $(GENERATED_DIR)/bank$(b)/%.c,$(OUT)/generated/bank$(b)/%.rel,$(wildcard $(GENERATED_DIR)/bank$(b)/*.c)))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.rel,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.rel,$(wildcard $(ROOMS_SRC_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(BANK_OBJS)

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

$(OUT)/source/%.rel: $(SOURCE_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/generated/%.rel: $(GENERATED_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

# the data in generated/bankN goes into the ROM bank with that number
define BANK_RULE
$(OUT)/generated/bank$(1)/%.rel: $(GENERATED_DIR)/bank$(1)/%.c
	@mkdir -p $$(dir $$@)
	$(CC) $(CFLAGS) --constseg BANK$(1) -c $$< -o $$@
endef
$(foreach b,$(BANKS),$(eval $(call BANK_RULE,$(b))))

$(OUT)/game/%.rel: $(GAME_SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/game/rooms/%.rel: $(ROOMS_SRC_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -c $< -o $@

$(OUT)/$(PROGNAME).ihx: $(CRT0) $(SOUND) $(OBJS)
	$(CC) -o $@ $(LDFLAGS) $(CRT0) $(SOUND) $(OBJS)

$(OUT)/$(PROGNAME).rom: $(OUT)/$(PROGNAME).ihx tools/ihx2msx.py
	$(PYTHON) tools/ihx2msx.py $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean
