# run from build\build.bat, or from the port's folder:
#     make -f build/Makefile TI99_TOOLS=C:/development/ti99

ifeq ($(TI99_TOOLS),)
$(error TI99_TOOLS is not set: it is the folder holding tms9900-gcc\)
endif

PYTHON ?= python

# forward slashes, since make's shell reads a backslash as an escape
TI99          := $(subst \,/,$(TI99_TOOLS))
TOOLCHAIN_BIN := $(TI99)/tms9900-gcc/bin
CC      := $(TOOLCHAIN_BIN)/tms9900-gcc
AS      := $(TOOLCHAIN_BIN)/tms9900-as
LD      := $(TOOLCHAIN_BIN)/tms9900-ld
OBJCOPY := $(TOOLCHAIN_BIN)/tms9900-objcopy
LIBGCC  := $(TI99)/tms9900-gcc/lib/gcc/tms9900/4.4.0/libgcc.a

SOURCE_DIR    := source
HARDWARE_DIR  := source/ti99_hw
GENERATED_DIR := generated
GAME_SRC_DIR  := ../../game_8bit
ROOMS_SRC_DIR := ../../game_8bit/rooms
# the sound effects and their player, shared with the other SN76489 ports
SOUND_DIR        := ../shared/sound_8bit/sn76489
SOUND_PLAYER_DIR := $(SOUND_DIR)/player
OUT           := out

# -fno-peephole2: libTi99All turns it off because of an old peephole2 bug in the compiler patches
# ENABLE_CLEAN_BACKGROUND_DRAW: the collision background is drawn into RAM, as on the NABU
CFLAGS := -O2 -std=gnu99 -fno-builtin -fno-peephole2 -DENABLE_CLEAN_BACKGROUND_DRAW \
          -I$(SOURCE_DIR) -I$(HARDWARE_DIR) -I$(GENERATED_DIR) -I$(GAME_SRC_DIR) -I$(ROOMS_SRC_DIR) \
          -I$(SOUND_DIR) -I$(SOUND_PLAYER_DIR) $(EXTRA_CFLAGS)

# made by build\generate.bat
GENERATED_HEADERS := $(wildcard $(GENERATED_DIR)/*.h)

ifeq ($(filter clean,$(MAKECMDGOALS)),)
ifeq ($(wildcard $(GENERATED_DIR)/resources.h),)
$(error $(GENERATED_DIR) is missing: run build\generate.bat first)
endif
endif

# rebuild everything when a header or this file changes
HEADERS := $(wildcard $(SOURCE_DIR)/*.h $(HARDWARE_DIR)/*.h $(GAME_SRC_DIR)/*.h $(ROOMS_SRC_DIR)/*.h \
                      $(SOUND_DIR)/*.h $(SOUND_PLAYER_DIR)/*.h) $(GENERATED_HEADERS) build/Makefile

ASSEMBLY_SOURCES := $(HARDWARE_DIR)/bank_header.asm $(HARDWARE_DIR)/crt0.asm
C_SOURCES := $(wildcard $(SOURCE_DIR)/*.c $(HARDWARE_DIR)/*.c $(GENERATED_DIR)/*.c \
                        $(GAME_SRC_DIR)/*.c $(ROOMS_SRC_DIR)/*.c \
                        $(SOUND_DIR)/*.c $(SOUND_PLAYER_DIR)/*.c)

# every object goes in out/, keeping the source folder name (the linker script picks the
# tile maps out by file name)
object_name = $(OUT)/$(subst ../,,$(basename $(1))).o
OBJS := $(foreach source,$(ASSEMBLY_SOURCES) $(C_SOURCES),$(call object_name,$(source)))

CARTRIDGE := $(OUT)/downland8.bin
ELF       := $(OUT)/downland.elf

all: $(CARTRIDGE)

$(CARTRIDGE): $(ELF) tools/make_cartridge.py
	$(PYTHON) tools/make_cartridge.py $(OBJCOPY) $(ELF) $(CARTRIDGE)

$(ELF): $(OBJS) build/linker.ld
	$(LD) -T build/linker.ld -Map $(OUT)/downland.map -o $@ $(OBJS) $(LIBGCC)

# one rule per source, because the object keeps its source folder's name
define compile_rule
$(call object_name,$(1)): $(1) $(HEADERS)
	@mkdir -p $$(dir $$@)
	$(CC) $(CFLAGS) -c $$< -o $$@
endef

define assemble_rule
$(call object_name,$(1)): $(1)
	@mkdir -p $$(dir $$@)
	$(AS) $$< -o $$@
endef

$(foreach source,$(C_SOURCES),$(eval $(call compile_rule,$(source))))
$(foreach source,$(ASSEMBLY_SOURCES),$(eval $(call assemble_rule,$(source))))

clean:
	rm -rf $(OUT)

.PHONY: all clean

# so a failed step runs again next time
.DELETE_ON_ERROR:
