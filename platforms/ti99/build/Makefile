# Builds the TI-99/4A cartridge with the tms9900-gcc in C:\development\ti99.
# Run from the platform folder (build.bat does): make -f build/Makefile

TI99_TOOLS ?= C:/development/ti99
TOOLCHAIN_BIN = $(TI99_TOOLS)/tms9900-gcc/bin
CC = $(TOOLCHAIN_BIN)/tms9900-gcc
AS = $(TOOLCHAIN_BIN)/tms9900-as
LD = $(TOOLCHAIN_BIN)/tms9900-ld
OBJCOPY = $(TOOLCHAIN_BIN)/tms9900-objcopy
LIBGCC = $(TI99_TOOLS)/tms9900-gcc/lib/gcc/tms9900/4.4.0/libgcc.a
PYTHON ?= python

SOURCE_DIRECTORY = source
HARDWARE_DIRECTORY = source/ti99_hw
GENERATED_DIRECTORY = generated
GAME_DIRECTORY = ../../game_8bit
GAME_ROOMS_DIRECTORY = ../../game_8bit/rooms
SOUND_DIRECTORY = ../shared/sound_8bit/sn76489
SOUND_PLAYER_DIRECTORY = $(SOUND_DIRECTORY)/player
OUTPUT_DIRECTORY = out

# -fno-peephole2: libTi99All turns it off because of an old peephole2 bug in the compiler patches
# ENABLE_CLEAN_BACKGROUND_DRAW: the collision background is drawn into RAM, as on the NABU
CFLAGS = -O2 -std=gnu99 -fno-builtin -fno-peephole2 -DENABLE_CLEAN_BACKGROUND_DRAW -MMD -MP \
	-I$(SOURCE_DIRECTORY) -I$(HARDWARE_DIRECTORY) -I$(GENERATED_DIRECTORY) -I$(GAME_DIRECTORY) -I$(GAME_ROOMS_DIRECTORY) \
	-I$(SOUND_DIRECTORY) -I$(SOUND_PLAYER_DIRECTORY)

ASSEMBLY_SOURCES = $(HARDWARE_DIRECTORY)/bank_header.asm $(HARDWARE_DIRECTORY)/crt0.asm
C_SOURCES = $(wildcard $(SOURCE_DIRECTORY)/*.c) \
	$(wildcard $(HARDWARE_DIRECTORY)/*.c) \
	$(wildcard $(GENERATED_DIRECTORY)/*.c) \
	$(wildcard $(GAME_DIRECTORY)/*.c) \
	$(wildcard $(GAME_ROOMS_DIRECTORY)/*.c) \
	$(wildcard $(SOUND_DIRECTORY)/*.c) \
	$(wildcard $(SOUND_PLAYER_DIRECTORY)/*.c)

# every object goes in out/, keeping the source folder name (the linker script picks the
# tile maps out by file name)
object_name = $(OUTPUT_DIRECTORY)/$(subst ../,,$(basename $(1))).o
OBJECTS = $(foreach source,$(ASSEMBLY_SOURCES) $(C_SOURCES),$(call object_name,$(source)))

CARTRIDGE = $(OUTPUT_DIRECTORY)/downland8.bin
ELF = $(OUTPUT_DIRECTORY)/downland.elf

all: $(CARTRIDGE)

$(CARTRIDGE): $(ELF) tools/make_cartridge.py
	$(PYTHON) tools/make_cartridge.py $(OBJCOPY) $(ELF) $(CARTRIDGE)

$(ELF): $(OBJECTS) build/linker.ld
	$(LD) -T build/linker.ld -Map $(OUTPUT_DIRECTORY)/downland.map -o $@ $(OBJECTS) $(LIBGCC)

define compile_rule
$(call object_name,$(1)): $(1)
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

-include $(OBJECTS:.o=.d)

clean:
	rm -rf $(OUTPUT_DIRECTORY)

.PHONY: all clean
