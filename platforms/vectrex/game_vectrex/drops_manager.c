#include "drops_manager.h"

#include "base_defines.h"
#include "dl_rand.h"
#include "game_data.h"

#define DROP_FALL_SPEED 0x200
#define DROP_WIGGLE_START_TIME 0xa8 // wiggle timer starts at 168 which signed is -40. The value is decremented
								    // until it reaches 127 which then gets treated as a positive number. At that
									// point the drop falls.
#define DROP_WIGGLE_UP_SPEED 0xff80
#define DROP_WIGGLE_DOWN_SPEED 0x80
#define DROP_SPRITE_FRAME_SIZE_IN_BYTES 0xc
#define DROPS_UPDATED_PER_TICK 5 // every other drop: the even ones one tick, the odd ones the next

Drop dropData_drops[NUM_DROPS];
const DropSpawnPositions* dropData_dropSpawnPositions;
dl_u8 dropData_activeDropsCount;


dl_u8 g_dropTickTockTimer;

// depending on the x position, chose 
// of these to get at the corresponding
// two bits you want to activate.
const dl_u8 pixelMasks[4] = 
{
	0xc0, // 11000000b,
	0x30, // 00110000b,
	0x0C, // 00001100b,
	0x03  // 00000011b,
};

void DropsManager_Init(const DropSpawnPositions* dropSpawnPositions, dl_u8 roomNumber, dl_u8 gameCompletionCount)
{
	dropData_dropSpawnPositions = dropSpawnPositions;

	int loop;
	dl_u8 dropsToInitCount = 10; // always 10 drops after finishing a cycle

	g_dropTickTockTimer = 0;

	for (loop = 0; loop < NUM_DROPS; loop++)
		dropData_drops[loop].wiggleTimer = 0;



	if (!gameCompletionCount)
	{
		// the number of drops is always room_number + 1,
		// except the first four rooms, where it's always 6

		if (roomNumber < 5)
			dropsToInitCount = 5;
		else 
			dropsToInitCount = roomNumber;

		dropsToInitCount++; // always one more
	}

	dropData_activeDropsCount = dropsToInitCount;

	for (loop = 0; loop < dropsToInitCount; loop++)
		dropData_drops[loop].wiggleTimer = 1;
}

// Vectrex: as an if/else, which the compiler tests in 8 bits (the ?: became a 16-bit compare)
void wiggleDrop(Drop* drop)
{
	drop->wiggleTimer--;
	if (drop->wiggleTimer & 2)
	{
		drop->speedY = DROP_WIGGLE_DOWN_SPEED;
	}
	else
	{
		drop->speedY = DROP_WIGGLE_UP_SPEED;
	}
}

// Vectrex: modulo using long division in binary. Double the divisor as far
// as it'll go without passing the value, then work back down, subtracting
// each doubled amount that still fits. What's left is the remainder.
// Also known as shift-and-subtract division:
// https://en.wikipedia.org/wiki/Division_algorithm#Long_division
static dl_u8 modulo(dl_u8 value, dl_u8 divisor)
{
	dl_u8 multiple = divisor;

	// double up until one more doubling would pass the value.
	// comparing against half the value keeps us from overflowing 8 bits.
	while (multiple <= (dl_u8)(value >> 1))
	{
		multiple <<= 1;
	}

	// now work back down to the divisor, taking away whatever fits.
	// what's left at the end is the remainder.
	for (;;)
	{
		if (value >= multiple)
		{
			value -= multiple;
		}
		if (multiple == divisor)
		{
			return value;
		}
		multiple >>= 1;
	}
}

void initDrop(Drop* drop, 
			  dl_u8 gameCompletionCount)
{
	dl_u8 value;
	dl_u8 pixelMask;
	dl_u8 dropX;

	// randomly pick a drop spawn area
	dl_u8 randValue = dl_rand();

	dl_u8 dropSpawnAreaIndex = modulo(randValue, dropData_dropSpawnPositions->spawnAreasCount);

	const DropSpawnArea* dropSpawnArea = &dropData_dropSpawnPositions->dropSpawnAreas[dropSpawnAreaIndex];

	// randomly pick a position in the drop spawn area
	dl_u8 dropSpawnsPointCount = (dropSpawnArea->dropSpawnPointsCount + 1); // spawn points count is inclusive in the original
	// a random number of its own, as the original does: reusing the area's number leaves some
	// positions never picked
	dl_u8 dropSpawnPointX = modulo(dl_rand(), dropSpawnsPointCount);

	// the fall table has the area's points with their x as it is, then with x made even
	dl_u8 fallTablePoint = gameCompletionCount >= 3 ? (dl_u8)(dropSpawnPointX + dropSpawnsPointCount) : dropSpawnPointX;

	dropSpawnPointX <<= 3; // spacing between drops. 8 pixels, not 8 bytes.


	// init drop
	drop->wiggleTimer = DROP_WIGGLE_START_TIME;


	dropX = dropSpawnPointX + dropSpawnArea->x;
	drop->y = dropSpawnArea->y << 8;

	// if the player completed the game at least three times
	// (I'd like to see that!), adjust the drops so that they're
	// closer to the player.
	if (gameCompletionCount >= 3)
		dropX &= 0xFE; // 11111110b to make the x position even

	// here, check if there's a collision with the background 6 pixels down and 
	// 4 to the right. If so, then move the drop's x position to the left.
	// See address 0xcfeb in the disassembly
	value = cleanBackground_read(GET_FRAMEBUFFER_LOCATION(dropX + 4, GET_HIGH_BYTE(drop->y) + 6));
	pixelMask = pixelMasks[dropX & 3];

	// check for a rope. If there is one, then move the
	// drop one pixel to the left, to leave clearance
	// for the player.
	if ((value & pixelMask) == pixelMask)
	{
		dropX--;
	}

	drop->fallUpdatesLeft = dropFalls_lookup(dropSpawnAreaIndex, fallTablePoint);
	drop->x = dropX;

	wiggleDrop(drop);
}

void DropsManager_Update(dl_u8 gameCompletionCount)
{
	Drop* dropsRunner = dropData_drops;
	dl_u8 loop;

	if (g_dropTickTockTimer)
	{
		dropsRunner++; // move to the second drop every other frame
	}

	// Vectrex: flipped with an exclusive or, which the compiler does in 8 bits
	g_dropTickTockTimer ^= 1;

	// only process a max five drops per frame. 
	// alternating which five.

	dl_u8 createdDrop = FALSE;

	for (loop = 0; loop < DROPS_UPDATED_PER_TICK; loop++)
	{
		if (!dropsRunner->wiggleTimer) // we've hit an inactive drop, we've hit the end of
			return;					   // the active drops.

		if (dropsRunner->wiggleTimer == 1) // drop initialization
		{
			if (!createdDrop)
			{
				initDrop(dropsRunner, gameCompletionCount);
				createdDrop = TRUE;
			}
			else
			{
				dropsRunner->speedY = 0;
			}
		}
		else if ((dl_s8)dropsRunner->wiggleTimer < 0)
		{
			// wiggling
			wiggleDrop(dropsRunner);
		}
		else
		{
			// falling
			// the number of updates it falls was looked up when it spawned
			if (dropsRunner->fallUpdatesLeft == 0)
			{
				dropsRunner->wiggleTimer = 1;
				dropsRunner->speedY = 0;
			}
			else
			{
				dropsRunner->fallUpdatesLeft--;
			}
		}

		// update y
		dropsRunner->y += dropsRunner->speedY;
		dropsRunner->speedY = DROP_FALL_SPEED;

		dropsRunner += 2; // skip to the second drop
	}
}

