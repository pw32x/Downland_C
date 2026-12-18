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
#include "collision_rows.h"

void playerKill(void);

#define FIRST_TESTED_ROW			1
#define SPACE_BETWEEN_TESTED_ROWS	3
#define TESTED_ROWS_SPAN			12 // rows 1 to 13
#define SPRITE_WIDTH				8 // pixels, 2 bits each

static dl_u8 playerX;
static dl_u8 playerY;
static const PlayerCollisionRow* currentPlayerCollisionRows;

// an enemy overlaps the player, but only where the player's pixels look the same with or
// without it, so no collision is detected. for example, a ball pixel of 01 over a player
// pixel of 11 isn't detected, since the player pixel already has that bit set.
// but in the original game, erasing the enemy then rubs out those player pixels, and a
// still player isn't redrawn, so its screen test kills the player on the next update.
// this reproduces the same behavior.
static BOOL playerErased = FALSE;

// pickups on one update, drops on the next. the ball and bird on every update
static dl_u8 collisionTickTock = 0;

// set by touchesPixels: the object overlaps the player, but no collision is detected
static BOOL touchesHidden;

// is the object close enough to reach one of the tested rows. negative distances wrap
// around to big ones.
// a macro, since SDCC keeps an unused copy of an inline function
#define IS_NEAR_PLAYER(x, y) \
	((dl_u8)((x) - playerX + SPRITE_WIDTH - 1) < SPRITE_WIDTH * 2 - 1 && \
	 (dl_u8)((y) - playerY + OBJECT_ROWS - 2) < OBJECT_ROWS + TESTED_ROWS_SPAN)

// negative values mean the object is to the left of the player
static dl_u8 xDeltaFromPlayer;

// moves a row of an object's bits to where they are on the player
static NOINLINE dl_u8 lineUpWithPlayer(dl_u8 bits)
{
	// often there's nothing to move: the diamond only has high bits
	if (!bits)
	{
		return 0;
	}

	if (xDeltaFromPlayer < SPRITE_WIDTH)
	{
		return bits >> xDeltaFromPlayer;
	}

	// left of the player
	return (dl_u8)(bits << (dl_u8)-xDeltaFromPlayer);
}

static NOINLINE BOOL touchesPixels(dl_u8 x, dl_u8 y, const ObjectCollisionRow* objectCollisionRows)
{
	const PlayerCollisionRow* playerCollisionRow = currentPlayerCollisionRows;
	const ObjectCollisionRow* objectCollisionRow;
	dl_u8 row = (dl_u8)(playerY + FIRST_TESTED_ROW - y); // wraps around when above the object
	dl_u8 highBits;
	dl_u8 lowBits;
	dl_u8 loop;

	xDeltaFromPlayer = (dl_u8)(x - playerX);
	touchesHidden = FALSE;

	for (loop = PLAYER_TESTED_ROWS; loop; loop--)
	{
		if (row < OBJECT_ROWS)
		{
			objectCollisionRow = &objectCollisionRows[row];
			highBits = lineUpWithPlayer(objectCollisionRow->highBits);
			lowBits = lineUpWithPlayer(objectCollisionRow->lowBits);

			if ((highBits & playerCollisionRow->highBits) ||
				(lowBits & playerCollisionRow->lowBits))
			{
				return TRUE;
			}

			if ((highBits | lowBits) & playerCollisionRow->mask)
			{
				touchesHidden = TRUE;
			}
		}

		row += SPACE_BETWEEN_TESTED_ROWS;
		playerCollisionRow++;
	}

	return FALSE;
}

// an enemy covered one of the player's 0 bits this update, or playerErased was set last update
static BOOL enemyHit;

static NOINLINE void collideEnemy(dl_u8 x, dl_u8 y, const ObjectCollisionRow* enemyCollisionRows)
{
	if (!IS_NEAR_PLAYER(x, y))
	{
		return;
	}

	if (touchesPixels(x, y, enemyCollisionRows))
	{
		enemyHit = TRUE;
	}
	else if (touchesHidden)
	{
		playerErased = TRUE;
	}
}

// Implement this on the platform side.
void updateScore(void);

// not inlined: copied for each of the room's pickups, it takes too much stack on the Vectrex
static NOINLINE void collidePickup(Pickup* pickUp)
{
	dl_u16 points = PICKUP_KEY_POINTS;
	dl_u8 doorIndex;

	pickUp->state = pickUp->state & ~gameData_currentPlayer.playerMask;

	Sound_Play(SOUND_PICKUP, FALSE);

	if (pickUp->type == PICKUP_TYPE_DIAMOND)
	{
		points = PICKUP_DIAMOND_POINTS;
	}
	else if (pickUp->type == PICKUP_TYPE_MONEYBAG)
	{
		points = PICKUP_MONEYBAG_POINTS;
	}
	else
	{
		// activate a door
		// draw a door if it's in the same room

		doorIndex = pickUp->doorUnlockIndex;

		// a door number with the top bit set means the key opens no door (chamber 8's
		// second key has 255); the original skips the door then (BMI after LDB 0x4,Y)
		if (!(doorIndex & 0x80))
		{
			gameData_doorStateData[doorIndex] |= gameData_currentPlayer.playerMask;
		}
	}

	// add a random value from 0 to 0x7f (the low 7 bits), as per the original game
	points += dl_rand() & 0x7f;
	gameData_currentPlayer.score += points;

	updateScore();
}

void Player_PerformCollisions(void)
{
	const Drop* dropRunner;
	Pickup* pickUp;
	dl_u8 playerMask;
	dl_u8 loop;

	if (gameData_currentPlayer.isDead)
	{
		return;
	}

	playerX = GET_HIGH_BYTE(gameData_currentPlayer.x);
	playerY = GET_HIGH_BYTE(gameData_currentPlayer.y);
	currentPlayerCollisionRows = playerCollisionRows[gameData_currentPlayer.currentSpriteNumber];

	collisionTickTock ^= 1;

	if (collisionTickTock)
	{
		// collide with pickups. A pickup's state holds whether each player still has it to
		// collect.
		playerMask = gameData_currentPlayer.playerMask;
		pickUp = gameData_pickups[gameData_currentPlayer.currentRoom->roomNumber];

		for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
		{
			if ((pickUp->state & playerMask) &&
				IS_NEAR_PLAYER(pickUp->x, pickUp->y) &&
				touchesPixels(pickUp->x, pickUp->y, pickupCollisionRows[pickUp->type]))
			{
				collidePickup(pickUp);

				// the original skips the enemy checks on the frame the player touches a pickup
				return;
			}

			pickUp++;
		}
	}

	if (gameData_currentPlayer.state == PLAYER_STATE_DEBUG ||
		gameData_currentPlayer.state == PLAYER_STATE_REGENERATION)
	{
		return;
	}

	// in the original game, moving redraws the player, which puts the rubbed out pixels back
	if (gameData_currentPlayer.speedx || gameData_currentPlayer.speedy)
	{
		playerErased = FALSE;
	}

	enemyHit = playerErased;

	if (ballData_state == BALL_ACTIVE)
	{
		collideEnemy(GET_HIGH_BYTE(ballData_x), GET_HIGH_BYTE(ballData_y),
					 ((dl_s8)ballData_fallStateCounter < 0) ? ballCollisionRows[1] : ballCollisionRows[0]); // squished on the ground
	}

	if (birdData_state == BIRD_ACTIVE)
	{
		collideEnemy(GET_HIGH_BYTE(birdData_x), GET_HIGH_BYTE(birdData_y),
					 birdData_animationFrame ? birdCollisionRows[1] : birdCollisionRows[0]);
	}

	if (!collisionTickTock)
	{
		dropRunner = dropData_drops;

		for (loop = 0; loop < dropData_activeDropsCount; loop++)
		{
			// a drop with a timer larger than 1 means its falling.
			// the near test is repeated here to skip the call for far drops
			if ((dl_s8)dropRunner->wiggleTimer > 1 &&
				IS_NEAR_PLAYER(dropRunner->x, GET_HIGH_BYTE(dropRunner->y)))
			{
				collideEnemy(dropRunner->x, GET_HIGH_BYTE(dropRunner->y), dropCollisionRows);
			}

			dropRunner++;
		}
	}

	if (enemyHit)
	{
		playerErased = FALSE;
		playerKill();
	}
}
