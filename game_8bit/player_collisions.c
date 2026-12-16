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

void playerKill(void);

static dl_u8 playerLeft;
static dl_u8 playerTop;
static dl_u8 playerRight;
static dl_u8 playerBottom;

// The pickups, the ball and the bird are tested on one update, and the drops on the next.
static dl_u8 collisionTickTock = 0;

static inline BOOL touchesPlayer(dl_u8 x, dl_u8 y, dl_u8 width, dl_u8 height)
{
	// cast to dl_u8 to work in 8bits
	// don't worry about going past 255 because the player + rect never go past it.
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
		// a drop with a timer larger than 1 means its falling. 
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

// not inlined: copied for each of the room's pickups, it takes too much stack on the Vectrex
static NOINLINE void collidePickup(Pickup* pickUp)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;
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
	PlayerData* playerData = CURRENT_PLAYER_DATA;
	Pickup* pickUp;
	dl_u8 playerMask;
	dl_u8 loop;

	if (playerData->isDead)
	{
		return;
	}

	// The player's box starts one row below the sprite's top. It starts one column in from the
	// sprite's left side when the player faces right, and two columns in when facing left.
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
		// collide with pickups. A pickup's state holds whether each player still has it to
		// collect.
		playerMask = playerData->playerMask;
		pickUp = gameData_pickups[playerData->currentRoom->roomNumber];

		for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
		{
			if ((pickUp->state & playerMask) &&
				touchesPlayer((dl_u8)(pickUp->x + 2), pickUp->y, PICKUP_WIDTH, PICKUP_HEIGHT))
			{
				collidePickup(pickUp);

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
			playerKill();
		}
		return;
	}

	// collide with ball
	if (ballData_state == BALL_ACTIVE &&
		touchesPlayer((dl_u8)(GET_HIGH_BYTE(ballData_x) + 1), GET_HIGH_BYTE(ballData_y),
					  BALL_COLLISION_WIDTH, BALL_SPRITE_ROWS))
	{
		playerKill();
		return;
	}

	// collide with bird
	if (birdData_state == BIRD_ACTIVE &&
		touchesPlayer((dl_u8)(GET_HIGH_BYTE(birdData_x) + 1), GET_HIGH_BYTE(birdData_y),
					  BIRD_COLLISION_WIDTH, BIRD_SPRITE_ROWS))
	{
		playerKill();
	}
}