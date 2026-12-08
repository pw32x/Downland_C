# bank_header.asm - the start of every 8KB bank of the cartridge.
#
# The cartridge is bank switched (the non-inverted "378" scheme: a write to >6000 + 2 * n
# shows bank n at >6000->7FFF). Which bank is showing at power up is not known, so the
# first LOADER_SIZE bytes of every bank are this same header and loader (tools/make_cartridge.py
# puts them there).
#
# The game runs from the 32KB memory expansion. The loader copies the program, which
# is stored after the loader in banks 0 to 3, to >A000->FFFF (24KB) and starts it.
# The banks after that hold the rooms, which the game shows at >6000 one at a time.

# Cartridge header, read by the console to put the game in its menu
  byte >AA, >01, >00, >00
  data 0                        # power up list (unused)
  data program_list
  data 0                        # DSR list (unused)
  data 0                        # subprogram list (unused), also ends the program list

program_list:
  data 0                        # no other programs
  data program_loader_start
  nstring "DOWNLAND"
  even

  def program_loader_start
program_loader_start:
  limi 0                        # no interrupts: the game waits for the vertical blank itself
  lwpi >8300                    # workspace in the fast scratchpad RAM
  li r3, >6000                  # the address that selects bank 0
  li r1, >A000                  # where the program goes

select_bank:
  clr *r3                       # show the next bank (this loader is the same in all of them)
  li r4, >6000+LOADER_SIZE      # the program data in this bank (no spaces: the assembler stops at one)

copy_word:
  mov *r4+, *r1+
  mov r1, r1                    # the destination wraps to 0 after >FFFF: all 24KB copied
  jeq start_program
  ci r4, >8000                  # end of this bank?
  jne copy_word
  inct r3                       # next bank
  jmp select_bank

start_program:
  b @_start                     # the program's entry point (build/linker.ld puts it first, at >A000)
