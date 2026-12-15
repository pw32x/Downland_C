/* linker.ld - memory layout of the TI-99/4A cartridge (see source/ti99_hw/bank_header.asm).
 *
 *   >2000->3FFF  low memory expansion: initialised and uninitialised variables (with the
 *                6KB clean background the game uses for collisions)
 *   >6000->7FFF  cartridge window: the loader, then the chambers' tile maps (bank 3)
 *   >8300->83FF  scratchpad (the only RAM without wait states): the registers at >8300,
 *                and the stack, growing down from >8400. The stack has the 224 bytes from
 *                >8320; the game uses 124 at the most (setting up a room after a death).
 *   >A000->FFFF  high memory expansion: the program (code and constant data, copied
 *                from banks 0 to 2), starting with crt0.asm, the entry point
 *
 * Each bank of the cartridge is its own output section with its own load address
 * (LMA), so that tools/make_cartridge.py can take it out of the .elf. The load
 * addresses above >10000 are not real addresses, only labels for the banks.
 */

LOADER_SIZE = 0x80;
BANK_WINDOW = 0x6000;
BANK_DATA = BANK_WINDOW + LOADER_SIZE;
PROGRAM_BANK_COUNT = 3;
/* the loader stops after this bank (a write to >6000 + 2 * n shows bank n) */
LAST_PROGRAM_BANK_SELECT = BANK_WINDOW + 2 * (PROGRAM_BANK_COUNT - 1);

MEMORY
{
    low_ram    (rw)  : ORIGIN = 0x2000, LENGTH = 0x2000
    high_ram   (rx)  : ORIGIN = 0xA000, LENGTH = 0x6000
}

SECTIONS
{
    .loader BANK_WINDOW : AT (0x100000)
    {
        *bank_header.o(.text)
    }
    ASSERT(SIZEOF(.loader) <= LOADER_SIZE, "the cartridge loader is bigger than LOADER_SIZE")

    .text :
    {
        *crt0.o(.text)
        *(EXCLUDE_FILE(*chamber*_tileMap.o) .text .text.*)
    } > high_ram

    .data :
    {
        _data_start = .;
        *(.data)
        . = ALIGN(2);
        _data_end = .;
    } > low_ram AT > high_ram
    _data_load = LOADADDR(.data);

    .bss (NOLOAD) :
    {
        _bss_start = .;
        *(.bss)
        *(COMMON)
        . = ALIGN(2);
        _bss_end = .;
    } > low_ram
    ASSERT(_bss_end <= 0x4000, "the variables are bigger than the 8KB low memory expansion")
    ASSERT(_data_load + SIZEOF(.data) <= 0x10000, "the program is bigger than the 24KB high memory expansion")

    .bank03 BANK_DATA : AT (0x130000) { *chamber*_tileMap.o(.text) }
}
