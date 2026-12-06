#include "player.h"

#include "base_defines.h"
#include "physics_utils.h"
#include "game_data.h"
#include "pickup_types.h"
#include "dl_sound.h"
#include "dl_rand.h"
#include "dl_platform.h"
#include "bird.h"
#include "joystick_data.h"
#include "drops_manager.h"
#include "resources.h"

void playerKill(PlayerData* playerData);

// The player's collision box, worked out once a tick by Player_PerformCollisions: its left and
// top edges, and the column and row just past its right and bottom edges.
static dl_u8 playerLeft;
static dl_u8 playerTop;
static dl_u8 playerRight;
static dl_u8 playerBottom;

// the pickups, ball and bird are tested every other tick, the drops on the ticks between
static dl_u8 collisionTickTock = 0;

// Vectrex: whether an object's box touches the player's, in 8 bits, which the 6809 does much
// faster than the C's int. It gives the same answer as the original's int test for any object
// position while the player's left edge is below 246 and its top below 233 (checked for every
// value); the player's x is at most about 130 and its y is on the 192 row screen. The player's
// far edges are worked out once a tick rather than for each object.
static inline BOOL touchesPlayer(dl_u8 x, dl_u8 y, dl_u8 width, dl_u8 height)
{
	return (dl_u8)(x + width) > playerLeft &&
		   x < playerRight &&
		   (dl_u8)(y + height) > playerTop &&
		   y < playerBottom;
}

BOOL dropsManagerCollisionTest(void)
{
	const Drop* dropRunner = dropData_drops;
	dl_u8 loop;

	for (loop = 0; loop < dropData_activeDropsCount; loop++)
	{
		// see note about wiggle time: only test collision when it is positive in signed
		if ((dl_s8)dropRunner->wiggleTimer > 1 &&
			touchesPlayer(dropRunner->x, GET_HIGH_BYTE(dropRunner->y), DROP_COLLISION_WIDTH, DROP_HEIGHT))
		{
			return TRUE;
		}

		dropRunner++;
	}

	return FALSE;
}

// Implement this on the platform side.
void updateScore(void);

// Vectrex: picking up a pickup the player touches, in a function of its own and not inlined, so
// that the compiler doesn't copy it for each of the room's pickups (which took 157 bytes of
// stack). The touch test is made before the call, as the call costs more than the test.
static __attribute__((noinline)) void collidePickup(Pickup* pickUp, PlayerData* playerData)
{
	dl_u8 doorIndex;

	pickUp->state = pickUp->state & ~playerData->playerMask;

	Sound_Play(SOUND_PICKUP, FALSE);

	switch (pickUp->type)
	{
		case PICKUP_TYPE_KEY:
		{
			playerData->score += PICKUP_KEY_POINTS;

			// activate a door
			// draw a door if it's in the same room

			doorIndex = pickUp->doorUnlockIndex;

			// a door number with the top bit set means the key opens no door (chamber 8's
			// second key has 255); the original skips the door then (BMI after LDB 0x4,Y)
			if (!(doorIndex & 0x80))
			{
				gameData_doorStateData[doorIndex] |= playerData->playerMask;
			}

			break;
		}
		case PICKUP_TYPE_DIAMOND:
		{
			playerData->score += PICKUP_DIAMOND_POINTS;
			break;
		}
		case PICKUP_TYPE_MONEYBAG:
		{
			playerData->score += PICKUP_MONEYBAG_POINTS;
			break;
		}
	}

	// add a random value from 0 to 0x7f (the low 7 bits), as per the original game
	playerData->score += (dl_rand() & 0x7f);

	updateScore();
}

void Player_PerformCollisions(void)
{
	PlayerData* playerData = gameData_currentPlayerData;
	Pickup* pickUp;
	dl_u8 playerMask;
	dl_u8 loop;

	if (playerData->isDead)
	{
		return;
	}

	// the player's box starts a row down and one column in from its sprite (two when facing
	// right)
	playerLeft = (dl_u8)(GET_HIGH_BYTE(playerData->x) + 2);
	if (playerData->facingDirection)
	{
		playerLeft--;
	}
	playerTop = (dl_u8)(GET_HIGH_BYTE(playerData->y) + 1);
	playerRight = (dl_u8)(playerLeft + PLAYER_COLLISION_WIDTH + 1);
	playerBottom = (dl_u8)(playerTop + PLAYER_COLLISION_HEIGHT);

	collisionTickTock ^= 1;

	if (collisionTickTock)
	{
		// collide with pickups. Pickup state contains state for both players.
		playerMask = playerData->playerMask;
		pickUp = gameData_pickups[playerData->currentRoom->roomNumber];

		for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
		{
			if ((pickUp->state & playerMask) &&
				touchesPlayer((dl_u8)(pickUp->x + 2), pickUp->y, PICKUP_WIDTH, PICKUP_HEIGHT))
			{
				collidePickup(pickUp, playerData);

				// the original skips the enemy checks on the frame the player touches a pickup
				return;
			}

			pickUp++;
		}
	}

	if (playerData->state == PLAYER_STATE_DEBUG ||
		playerData->state == PLAYER_STATE_REGENERATION)
	{
		return;
	}

	if (!collisionTickTock)
	{
		// collide with drops
		if (dropsManagerCollisionTest())
		{
			playerKill(playerData);
		}
		return;
	}

	// collide with ball
	if (ballData_state == BALL_ACTIVE &&
		touchesPlayer((dl_u8)(GET_HIGH_BYTE(ballData_x) + 1), GET_HIGH_BYTE(ballData_y),
					  BALL_COLLISION_WIDTH, BALL_SPRITE_ROWS))
	{
		playerKill(playerData);
		return;
	}

	// collide with bird
	if (birdData_state == BIRD_ACTIVE &&
		touchesPlayer((dl_u8)(GET_HIGH_BYTE(birdData_x) + 1), GET_HIGH_BYTE(birdData_y),
					  BIRD_COLLISION_WIDTH, BIRD_SPRITE_ROWS))
	{
		playerKill(playerData);
	}
}
