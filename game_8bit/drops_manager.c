#include "drops_manager.h"

#include "base_defines.h"
#include "dl_rand.h"
#include "game_data.h"
#include "draw_utils.h"
#include "physics_utils.h"
#ifdef DROP_FALL_TABLE
#include "drop_falls.h"
#endif

#define DROP_FALL_SPEED 0x200
#define DROP_WIGGLE_START_TIME 0xa8 // wiggle timer starts at 168 which signed is -40. The value is decremented
								    // until it reaches 127 which then gets treated as a positive number. At that
									// point the drop falls.
#define DROP_WIGGLE_UP_SPEED 0xff80
#define DROP_WIGGLE_DOWN_SPEED 0x80
#define DROP_SPRITE_FRAME_SIZE_IN_BYTES 0xc
#define DROPS_PER_UPDATE 5 // only half the drops move in each update

// what a drop's wiggle timer says it's doing. Any other value means it's falling.
#define DROP_INACTIVE 0
#define DROP_READY_TO_START 1
#define DROP_IS_WIGGLING(wiggleTimer) ((wiggleTimer) & 0x80) // negative, as a signed number

// the two rows of the background that stop a falling drop, measured from the drop's top row
#define DROP_FIRST_TERRAIN_ROW (FRAMEBUFFER_PITCH * DROP_HEIGHT)
#define DROP_SECOND_TERRAIN_ROW (FRAMEBUFFER_PITCH * (DROP_HEIGHT + 1))

Drop dropData_drops[NUM_DROPS];
const DropSpawnPositions* dropData_dropSpawnPositions;
dl_u8 dropData_activeDropsCount;


dl_u8 g_dropTickTockTimer;

#ifdef DROP_FALL_TABLE
// this screen's spawn areas, from the fall table
static const dl_u8* const* currentDropFalls;
#else
const dl_u8 drop_CollisionMasks[4] = 
{
    0xf0, // 11110000b
    0x3c, // 00111100b
    0x0f, // 00001111b
    0x03, // 00000011b
};
#endif


void DropsManager_Init(const DropSpawnPositions* dropSpawnPositions, dl_u8 roomNumber, dl_u8 gameCompletionCount)
{
	dropData_dropSpawnPositions = dropSpawnPositions;

#ifdef DROP_FALL_TABLE
	currentDropFalls = dropFallTables[roomNumber];
#endif

	dl_u8 loop;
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

// The same as value % divisor, using long division in binary, as the Vectrex version does.
// Double the divisor as far as it'll go without passing the value, then work back down,
// subtracting each doubled amount that still fits. What's left is the remainder.
// Also known as shift-and-subtract division:
// https://en.wikipedia.org/wiki/Division_algorithm#Long_division
// It takes at most eight doublings and eight subtractions. Subtracting the divisor over and
// over takes up to 255 subtractions for a divisor of 1 (a drop spawn area with one position),
// and SDCC's % for the Z80 is slower on average.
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

	// randomly pick a position in the drop spawn area, with a random number of its own as the
	// original does: reusing the area's number leaves some positions never picked
	dl_u8 dropSpawnPointX = dl_rand();

	dl_u8 dropSpawnsPointCount = (dropSpawnArea->dropSpawnPointsCount + 1); // spawn points count is inclusive in the original
	dropSpawnPointX = modulo(dropSpawnPointX, dropSpawnsPointCount);
#ifdef DROP_FALL_TABLE
	dl_u8 spawnPointIndex = dropSpawnPointX;
#endif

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
	value = CLEAN_BACKGROUND_READ(CLEAN_BACKGROUND_POSITION(GET_FRAMEBUFFER_LOCATION(dropX + 4, GET_HIGH_BYTE(drop->y) + 6)), 0);
	pixelMask = pixelMasks[dropX & 3];

	// check for a rope. If there is one, then move the
	// drop one pixel to the left, to leave clearance
	// for the player.
	if ((value & pixelMask) == pixelMask)
	{
		dropX--;
	}

#ifdef DROP_FALL_TABLE
	// the table has the area's points with their x as it is, then with x made even
	if (gameCompletionCount >= 3)
	{
		spawnPointIndex += dropSpawnsPointCount;
	}
	drop->fallUpdatesLeft = currentDropFalls[dropSpawnAreaIndex][spawnPointIndex];
#else
	drop->collisionMask = drop_CollisionMasks[dropX & 3];
#endif
	drop->x = dropX;

	wiggleDrop(drop);
}

void DropsManager_Update(dl_u8 gameCompletionCount)
{
	Drop* drop = dropData_drops;
	dl_u8 createdDrop = FALSE;
	dl_u8 dropsLeft = DROPS_PER_UPDATE;
	dl_u8 wiggleTimer;
#ifndef DROP_FALL_TABLE
	dl_u8 pixels;
	dl_u8 terrainPixels;
	CleanBackgroundPosition background;
#endif

	// alternate which half of the drops to update
	if (g_dropTickTockTimer)
	{
		drop++;
	}

	g_dropTickTockTimer ^= 1;

	while (dropsLeft--)
	{
		wiggleTimer = drop->wiggleTimer;

		// an inactive drop marks the end of the active ones
		if (wiggleTimer == DROP_INACTIVE)
		{
			return;
		}

		if (DROP_IS_WIGGLING(wiggleTimer))
		{
			wiggleDrop(drop);
			drop->y += drop->speedY;
		}
		else if (wiggleTimer == DROP_READY_TO_START)
		{
			// only start one drop per update
			if (!createdDrop)
			{
				initDrop(drop, gameCompletionCount);
				drop->y += drop->speedY;
				createdDrop = TRUE;
			}
		}
		else
		{
			// falling. Only terrain stops a drop, so drops fall through ropes.
#ifdef DROP_FALL_TABLE
			// how far it falls was looked up when it spawned
			if (drop->fallUpdatesLeft == 0)
			{
				drop->wiggleTimer = DROP_READY_TO_START;
			}
			else
			{
				drop->fallUpdatesLeft--;
				drop->y += DROP_FALL_SPEED;
			}
#else
			background = CLEAN_BACKGROUND_POSITION(GET_FRAMEBUFFER_LOCATION(drop->x, (dl_u16)GET_HIGH_BYTE(drop->y)));

			pixels = CLEAN_BACKGROUND_READ(background, DROP_FIRST_TERRAIN_ROW);
			terrainPixels = FIND_TERRAIN_PIXELS(pixels);
			pixels = CLEAN_BACKGROUND_READ(background, DROP_SECOND_TERRAIN_ROW);
			terrainPixels |= FIND_TERRAIN_PIXELS(pixels);

			if (terrainPixels & drop->collisionMask & LOW_BIT_OF_EACH_PIXEL)
			{
				drop->wiggleTimer = DROP_READY_TO_START;
			}
			else
			{
				drop->y += DROP_FALL_SPEED;
			}
#endif
		}

		drop += 2; // every other drop
	}
}
