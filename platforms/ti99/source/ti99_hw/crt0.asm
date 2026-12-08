# crt0.asm - the first code of the program, at >A000 in the 32KB memory expansion.
#
# The cartridge loader has copied the program here. This sets up the C environment:
# the initialised variables are copied to the low memory expansion (>2000) and the
# uninitialised ones are cleared. The registers (>8300->831F) and the stack (growing down
# from >8400) are in the scratchpad RAM, the only RAM on the TI's 16-bit bus: everything
# else costs wait states, and the code saves registers on the stack at every call.
# Interrupts stay off and the console's own code never runs, so all of the scratchpad is
# free (see build/linker.ld).

  def _start
_start:
  limi 0
  lwpi >8300
  li sp, >8400

# copy the initialised variables from after the program to >2000
  li r0, _data_load
  li r1, _data_start
  li r2, _data_end
copy_data:
  c r1, r2
  jhe clear_bss
  movb *r0+, *r1+
  jmp copy_data

# clear the uninitialised variables
clear_bss:
  li r1, _bss_start
  li r2, _bss_end
clear_byte:
  c r1, r2
  jhe enter_c
  sb *r1, *r1
  inc r1
  jmp clear_byte

enter_c:
  b @main
