# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile DEVKITSMS_PATH=C:/development/sms/devkitSMS-custom SDCC_PATH=C:/development/sms/sdcc-4.3.0
#
# Pass PROGNAME as a parameter to set a new rom name:
#     make -f build/Makefile PROGNAME=my_new_name

ifeq ($(DEVKITSMS_PATH),)
$(error DEVKITSMS_PATH is not set: it is the devkitSMS folder)
endif

ifeq ($(SDCC_PATH),)
$(error SDCC_PATH is not set: it is the SDCC 4.3.0 folder)
endif

PROGNAME ?= Downland

# forward slashes, since make's shell reads a backslash as an escape
DEVKITSMS := $(subst \,/,$(DEVKITSMS_PATH))
SDCC      := $(subst \,/,$(SDCC_PATH))
CC        := $(SDCC)/bin/sdcc
IHX2SMS   := $(DEVKITSMS)/ihx2sms/Windows/ihx2sms.exe

SMSLIB_DIR := $(DEVKITSMS)/SMSlib
CRT0       := $(DEVKITSMS)/crt0/crt0_sms.rel
GAME_LIB   := $(SMSLIB_DIR)/SMSlib_GG.lib
PEEP_RULES := $(SMSLIB_DIR)/src/peep-rules.txt

SOURCE_DIR    := source
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
# the sound effects and their player, shared with the other SN76489 ports
SOUND_DIR        := ../shared/sound_8bit/sn76489
SOUND_PLAYER_DIR := $(SOUND_DIR)/player
OUT           := out

CFLAGS  := -mz80 -DFIXED_PLAYER_SLOT -DCLEAN_BACKGROUND_FROM_TILES -DTARGET_GG \
           --peep-file $(PEEP_RULES) --opt-code-speed --peep-asm \
           -I$(SMSLIB_DIR)/src -I$(GENERATED_DIR) -I$(SOURCE_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) \
           -I$(SOUND_DIR) -I$(SOUND_PLAYER_DIR) $(EXTRA_CFLAGS)
# A 32 KB cartridge that never switches banks. Everything fits below the ROM header at $7FF0.
LDFLAGS := -mz80 --no-std-crt0 --data-loc 0xC000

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

SOURCE_OBJS    := $(patsubst $(SOURCE_DIR)/%.c,$(OUT)/source/%.rel,$(wildcard $(SOURCE_DIR)/*.c))
GENERATED_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/*.c))
TILE_MAPS_OBJS := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/tile_maps/*.c))
SPRITES_OBJS   := $(patsubst $(GENERATED_DIR)/%.c,$(OUT)/generated/%.rel,$(wildcard $(GENERATED_DIR)/sprites/*.c))
GAME_OBJS      := $(patsubst $(GAME_SRC_DIR)/%.c,$(OUT)/game/%.rel,$(wildcard $(GAME_SRC_DIR)/*.c))
ROOMS_OBJS     := $(patsubst $(ROOMS_SRC_DIR)/%.c,$(OUT)/game/rooms/%.rel,$(wildcard $(ROOMS_SRC_DIR)/*.c))
SOUND_OBJS     := $(patsubst $(SOUND_DIR)/%.c,$(OUT)/sound/%.rel,$(wildcard $(SOUND_DIR)/*.c $(SOUND_PLAYER_DIR)/*.c))

OBJS := $(SOURCE_OBJS) $(GENERATED_OBJS) $(GAME_OBJS) $(ROOMS_OBJS) \
        $(TILE_MAPS_OBJS) $(SPRITES_OBJS) $(SOUND_OBJS)

all: $(OUT)/$(PROGNAME).gg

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

$(OUT)/$(PROGNAME).ihx: $(OBJS)
	$(CC) -o $@ $(LDFLAGS) $(CRT0) $(GAME_LIB) $(OBJS)

$(OUT)/$(PROGNAME).gg: $(OUT)/$(PROGNAME).ihx
	$(IHX2SMS) $< $@

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed link doesn't leave a .ihx that looks up to date
.DELETE_ON_ERROR:
