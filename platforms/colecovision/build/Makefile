#change to your preferred name
#pass the PROGNAME name as a parameter to set a new rom name. "make PROGNAME=my_new_name"
PROGNAME?=Downland

ifeq ($(DEVKITSMS_PATH),)
$(error Environment variable DEVKITSMS_PATH is not set)
endif

ifeq ($(SDCC_PATH),)
$(error Environment variable SDCC_PATH is not set)
endif

# forward slashes, since make's shell reads a backslash as an escape
DEVKITSMS_BASE=$(subst \,/,$(DEVKITSMS_PATH))
SDCC_BASE=$(subst \,/,$(SDCC_PATH))

CC=$(SDCC_BASE)/bin/sdcc
MAKEBIN=$(SDCC_BASE)/bin/makebin
SGLIB_BASE=$(DEVKITSMS_BASE)/SGlib
SMSLIB_BASE=$(DEVKITSMS_BASE)/SMSlib
SGLIB_INCDIR=$(SGLIB_BASE)/src
PEEP_RULES=$(SMSLIB_BASE)/src/peep-rules.txt
CRT0=$(DEVKITSMS_BASE)/crt0/crt0_cv.rel 
SGLIB_LIB=$(SGLIB_BASE)/SGlib_CV.lib          # Use distributed lib

CFLAGS=-mz80 -DFIXED_PLAYER_SLOT -DCLEAN_BACKGROUND_FROM_TILES -I$(SGLIB_INCDIR) -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(GAME_SRC_DIR) -I$(GAME_ROOMS_SRC_DIR) -I$(SOUNDS_DIR) -I$(SOUNDS_PLAYER_DIR) -DTARGET_CV --peep-file $(PEEP_RULES) --opt-code-size --peep-asm

#--opt-code-speed --peep-asm --fomit-frame-pointer --max-allocs-per-node 200000

LDFLAGS=-mz80 --no-std-crt0 --data-loc 0x6000 --code-loc 0x8080

SOURCE_DIR = source
GENERATED_DIR = generated

# New source locations for game code
GAME_SRC_DIR   = ../../game_8bit
GAME_ROOMS_SRC_DIR = ../../game_8bit/rooms

# the sound effects and their player, shared with the other SN76489 ports
SOUNDS_DIR = ../shared/sound_8bit/sn76489
SOUNDS_PLAYER_DIR = $(SOUNDS_DIR)/player

OUTPUT_DIR = out

SOURCE_OUTPUT_DIR = $(OUTPUT_DIR)/$(SOURCE_DIR)
GENERATED_OUTPUT_DIR = $(OUTPUT_DIR)/$(GENERATED_DIR)
SOUNDS_OUTPUT_DIR = $(OUTPUT_DIR)/sounds
GAME_OUTPUT_DIR   = $(OUTPUT_DIR)/$(SOURCE_DIR)/game
ROOMS_OUTPUT_DIR  = $(OUTPUT_DIR)/$(SOURCE_DIR)/game/rooms

# collect sources
CS					= $(wildcard $(SOURCE_DIR)/*.c)
GENERATED_CS		= $(wildcard $(GENERATED_DIR)/*.c)
SOUNDS_CS			= $(wildcard $(SOUNDS_DIR)/*.c) $(wildcard $(SOUNDS_PLAYER_DIR)/*.c)
GAME_CS				= $(wildcard $(GAME_SRC_DIR)/*.c)
ROOMS_CS			= $(wildcard $(GAME_ROOMS_SRC_DIR)/*.c)

# map sources to objects
SOURCE_OBJS				= $(patsubst $(SOURCE_DIR)/%.c,$(SOURCE_OUTPUT_DIR)/%.rel,$(CS))
GENERATED_OBJS			= $(patsubst $(GENERATED_DIR)/%.c,$(GENERATED_OUTPUT_DIR)/%.rel,$(GENERATED_CS))
SOUNDS_OBJS				= $(patsubst %.c,$(SOUNDS_OUTPUT_DIR)/%.rel,$(notdir $(SOUNDS_CS)))
GAME_OBJS				= $(patsubst $(GAME_SRC_DIR)/%.c,$(GAME_OUTPUT_DIR)/%.rel,$(GAME_CS))
ROOMS_OBJS				= $(patsubst $(GAME_ROOMS_SRC_DIR)/%.c,$(ROOMS_OUTPUT_DIR)/%.rel,$(ROOMS_CS))

OBJS = $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) $(SOUNDS_OBJS)

all: directories $(OUTPUT_DIR)/$(PROGNAME).col

directories:
	mkdir -p $(SOURCE_OUTPUT_DIR)
	mkdir -p $(GENERATED_OUTPUT_DIR)
	mkdir -p $(SOUNDS_OUTPUT_DIR)
	mkdir -p $(GAME_OUTPUT_DIR)
	mkdir -p $(ROOMS_OUTPUT_DIR)

# compile rules
$(SOURCE_OUTPUT_DIR)/%.rel: $(SOURCE_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(GENERATED_OUTPUT_DIR)/%.rel: $(GENERATED_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@ 

$(SOUNDS_OUTPUT_DIR)/%.rel: $(SOUNDS_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(SOUNDS_OUTPUT_DIR)/%.rel: $(SOUNDS_PLAYER_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(GAME_OUTPUT_DIR)/%.rel: $(GAME_SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(ROOMS_OUTPUT_DIR)/%.rel: $(GAME_ROOMS_SRC_DIR)/%.c
	$(CC) $(CFLAGS) -c $< -o $@

$(OUTPUT_DIR)/$(PROGNAME).ihx: $(OBJS)
	$(CC) -o $@ $(LDFLAGS) \
	$(CRT0) $(SGLIB_LIB) $^

# the cartridge is the 32 KB at $$8000-$$FFFF: a 64 KB image without its first 32 KB
$(OUTPUT_DIR)/$(PROGNAME).col: $(OUTPUT_DIR)/$(PROGNAME).ihx
	$(MAKEBIN) -s 65536 -o 32768 $< $@

clean:
	rm -f $(SOURCE_OUTPUT_DIR)/*.rel 	
	rm -f $(SOURCE_OUTPUT_DIR)/*.asm 
	rm -f $(SOURCE_OUTPUT_DIR)/*.sym 
	rm -f $(SOURCE_OUTPUT_DIR)/*.lst 
	rm -f $(GENERATED_OUTPUT_DIR)/*.rel 	
	rm -f $(GENERATED_OUTPUT_DIR)/*.asm 
	rm -f $(GENERATED_OUTPUT_DIR)/*.sym 
	rm -f $(GENERATED_OUTPUT_DIR)/*.lst 
	rm -f $(SOUNDS_OUTPUT_DIR)/*.rel 	
	rm -f $(SOUNDS_OUTPUT_DIR)/*.asm 
	rm -f $(SOUNDS_OUTPUT_DIR)/*.sym 
	rm -f $(SOUNDS_OUTPUT_DIR)/*.lst 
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
	rm -f $(OUTPUT_DIR)/*.col

# When a linking error occurs, sdcc returns an error and make fails. However
# a .ihx output file still gets created. This leads to make thinking that the .ihx
# file is up to date the next time it runs... This forces linking to take place
# every time make is called.
.PHONY: $(PROGNAME).ihx directories
