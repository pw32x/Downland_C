#include "checksum_utils.h"

#include "../game/base_defines.h"

#define DOWNLAND_V11_CHECKSUM 0x84883253

// Verifies the checksum for Downland V1.1
//
// the bytes are assembled one at a time instead of read as dl_u32. the 32X hands us
// binary_downland_rom_start, a linker symbol, and sh-2, 68000 and arm7 all fault on a
// 32 bit read that isn't 4 byte aligned.
BOOL checksumCheck(const dl_u8* fileBuffer, dl_u32 fileBufferSize)
{
	dl_u32 accumulator = 0;
	dl_u32 loopCount = fileBufferSize / 4;
	dl_u32 loop;

	for (loop = 0; loop < loopCount; loop++)
	{
		accumulator += (dl_u32)fileBuffer[0] |
					   ((dl_u32)fileBuffer[1] << 8) |
					   ((dl_u32)fileBuffer[2] << 16) |
					   ((dl_u32)fileBuffer[3] << 24);

		fileBuffer += 4;
	}

	return (accumulator == DOWNLAND_V11_CHECKSUM);
}
