/* 400/800/XL/XE: a 64 KB MegaCart (see source/banking.h). RAM is as in atari5200.ld

   each bank is its own code and data, then the common block, then the OS's trailer.
   the trailer's in every bank, so the cart starts whichever bank is chosen at reset

   the 400/800 OS takes a 0 at $9FFC as a right slot cart and jumps into it,
   so every bank keeps $FF there and its code goes around it

   bank_layout.ld and bank_sections.ld come from tools/assign_banks.py.
   anything they don't name goes in the common block */

__stack = 0x1000;
__soft_stack_size = 0x100;

INCLUDE bank_layout.ld

/* the low 16 bits are where the 6502 sees it, the upper bits pick the bank */
__bank0_address = 0x01008000;
__bank1_address = 0x01018000;
__bank2_address = 0x01028000;
__bank3_address = 0x01038000;

/* $9FFC */
__right_cartridge_marker_offset = 0x1ffc;

MEMORY {
  zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
  ram (w) : ORIGIN = 0x0300, LENGTH = __stack - __soft_stack_size - 0x0300
  clean_background_ram (w) : ORIGIN = 0x1000, LENGTH = 0x1800
  bank0_lower : ORIGIN = __bank0_address, LENGTH = __bank_lower_length
  bank0_marker : ORIGIN = __bank0_address + __right_cartridge_marker_offset, LENGTH = 1
  bank0_upper : ORIGIN = __bank0_address + __right_cartridge_marker_offset + 1, LENGTH = __bank_upper_length
  bank1_lower : ORIGIN = __bank1_address, LENGTH = __bank_lower_length
  bank1_marker : ORIGIN = __bank1_address + __right_cartridge_marker_offset, LENGTH = 1
  bank1_upper : ORIGIN = __bank1_address + __right_cartridge_marker_offset + 1, LENGTH = __bank_upper_length
  bank2_lower : ORIGIN = __bank2_address, LENGTH = __bank_lower_length
  bank2_marker : ORIGIN = __bank2_address + __right_cartridge_marker_offset, LENGTH = 1
  bank2_upper : ORIGIN = __bank2_address + __right_cartridge_marker_offset + 1, LENGTH = __bank_upper_length
  bank3_lower : ORIGIN = __bank3_address, LENGTH = __bank_lower_length
  bank3_marker : ORIGIN = __bank3_address + __right_cartridge_marker_offset, LENGTH = 1
  bank3_upper : ORIGIN = __bank3_address + __right_cartridge_marker_offset + 1, LENGTH = __bank_upper_length
  common : ORIGIN = __common_origin, LENGTH = __common_length
  cartridge_trailer : ORIGIN = 0xbffa, LENGTH = 6
}

/* imaginary (zero page) registers */
__rc0 = 0x20;
INCLUDE imag-regs.ld
ASSERT(__rc31 == 0x3f, "Inconsistent zero page map.")

REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", common)

SECTIONS {
  /* first, so what it names lands in the banks */
  INCLUDE bank_sections.ld

  .bank0_right_cartridge_marker : { BYTE(0xff) } >bank0_marker
  .bank1_right_cartridge_marker : { BYTE(0xff) } >bank1_marker
  .bank2_right_cartridge_marker : { BYTE(0xff) } >bank2_marker
  .bank3_right_cartridge_marker : { BYTE(0xff) } >bank3_marker

  /* first, a display list can't cross a 1 KB boundary */
  .display_list : { KEEP(*(.display_list)) } >common
  ASSERT((ADDR(.display_list) & 0x3ff) + SIZEOF(.display_list) <= 0x400, "The display list crosses a 1 KB boundary.")

  INCLUDE zp.ld
  .text : { INCLUDE text-sections.ld } >common
  INCLUDE rodata.ld
  INCLUDE data.ld

  /* before bss.ld so it isn't lumped in with the bss. never cleared, each room draws all of it */
  .clean_background (NOLOAD) : { *(.bss.gameData_cleanBackground) } >clean_background_ram
  ASSERT(gameData_cleanBackground == 0x1000, "The clean background isn't at CLEAN_BACKGROUND_ADDRESS.")

  INCLUDE bss.ld
  INCLUDE noinit.ld

  .cartridge_trailer : {
    SHORT(_start)
    /* a cart is here */
    BYTE(0x00)
    /* start the cart, don't boot a disk */
    BYTE(0x04)
    SHORT(Cartridge_Initialize)
  } >cartridge_trailer
}

OUTPUT_FORMAT {
  FULL(bank0_lower) FULL(bank0_marker) FULL(bank0_upper) FULL(common) FULL(cartridge_trailer)
  FULL(bank1_lower) FULL(bank1_marker) FULL(bank1_upper) FULL(common) FULL(cartridge_trailer)
  FULL(bank2_lower) FULL(bank2_marker) FULL(bank2_upper) FULL(common) FULL(cartridge_trailer)
  FULL(bank3_lower) FULL(bank3_marker) FULL(bank3_upper) FULL(common) FULL(cartridge_trailer)
}
