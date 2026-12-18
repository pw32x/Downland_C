/* a flat 48 KB cartridge at $4000-$FFFF, no banking

   $4000 code
   $8000 rooms: display list entries, characters and collision tile maps
   $C000 character sets
   $D000 other data
   $E000 sprite graphics
   $F000 code that only runs when the screen changes

   MARIA's holey DMA reads the odd 4 KB blocks ($D000, $F000) as zeros, so the graphics have to
   be in the even ones. The zeros around the sprites let one start on any line of a zone.

   RAM at $2040-$20FF and $2140-$21FF is the zero page and stack seen again, so it's left out. */

/* the C soft stack grows down from the top of $1800-$203F */
__stack = 0x2040;
__soft_stack_size = 0x100;

MEMORY {
  zp : ORIGIN = __rc31 + 1, LENGTH = 0x100 - (__rc31 + 1)
  ram (w) : ORIGIN = 0x1800, LENGTH = 0x840 - __soft_stack_size
  display_list_ram (w) : ORIGIN = 0x2200, LENGTH = 0x600

  rooms : ORIGIN = 0x8000, LENGTH = 0x4000

  code : ORIGIN = 0x4000, LENGTH = 0x4000

  character_sets : ORIGIN = 0xc000, LENGTH = 0x1000
  fixed_data : ORIGIN = 0xd000, LENGTH = 0x1000
  sprite_graphics : ORIGIN = 0xe000, LENGTH = 0x1000
  fixed_tail : ORIGIN = 0xf000, LENGTH = 0xff7a - 0xf000
  signature : ORIGIN = 0xff7a, LENGTH = 0xfff8 - 0xff7a
  vectors : ORIGIN = 0xfff8, LENGTH = 8
}

/* llvm-mos's zero page registers, after the hardware's at $00-$3F */
__rc0 = 0x40;
INCLUDE imag-regs.ld
ASSERT(__rc31 == 0x5f, "Inconsistent zero page map.")

REGION_ALIAS("c_writeable", ram)
REGION_ALIAS("c_readonly", fixed_data)

SECTIONS {
  INCLUDE zp.ld
  .text : { INCLUDE text-sections.ld *(.rodata.playerCollisionRows .rodata.pickupCollisionRows .rodata.ballCollisionRows .rodata.birdCollisionRows .rodata.dropCollisionRows) } >code
  .text_tail : { *(.text_tail .text_tail.*) } >fixed_tail
  INCLUDE rodata.ld
  INCLUDE data.ld
  INCLUDE bss.ld
  INCLUDE noinit.ld

  .display_lists (NOLOAD) : { *(.display_lists .display_lists.*) } >display_list_ram

  .character_sets : { KEEP(*(.character_sets .character_sets.*)) } >character_sets
  .sprite_graphics : { KEEP(*(.sprite_graphics .sprite_graphics.*)) } >sprite_graphics

  .rooms : { KEEP(*(.rooms)) } >rooms

  /* the BIOS checks a signature here on real hardware. it's left as zeros for a signing tool */
  .signature : { BYTE(0) } >signature

  .vectors : {
    /* region byte, then 7 for a 7800 cartridge and C for the signature covering $C000 on */
    BYTE(0xff)
    BYTE(0xc7)
    SHORT(atari7800_nmi)
    SHORT(_start)
    SHORT(atari7800_irq)
  } >vectors
}

OUTPUT_FORMAT {
  FULL(code)
  FULL(rooms)
  FULL(character_sets)
  FULL(fixed_data)
  FULL(sprite_graphics)
  FULL(fixed_tail)
  FULL(signature)
  FULL(vectors)
}
