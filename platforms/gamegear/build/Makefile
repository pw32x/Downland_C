#change to your preferred name
#pass the PROGNAME name as a parameter to set a new rom name. "make PROGNAME=my_new_name"
PROGNAME?=Downland

ifeq ($(DEVKITSMS_PATH),)
$(error Environment variable DEVKITSMS_PATH is not set)
endif

ifeq ($(SDCC_PATH),)
$(error Environment variable SDCC_PATH is not set)
endif

DEVKITSMS_BASE=$(DEVKITSMS_PATH)

CC=$(SDCC_PATH)/bin/sdcc
IHX2SMS=$(DEVKITSMS_BASE)/ihx2sms/Linux/ihx2sms
SMSLIB_BASE=$(DEVKITSMS_BASE)/SMSlib
PSGLIB_BASE=$(DEVKITSMS_BASE)/PSGlib
SMSLIB_INCDIR=$(SMSLIB_BASE)/src
PSGLIB_INCDIR=$(PSGLIB_BASE)/src
PEEP_RULES=$(SMSLIB_BASE)/src/peep-rules.txt
CRT0=$(DEVKITSMS_BASE)/crt0/crt0_sms.rel
SMSLIB_LIB=$(SMSLIB_BASE)/SMSlib_GG.lib          # Use distributed lib
PSGLIB_LIB=$(PSGLIB_BASE)/PSGlib.lib          # Use distributed lib
#SMSLIB_LIB=$(SMSLIB_BASE)/src/SMSlib.lib      # Use locally compiled lib

CFLAGS=-mz80 -DFIXED_PLAYER_SLOT -DDROP_FALL_TABLE -DCLEAN_BACKGROUND_FROM_TILES -DCLEAN_BACKGROUND_TILE_MAP_16_BIT -I$(SMSLIB_INCDIR) -I$(PSGLIB_INCDIR) -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(GAME_SRC_DIR) -I$(GAME_ROOMS_SRC_DIR) --peep-file $(PEEP_RULES) \
		--opt-code-speed --peep-asm \
		 -DTARGET_GG

LDFLAGS=-mz80 --no-std-crt0 --data-loc 0xC000

SOURCE_DIR = source
GENERATED_DIR = generated

# New source locations for game code
GAME_SRC_DIR   = ../../game_8bit
GAME_ROOMS_SRC_DIR = ../../game_8bit/rooms

GENERATED_TILE_MAPS_DIR = generated/tile_maps
GENERATED_SPRITES_DIR = generated/sprites

# A 48 KB cartridge that never switches banks: $0000-$BFFF is all there all the time. The ROM
# header has to sit at $7FF0 and the linker can't skip over it, so everything doesn't fit in
# one run. The chambers' tile maps go after the header at $8000, everything else before it.
CHAMBER_MAPS_ADDRESS = 0x8000

OUTPUT_DIR = out

SOURCE_OUTPUT_DIR = $(OUTPUT_DIR)/$(SOURCE_DIR)
GENERATED_OUTPUT_DIR = $(OUTPUT_DIR)/$(GENERATED_DIR)
GENERATED_TILE_MAPS_OUTPUT_DIR = $(OUTPUT_DIR)/$(GENERATED_TILE_MAPS_DIR)
GENERATED_SPRITES_OUTPUT_DIR = $(OUTPUT_DIR)/$(GENERATED_SPRITES_DIR)
GAME_OUTPUT_DIR   = $(OUTPUT_DIR)/$(SOURCE_DIR)/game
ROOMS_OUTPUT_DIR  = $(OUTPUT_DIR)/$(SOURCE_DIR)/game/rooms

# collect sources
CS					= $(wildcard $(SOURCE_DIR)/*.c)
GENERATED_CS		= $(wildcard $(GENERATED_DIR)/*.c)
GENERATED_TILE_MAPS_CS  = $(wildcard $(GENERATED_TILE_MAPS_DIR)/*.c)
GENERATED_SPRITES_CS  = $(wildcard $(GENERATED_SPRITES_DIR)/*.c)
GAME_CS				= $(wildcard $(GAME_SRC_DIR)/*.c)
ROOMS_CS			= $(wildcard $(GAME_ROOMS_SRC_DIR)/*.c)

# map sources to objects
SOURCE_OBJS				= $(patsubst $(SOURCE_DIR)/%.c,$(SOURCE_OUTPUT_DIR)/%.rel,$(CS))
GENERATED_OBJS			= $(patsubst $(GENERATED_DIR)/%.c,$(GENERATED_OUTPUT_DIR)/%.rel,$(GENERATED_CS))
GENERATED_TILE_MAPS_OBJS	= $(patsubst $(GENERATED_TILE_MAPS_DIR)/%.c,$(GENERATED_TILE_MAPS_OUTPUT_DIR)/%.rel,$(GENERATED_TILE_MAPS_CS))
GENERATED_SPRITES_OBJS	= $(patsubst $(GENERATED_SPRITES_DIR)/%.c,$(GENERATED_SPRITES_OUTPUT_DIR)/%.rel,$(GENERATED_SPRITES_CS))
GAME_OBJS				= $(patsubst $(GAME_SRC_DIR)/%.c,$(GAME_OUTPUT_DIR)/%.rel,$(GAME_CS))
ROOMS_OBJS				= $(patsubst $(GAME_ROOMS_SRC_DIR)/%.c,$(ROOMS_OUTPUT_DIR)/%.rel,$(ROOMS_CS))

OBJS = $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) \
       $(GENERATED_TILE_MAPS_OBJS) $(GENERATED_SPRITES_OBJS)

# the chambers' tile maps, which go after the ROM header
CHAMBER_MAPS_OBJS = $(filter $(GENERATED_TILE_MAPS_OUTPUT_DIR)/chamber%,$(GENERATED_TILE_MAPS_OBJS))
$(CHAMBER_MAPS_OBJS): PLACEMENT_FLAGS = --constseg CHAMBER_MAPS

all: directories $(OUTPUT_DIR)/$(PROGNAME).gg

directories:
	mkdir -p $(SOURCE_OUTPUT_DIR)
	mkdir -p $(GENERATED_OUTPUT_DIR)
	mkdir -p $(GENERATED_TILE_MAPS_OUTPUT_DIR)
	mkdir -p $(GENERATED_SPRITES_OUTPUT_DIR)
	mkdir -p $(GAME_OUTPUT_DIR)
	mkdir -p $(ROOMS_OUTPUT_DIR)

# compile rules
$(SOURCE_OUTPUT_DIR)/%.rel: $(SOURCE_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(GENERATED_OUTPUT_DIR)/%.rel: $(GENERATED_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(GENERATED_TILE_MAPS_OUTPUT_DIR)/%.rel: $(GENERATED_TILE_MAPS_DIR)/%.c
	$(CC) $(CFLAGS) $(PLACEMENT_FLAGS) -c $< -o $@

$(GENERATED_SPRITES_OUTPUT_DIR)/%.rel: $(GENERATED_SPRITES_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(GAME_OUTPUT_DIR)/%.rel: $(GAME_SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(ROOMS_OUTPUT_DIR)/%.rel: $(GAME_ROOMS_SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_DIR)/$(PROGNAME).ihx: $(OBJS)
	$(CC) -o $@ $(LDFLAGS) \
	-Wl-b_CHAMBER_MAPS=$(CHAMBER_MAPS_ADDRESS) \
	$(CRT0) $(SMSLIB_LIB) $(PSGLIB_LIB) $^

$(OUTPUT_DIR)/$(PROGNAME).gg: $(OUTPUT_DIR)/$(PROGNAME).ihx
	$(IHX2SMS) $< $@

clean:
	rm -f $(SOURCE_OUTPUT_DIR)/*.rel
	rm -f $(SOURCE_OUTPUT_DIR)/*.asm
	rm -f $(SOURCE_OUTPUT_DIR)/*.sym
	rm -f $(SOURCE_OUTPUT_DIR)/*.lst
	rm -f $(GENERATED_OUTPUT_DIR)/*.rel
	rm -f $(GENERATED_OUTPUT_DIR)/*.asm
	rm -f $(GENERATED_OUTPUT_DIR)/*.sym
	rm -f $(GENERATED_OUTPUT_DIR)/*.lst
	rm -f $(GENERATED_TILE_MAPS_OUTPUT_DIR)/*.rel
	rm -f $(GENERATED_TILE_MAPS_OUTPUT_DIR)/*.asm
	rm -f $(GENERATED_TILE_MAPS_OUTPUT_DIR)/*.sym
	rm -f $(GENERATED_TILE_MAPS_OUTPUT_DIR)/*.lst
	rm -f $(GENERATED_SPRITES_OUTPUT_DIR)/*.rel
	rm -f $(GENERATED_SPRITES_OUTPUT_DIR)/*.asm
	rm -f $(GENERATED_SPRITES_OUTPUT_DIR)/*.sym
	rm -f $(GENERATED_SPRITES_OUTPUT_DIR)/*.lst
	rm -f $(GAME_OUTPUT_DIR)/*.rel
	rm -f $(GAME_OUTPUT_DIR)/*.asm
	rm -f $(GAME_OUTPUT_DIR)/*.sym
	rm -f $(GAME_OUTPUT_DIR)/*.lst
	rm -f $(ROOMS_OUTPUT_DIR)/*.rel
	rm -f $(ROOMS_OUTPUT_DIR)/*.asm
	rm -f $(ROOMS_OUTPUT_DIR)/*.sym
	rm -f $(ROOMS_OUTPUT_DIR)/*.lst
	rm -f $(OUTPUT_DIR)/*.ihx
	rm -f $(OUTPUT_DIR)/*.noi
	rm -f $(OUTPUT_DIR)/*.lk
	rm -f $(OUTPUT_DIR)/*.map
	rm -f $(OUTPUT_DIR)/*.sms
	rm -f $(OUTPUT_DIR)/*.gg

# When a linking error occurs, sdcc returns an error and make fails. However
# a .ihx output file still gets created. This leads to make thinking that the .ihx
# file is up to date the next time it runs... This forces linking to take place
# every time make is called.
.PHONY: $(PROGNAME).ihx directories
