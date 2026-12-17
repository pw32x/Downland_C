/* 5200: a plain 32 KB cart at $4000-$BFFF

   RAM, the same on the computers:
     $0000-$001F  BIOS / OS
     $0020-$003F  llvm-mos's imaginary registers
     $0040-$00FF  zero page for C
     $0100-$01FF  6502 stack
     $0200-$02FF  BIOS / OS vectors
     $0300-$0EFF  C data and bss
     $0F00-$0FFF  C soft stack
     $1000-$27FF  clean background
     $2800-$3FFF  screen */

__stack = 0x1000;
__soft_stack_size = 0x100;

MEMORY {
  zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
  ram (w) : ORIGIN = 0x0300, LENGTH = __stack - __soft_stack_size - 0x0300
  clean_background_ram (w) : ORIGIN = 0x1000, LENGTH = 0x1800
  rom : ORIGIN = 0x4000, LENGTH = 0xbfe8 - 0x4000
  cartridge_header : ORIGIN = 0xbfe8, LENGTH = 0x18
}

/* imaginary (zero page) registers */
__rc0 = 0x20;
INCLUDE imag-regs.ld
ASSERT(__rc31 == 0x3f, "Inconsistent zero page map.")

REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", rom)

SECTIONS {
  INCLUDE zp.ld
  /* first, a display list can't cross a 1 KB boundary */
  .display_list : { KEEP(*(.display_list)) } >rom
  ASSERT((ADDR(.display_list) & 0x3ff) + SIZEOF(.display_list) <= 0x400, "The display list crosses a 1 KB boundary.")
  .text : { INCLUDE text-sections.ld } >rom
  INCLUDE rodata.ld
  INCLUDE data.ld

  /* before bss.ld so it isn't lumped in with the bss. never cleared, each room draws all of it */
  .clean_background (NOLOAD) : { *(.bss.gameData_cleanBackground) } >clean_background_ram
  ASSERT(gameData_cleanBackground == 0x1000, "The clean background isn't at CLEAN_BACKGROUND_ADDRESS.")

  INCLUDE bss.ld
  INCLUDE noinit.ld

  .cartridge_header : {
    /* "DOWNLAND" centred, in BIOS screen codes (letters $21-$3A, plus $40 for white) */
    BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40)
    BYTE(0x64) BYTE(0x6f) BYTE(0x77) BYTE(0x6e) BYTE(0x6c) BYTE(0x61) BYTE(0x6e) BYTE(0x64)
    BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40) BYTE(0x40)
    /* year digits. $FF in the second makes it a diagnostic cart, so the BIOS skips its title screen */
    BYTE(0x40)
    BYTE(0xff)
    SHORT(_start)
  } >cartridge_header
}

OUTPUT_FORMAT {
  FULL(rom)
  FULL(cartridge_header)
}
