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

#define PLAYER_REGENERATION_TIME			0x190 // 400
#define PLAYER_REGENERATION_IMMOBILE_TIME	0x28  // 40
#define PLAYER_SPLAT_INITIAL_FREEZE_TIME	0xa	  // 10
#define PLAYER_SPLAT_ANIMATION_TRIGGER_TIME 0x46  // 70
#define PLAYER_SPLAT_WAIT_TIME				(PLAYER_SPLAT_ANIMATION_TRIGGER_TIME + PLAYER_SPLAT_INITIAL_FREEZE_TIME)
#define PLAYER_MIDAIR_DEATH_PAUSE_TIME		0x32 // 50

#define PLAYER_RUN_SPEED_LEFT	0xffca
#define PLAYER_RUN_SPEED_RIGHT	0x36

#define PLAYER_DEBUG_SPEED 0xff

#define PLAYER_JUMP_SPEED		0xff61
#define PLAYER_MAX_FALL_SPEED	0x100
#define PLAYER_JUMP_AIR_COUNT	0x28

#define PLAYER_CLIMB_UP_SPEED	0xffc0
#define PLAYER_CLIMB_DOWN_SPEED 0x70

#define PLAYER_FACING_LEFT		0
#define PLAYER_FACING_RIGHT		0xff

#define PLAYER_ROPE_HOLD_COUNT	20
#define PLAYER_CANT_JUMP_AFTER_LANDING_TIME	4 // frames after landing before the player can jump

#define PLAYER_WALL_SENSOR_YOFFSET		15
#define PLAYER_GROUND_SENSOR_YOFFSET	16
#define PLAYER_ROPE_SENSOR_YOFFSET		8
#define PLAYER_OFF_ROPE_SENSOR_YOFFSET	7

// individual sprites
#define PLAYER_SPRITE_RIGHT_STAND		0
#define PLAYER_SPRITE_RIGHT_RUN0		1
#define PLAYER_SPRITE_RIGHT_RUN1_JUMP	2
#define PLAYER_SPRITE_RIGHT_RUN2		3
#define PLAYER_SPRITE_RIGHT_CLIMB		4
#define PLAYER_SPRITE_LEFT_CLIMB		5
#define PLAYER_SPRITE_LEFT_STAND		6
#define PLAYER_SPRITE_LEFT_RUN0			7
#define PLAYER_SPRITE_LEFT_RUN1_JUMP	8
#define PLAYER_SPRITE_LEFT_RUN2			9

// used for animation
// - run is always 0 to 3, no matter what direction
// the player is facing. the correct sprite is
// chosen right before drawing.
// - climb alternates between frames 4 and 5, which
// match the sprites above.
// - standing is run frame 0
// - jumping is run frame 2
#define PLAYER_RUN_FRAME_0_STAND		0
#define PLAYER_RUN_FRAME_1				1
#define PLAYER_RUN_FRAME_2_JUMP			2
#define PLAYER_RUN_FRAME_3				3
#define PLAYER_CLIMB_FRAME_0			4
#define PLAYER_CLIMB_FRAME_1			5
#define PLAYER_FRAME_COUNT				6

// used to determine whether the player
// is touching the ground
const dl_u16 playerGroundCollisionMasks[4] =
{
	0x03c0, // 0000001111000000b
    0x00f0, // 0000000011110000b
    0x003c, // 0000000000111100b
    0x0f00, // 0000111100000000b
};

// used to determine whether the player
// is touching a rope.
const dl_u16 ropeCollisionMasks[4] = 
{
    0x0300, // 0000001100000000b
    0x00c0, // 0000000011000000b
    0x0030, // 0000000000110000b
    0x0c00, // 0000110000000000b
};

void playerKill(void)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;

	playerData->speedx = 0;
	playerData->speedy = 0;
	playerData->regenerationCounter = 0;
	playerData->isDead = TRUE;

	Sound_Stop(SOUND_RUN);
	Sound_Stop(SOUND_CLIMB_UP);
	Sound_Stop(SOUND_CLIMB_DOWN);

	if (playerData->state == PLAYER_STATE_STAND ||
		playerData->state == PLAYER_STATE_RUN)
	{
		playerData->state = PLAYER_STATE_SPLAT;
		Sound_Play(SOUND_SPLAT, FALSE);
		playerData->cantMoveCounter = PLAYER_SPLAT_WAIT_TIME;
	}
	else if (playerData->state == PLAYER_STATE_CLIMB ||
			 playerData->state == PLAYER_STATE_HANG_LEFT ||
			 playerData->state == PLAYER_STATE_HANG_RIGHT)
	{
		// the original doesn't count a player on a rope as in the air, so there's no mid-air
		// pause: the player drops straight away and splats on landing (downland.asm:1172-1207)
		playerData->state = PLAYER_STATE_FALL;
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		playerData->jumpAirCounter = 0;
		playerData->preserveAirMomentum = FALSE;
	}
	else
	{
		playerData->state = PLAYER_MIDAIR_DEATH;
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		playerData->cantMoveCounter = PLAYER_MIDAIR_DEATH_PAUSE_TIME;
		playerData->jumpAirCounter = 0;
		playerData->preserveAirMomentum = FALSE;
	}
}

dl_u8 computeSpriteNumber(dl_u8 facingDirection, dl_u8 currentFrameNumber)
{
	// if in run/stand, then compute the sprite based on direction
	if (currentFrameNumber <= PLAYER_RUN_FRAME_3)
	{
		// left is 0, right is 1.
		return facingDirection ? currentFrameNumber : currentFrameNumber + PLAYER_FRAME_COUNT;
	}
		
	// if climbing, then just return because frame number and
	// sprite numbers match for that.
	return currentFrameNumber;
}

void initPickups(RoomPickups roomPickups, 
				 const PickupPosition* roomPickupPositions,
				 const dl_u8* keyPickUpDoorIndexes)
{
	dl_u8 loop;
	int innerLoop;

	// init all the keys for all the rooms for both players

	dl_u8 pickUpTypes[NUM_PICKUPS_PER_ROOM];
	pickUpTypes[0] = PICKUP_TYPE_KEY; // the first two pickups are always keys
	pickUpTypes[1] = PICKUP_TYPE_KEY;

	for (loop = 0; loop < NUM_ROOMS; loop++)
	{
		Pickup* pickups = roomPickups[loop];

		// the last three pickups are random between diamonds and money bags
		pickUpTypes[2] = dl_rand() & 1;
		pickUpTypes[3] = dl_rand() & 1;
		pickUpTypes[4] = dl_rand() & 1;

		for (innerLoop = 0; innerLoop < NUM_PICKUPS_PER_ROOM; innerLoop++)
		{
			pickups[innerLoop].type = pickUpTypes[innerLoop];
			pickups[innerLoop].state = INIT_PICKUP_STATE;
			pickups[innerLoop].x = roomPickupPositions->x;
			pickups[innerLoop].y = roomPickupPositions->y;

			// if the pickup is a key, get the index of the door it opens
			if (innerLoop < 2)
			{
				pickups[innerLoop].doorUnlockIndex = *keyPickUpDoorIndexes;
				keyPickUpDoorIndexes++;
			}
			else
			{
				pickups[innerLoop].doorUnlockIndex = 0;
			}			

			roomPickupPositions++;
		}
	}
}

void initDoors(dl_u8* doorStateData, const dl_u8* offsetsToDoorsAlreadyActivated)
{
	dl_u8 alreadyOpenedState = 0x3; // set the two bits for each player

	dl_memset(doorStateData, 0, DOOR_TOTAL_COUNT);

	while (*offsetsToDoorsAlreadyActivated != 0xff)
	{
		doorStateData[*offsetsToDoorsAlreadyActivated] = alreadyOpenedState;

		offsetsToDoorsAlreadyActivated++;
	}
}

void playerStartGameLoop(PlayerData* playerData)
{
	const dl_u8* keyPickUpDoorIndexes = gameData_gameCompletionCount == 0 ? res_keyPickUpDoorIndexes : res_keyPickUpDoorIndexesHardMode;

	playerData->facingDirection = PLAYER_FACING_LEFT;

	initPickups(gameData_pickups, 
				res_roomPickupPositions,
				keyPickUpDoorIndexes);

	initDoors(gameData_doorStateData, 
			  res_offsetsToDoorsAlreadyActivated);
}



void Player_CompleteGameLoop(void)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;

	gameData_gameCompletionCount++;
	playerData->score += GAME_LOOP_FINISHED_BONUS_POINTS;
	playerStartGameLoop(playerData);
}

void Player_GameInit(PlayerData* playerData)
{
	dl_u8 loop;

	playerStartGameLoop(playerData);

	playerData->lastDoor = NULL;
	playerData->lives = PLAYER_START_LIVES;
	playerData->isDead = 0;
	playerData->gameOver = FALSE;
	playerData->score = 0;

	// init timers
	for (loop = 0; loop < NUM_ROOMS; loop++)
		playerData->roomTimers[loop] = ROOM_TIMER_DEFAULT;
}

void Player_RoomInit(void)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;

	// setup initial state for room

	if (playerData->isDead)
	{
		// we've died in a room and need to regenerate
		Player_StartRegen();
		playerData->isDead = FALSE;
	}
	else if (playerData->lastDoor)
	{	
		// we've entered a room
		if (playerData->state != PLAYER_STATE_DEBUG)
			playerData->state = PLAYER_STATE_STAND;

		// we've gone through a door
		playerData->x = SET_HIGH_BYTE(playerData->lastDoor->xLocationInNextRoom);
		playerData->y = SET_HIGH_BYTE(playerData->lastDoor->yLocationInNextRoom);
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
	}
	else
	{
		// we're starting the game
		playerData->state = PLAYER_STATE_STAND;
		Player_StartRegen();
		playerData->x = SET_HIGH_BYTE(PLAYER_START_X);
		playerData->y = SET_HIGH_BYTE(PLAYER_START_Y);
	}

	playerData->splatFrameNumber = 0;

	playerData->speedx = 0;
	playerData->speedy = 0;

	playerData->preserveAirMomentum = FALSE;
	playerData->isIgnoringRopes = FALSE;
	playerData->cantJumpAfterLandingCounter = 0;
	playerData->isJumpPressWaiting = FALSE;

	playerData->currentSpriteNumber = computeSpriteNumber(playerData->facingDirection, playerData->currentFrameNumber);
}

void Player_StartRegen(void)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;

	playerData->state = PLAYER_STATE_REGENERATION;
	playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
	playerData->regenerationCounter = PLAYER_REGENERATION_TIME;
	playerData->cantMoveCounter = PLAYER_REGENERATION_IMMOBILE_TIME;
}

void Player_Update(const DoorInfoData* doorInfoData)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;
	const DoorInfo* doorInfoRunner;
	dl_u8 testResult;
	dl_u8 processLeftRight;
	dl_u8 loop;
	dl_u8 jumpFromGround = FALSE;
	// the run sound starts after the wall test, so running into a wall stays silent
	dl_u8 requestRunSound = FALSE;

	playerData->globalAnimationCounter++;

	if (playerData->state == PLAYER_MIDAIR_DEATH)
	{
		if (playerData->cantMoveCounter)
			playerData->cantMoveCounter--;

		playerData->facingDirection = playerData->cantMoveCounter & 4 ? PLAYER_FACING_LEFT : PLAYER_FACING_RIGHT;

		if (!playerData->cantMoveCounter)
		{
			playerData->state = PLAYER_STATE_FALL;
		}
	}
	else if (playerData->state == PLAYER_STATE_SPLAT)
	{
		if (playerData->cantMoveCounter == PLAYER_SPLAT_ANIMATION_TRIGGER_TIME)
		{
			playerData->splatFrameNumber = 1;
		}

		if (playerData->cantMoveCounter)
			playerData->cantMoveCounter--;

		if (!playerData->cantMoveCounter)
		{
			if (playerData->lives)
			{
				playerData->lives--;
			}
			else
			{
				playerData->gameOver = TRUE;
			}
		}

		return;
	}

#ifdef DEV_MODE
	if (joystickState_debugStatePressed)
	{
		Sound_Stop(SOUND_RUN);
		Sound_Stop(SOUND_CLIMB_UP);
		Sound_Stop(SOUND_CLIMB_DOWN);

		if (playerData->state != PLAYER_STATE_DEBUG)
		{
			playerData->state = PLAYER_STATE_DEBUG;
			playerData->speedy = 0;
			playerData->speedx = 0;
		}
		else
		{	
			playerData->regenerationCounter = 0;
			playerData->cantMoveCounter = 0;
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
			playerData->state = PLAYER_STATE_JUMP;
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
			playerData->speedy = 0;
			playerData->preserveAirMomentum = TRUE;
			playerData->jumpAirCounter = 1;
		}
	}


	if (playerData->state == PLAYER_STATE_DEBUG)
	{
		// apply side movement if a direction was held
		if (joystickState_leftDown)
		{
			playerData->x -= PLAYER_DEBUG_SPEED;
		}
		else if (joystickState_rightDown)
		{
			playerData->x += PLAYER_DEBUG_SPEED;
		}

		if (joystickState_upDown)
		{
			playerData->y -= PLAYER_DEBUG_SPEED;
		}	
		else if (joystickState_downDown)
		{
			playerData->y += PLAYER_DEBUG_SPEED;
		}
	}
#endif

	if (playerData->state == PLAYER_STATE_REGENERATION)
	{
		if (joystickState_leftDown ||
			joystickState_rightDown ||
			joystickState_upDown ||
			joystickState_downDown)
		{
			playerData->regenerationCounter = 0;
		}

		if (playerData->regenerationCounter)
			playerData->regenerationCounter--;

		if (playerData->cantMoveCounter)
			playerData->cantMoveCounter--;

		if (!playerData->cantMoveCounter && 
			!playerData->regenerationCounter)
		{
			playerData->state = PLAYER_STATE_STAND;
			playerData->isDead = FALSE;
			playerData->splatFrameNumber = 0;
		}
	}

	// the original blocks jumping for a few frames after landing; a press made meanwhile
	// still jumps when the block ends, if the button is held until then
	if (playerData->state == PLAYER_STATE_STAND ||
		playerData->state == PLAYER_STATE_RUN)
	{
		if (joystickState_jumpPressed)
		{
			playerData->isJumpPressWaiting = TRUE;
		}

		if (!joystickState_jumpDown)
		{
			playerData->isJumpPressWaiting = FALSE;
		}

		if (playerData->isJumpPressWaiting && !playerData->cantJumpAfterLandingCounter)
		{
			jumpFromGround = TRUE;
			playerData->isJumpPressWaiting = FALSE;
		}

		if (playerData->cantJumpAfterLandingCounter)
		{
			playerData->cantJumpAfterLandingCounter--;
		}
	}

	// a direction held while standing starts the run on this frame, so the
	// player moves at once, as in the original
	if (playerData->state == PLAYER_STATE_STAND &&
		!jumpFromGround &&
		(joystickState_leftDown || joystickState_rightDown))
	{
		playerData->state = PLAYER_STATE_RUN;
		playerData->speedx = 0;
	}

	if (playerData->state == PLAYER_STATE_STAND)
	{
		playerData->speedx = 0;
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;

		if (jumpFromGround)
		{
			playerData->speedy = 0xff61;
			playerData->jumpAirCounter = PLAYER_JUMP_AIR_COUNT;
			playerData->state = PLAYER_STATE_JUMP;
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
			Sound_Play(SOUND_JUMP, FALSE);

			// apply side movement if a direction was held
			if (joystickState_leftDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_LEFT;
				playerData->facingDirection = PLAYER_FACING_LEFT;
			}
			else if (joystickState_rightDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_RIGHT;
				playerData->facingDirection = PLAYER_FACING_RIGHT;
			}
		}
	}

	else if (playerData->state == PLAYER_STATE_RUN)
	{
		if (jumpFromGround)
		{
			playerData->speedy = 0xff61;
			playerData->jumpAirCounter = PLAYER_JUMP_AIR_COUNT;
			playerData->state = PLAYER_STATE_JUMP;
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
			Sound_Stop(SOUND_RUN);
			Sound_Play(SOUND_JUMP, FALSE);

			if (joystickState_leftDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_LEFT;
				playerData->facingDirection = PLAYER_FACING_LEFT;
			}
			else if (joystickState_rightDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_RIGHT;
				playerData->facingDirection = PLAYER_FACING_RIGHT;
			}
		}
		else
		{
			if (joystickState_leftDown)
			{
				if (!playerData->speedx)
				{
					requestRunSound = TRUE;
				}

				playerData->speedx = PLAYER_RUN_SPEED_LEFT;
				playerData->facingDirection = PLAYER_FACING_LEFT;
			}
			else if (joystickState_rightDown)
			{
				if (!playerData->speedx)
				{
					requestRunSound = TRUE;
				}

				playerData->speedx = PLAYER_RUN_SPEED_RIGHT;
				playerData->facingDirection = PLAYER_FACING_RIGHT;
			}
			else
			{
				playerData->state = PLAYER_STATE_STAND;
				playerData->speedx = 0;
				Sound_Stop(SOUND_RUN);
			}

			playerData->currentFrameNumber = (playerData->globalAnimationCounter >> 2) & 0x3;

			// if still in run, check for falling
			if (!TOUCHES_TERRAIN(testTerrainCollision(GET_HIGH_BYTE(playerData->x), 
													  GET_HIGH_BYTE(playerData->y) + PLAYER_GROUND_SENSOR_YOFFSET, 
													  playerGroundCollisionMasks)))
			{
				Sound_Stop(SOUND_RUN);
				playerData->state = PLAYER_STATE_FALL;
			}
		}
	}

	else if (playerData->state == PLAYER_STATE_JUMP)
	{
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		playerData->jumpAirCounter--;
		playerData->preserveAirMomentum = TRUE;
		playerData->speedy += 3; // apply gravity
		if (!playerData->jumpAirCounter)
		{
			playerData->state = PLAYER_STATE_FALL;
			playerData->speedy = 0;
			playerData->isIgnoringRopes = FALSE;
		}
	}
	else if (playerData->state == PLAYER_STATE_FALL)
	{
		// the original decides whether a landing kills from the speed it fell at on the frame
		// before, without this frame's gravity (downland.asm:1164-1170)
		dl_u16 speedYBeforeGravity = playerData->speedy;

		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		playerData->speedy += 6; // apply more gravity

		if (playerData->speedy > PLAYER_MAX_FALL_SPEED)
		{
			playerData->speedy = PLAYER_MAX_FALL_SPEED;
			playerData->preserveAirMomentum = FALSE;
		}

		if (!playerData->preserveAirMomentum)
		{
			// when past the max fall speed, reduce the x speed
			// like the player is losing momentum.
			if (playerData->facingDirection == PLAYER_FACING_LEFT)
			{
				if (playerData->speedx != 0)
					playerData->speedx++;
			}
			else
			{
				if (playerData->speedx > 0)
					playerData->speedx--;
			}
		}

		//// reduce x speed while falling by a little
		//if (playerData->speedx)
		//	playerData->facingDirection == PLAYER_FACING_LEFT ? playerData->speedx++ : playerData->speedx--;

		if (TOUCHES_TERRAIN(testTerrainCollision(GET_HIGH_BYTE(playerData->x), 
												 GET_HIGH_BYTE(playerData->y) + PLAYER_GROUND_SENSOR_YOFFSET, 
												 playerGroundCollisionMasks)))
		{
			dl_u8 killPlayer = (speedYBeforeGravity == PLAYER_MAX_FALL_SPEED || playerData->isDead);

			playerData->state = PLAYER_STATE_STAND;
			playerData->preserveAirMomentum = FALSE;
			playerData->speedy = 0;
			playerData->cantJumpAfterLandingCounter = PLAYER_CANT_JUMP_AFTER_LANDING_TIME;
			playerData->isJumpPressWaiting = FALSE;

			if (killPlayer)
			{
				playerKill();
				return;
			}

			Sound_Play(SOUND_LAND, FALSE);
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
	}
	else if (playerData->state == PLAYER_STATE_CLIMB)
	{
		// the original's joystick reading lets left or right override up or down, so a
		// diagonal on a rope goes one-handed instead of climbing (downland.asm:6502-6532)
		BOOL horizontalDirectionHeld = joystickState_leftDown || joystickState_rightDown;

		playerData->speedy = 0;
		testResult = testTerrainCollision(GET_HIGH_BYTE(playerData->x), 
										  GET_HIGH_BYTE(playerData->y) + PLAYER_OFF_ROPE_SENSOR_YOFFSET, 
										  ropeCollisionMasks);

		processLeftRight = TRUE;

		if (joystickState_jumpPressed)
		{
			// apply side movement if a direction was held
			if (joystickState_leftDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_LEFT;
				playerData->facingDirection = PLAYER_FACING_LEFT;
				playerData->speedy = 0xff61;
				playerData->preserveAirMomentum = FALSE;
				playerData->jumpAirCounter = PLAYER_JUMP_AIR_COUNT;
				playerData->state = PLAYER_STATE_JUMP;
				playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
				Sound_Stop(SOUND_CLIMB_UP);
				Sound_Stop(SOUND_CLIMB_DOWN);
				Sound_Play(SOUND_JUMP, FALSE);
				playerData->isIgnoringRopes = TRUE;
			}
			else if (joystickState_rightDown)
			{
				playerData->speedx = PLAYER_RUN_SPEED_RIGHT;
				playerData->facingDirection = PLAYER_FACING_RIGHT;
				playerData->speedy = 0xff61;
				playerData->preserveAirMomentum = FALSE;
				playerData->jumpAirCounter = PLAYER_JUMP_AIR_COUNT;
				playerData->state = PLAYER_STATE_JUMP;
				playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
				Sound_Stop(SOUND_CLIMB_UP);
				Sound_Stop(SOUND_CLIMB_DOWN);
				Sound_Play(SOUND_JUMP, FALSE);
				playerData->isIgnoringRopes = TRUE;
			}

			processLeftRight = FALSE;
		}
		else if (joystickState_upDown && !horizontalDirectionHeld)
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter = 0;

			if (!playerData->speedy)
			{
				Sound_Play(SOUND_CLIMB_UP, TRUE);
			}

			playerData->speedy = PLAYER_CLIMB_UP_SPEED;

			playerData->currentFrameNumber = ((playerData->globalAnimationCounter >> 3) & 0x1) + 4;

			if (!TOUCHES_VINE(testResult))
			{
				playerData->speedy = 0;
				playerData->currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				Sound_Stop(SOUND_CLIMB_UP);
			}

			processLeftRight = FALSE;
		}	
		else if (joystickState_downDown && !horizontalDirectionHeld)
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter = 0;

			if (!playerData->speedy)
			{
				Sound_Play(SOUND_CLIMB_DOWN, TRUE);
			}

			playerData->speedy = PLAYER_CLIMB_DOWN_SPEED;
			playerData->currentFrameNumber = ((playerData->globalAnimationCounter >> 3) & 0x1) + 4;

			if (!TOUCHES_VINE(testResult))
			{
				playerData->state = PLAYER_STATE_FALL;
				Sound_Stop(SOUND_CLIMB_DOWN);
			}

			processLeftRight = FALSE;
		}
		else
		{
			Sound_Stop(SOUND_CLIMB_UP);
			Sound_Stop(SOUND_CLIMB_DOWN);
		}

		if (processLeftRight)
		{

			if (joystickState_leftDown)
			{
				Sound_Stop(SOUND_CLIMB_UP);
				Sound_Stop(SOUND_CLIMB_DOWN);

				playerData->holdRightCounter = 0;
				playerData->holdLeftCounter++;
				playerData->facingDirection = PLAYER_FACING_LEFT;
				if (playerData->holdLeftCounter > PLAYER_ROPE_HOLD_COUNT)
				{
					playerData->state = PLAYER_STATE_HANG_LEFT;
					playerData->x -= 4 << 8;
					playerData->holdLeftCounter = 0;
				}
			}
			else if (joystickState_rightDown)
			{
				Sound_Stop(SOUND_CLIMB_UP);
				Sound_Stop(SOUND_CLIMB_DOWN);

				playerData->holdLeftCounter = 0;
				playerData->holdRightCounter++;
				playerData->facingDirection = PLAYER_FACING_RIGHT;

				if (playerData->holdRightCounter > PLAYER_ROPE_HOLD_COUNT)
				{
					playerData->state = PLAYER_STATE_HANG_RIGHT;
					playerData->x += 4 << 8;
					playerData->holdRightCounter = 0;
				}
			}
			else
			{
				playerData->holdLeftCounter = 0;
				playerData->holdRightCounter = 0;
			}
		}
	}
	else if (playerData->state == PLAYER_STATE_HANG_LEFT)
	{
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;

		if (joystickState_leftDown)
		{
			playerData->holdRightCounter = 0;
			playerData->holdLeftCounter++;
			playerData->facingDirection = PLAYER_FACING_LEFT;

			if (playerData->holdLeftCounter > PLAYER_ROPE_HOLD_COUNT)
			{
				playerData->state = PLAYER_STATE_FALL;
				playerData->x -= 4 << 8;
				playerData->holdLeftCounter = 0;
			}
		}
		else if (joystickState_rightDown)
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter++;
			playerData->facingDirection = PLAYER_FACING_RIGHT;

			if (playerData->holdRightCounter > PLAYER_ROPE_HOLD_COUNT)
			{
				playerData->state = PLAYER_STATE_CLIMB;
				playerData->currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				playerData->x += 4 << 8;
				playerData->holdRightCounter = 0;
			}
		}
		else
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter = 0;
		}
	}
	else if (playerData->state == PLAYER_STATE_HANG_RIGHT)
	{
		playerData->currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;

		if (joystickState_leftDown)
		{
			playerData->holdRightCounter = 0;
			playerData->holdLeftCounter++;
			playerData->facingDirection = PLAYER_FACING_LEFT;

			if (playerData->holdLeftCounter > PLAYER_ROPE_HOLD_COUNT)
			{
				playerData->state = PLAYER_STATE_CLIMB;
				playerData->currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				playerData->x -= 4 << 8;
				playerData->holdLeftCounter = 0;
			}
		}
		else if (joystickState_rightDown)
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter++;
			playerData->facingDirection = PLAYER_FACING_RIGHT;
			if (playerData->holdRightCounter > PLAYER_ROPE_HOLD_COUNT)
			{
				playerData->state = PLAYER_STATE_FALL;
				playerData->x += 4 << 8;
				playerData->holdRightCounter = 0;
			}
		}
		else
		{
			playerData->holdLeftCounter = 0;
			playerData->holdRightCounter = 0;
		}

	}

	playerData->x += playerData->speedx;
	playerData->y += playerData->speedy;

	// if in the air, check for ropes
	if ((playerData->state == PLAYER_STATE_JUMP ||
		playerData->state == PLAYER_STATE_FALL) &&
		!playerData->isDead)
	{
		dl_u8 testResult = testTerrainCollision(GET_HIGH_BYTE(playerData->x), 
											 GET_HIGH_BYTE(playerData->y) + PLAYER_ROPE_SENSOR_YOFFSET, 
											 ropeCollisionMasks);
		// like the original, the rope jumped from is ignored until the rope sensor has
		// left it; after that, any rope the sensor touches is grabbed
		if (TOUCHES_VINE(testResult))
		{
			if (!playerData->isIgnoringRopes)
			{
				Sound_Stop(SOUND_JUMP);
				playerData->state = PLAYER_STATE_CLIMB;
				playerData->speedx = 0;
				playerData->speedy = 0;
				playerData->preserveAirMomentum = FALSE;
				playerData->holdLeftCounter = 0;
				playerData->holdRightCounter = 0;
				playerData->currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				playerData->jumpAirCounter = 0;
			}
		}
		else
		{
			playerData->isIgnoringRopes = FALSE;
		}
	}

	// wall detection when moving
	if (TOUCHES_TERRAIN(testTerrainCollision(GET_HIGH_BYTE(playerData->x), 
						GET_HIGH_BYTE(playerData->y) + PLAYER_WALL_SENSOR_YOFFSET, 
						playerGroundCollisionMasks)))
	{
		playerData->x -= playerData->speedx;

		if (playerData->state == PLAYER_STATE_RUN)
		{
			playerData->speedx = 0;
			playerData->state = PLAYER_STATE_STAND;
			Sound_Stop(SOUND_RUN);
			requestRunSound = FALSE;
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
		else if (playerData->state == PLAYER_STATE_JUMP)
		{
			Sound_Stop(SOUND_JUMP);
			playerData->speedx = -playerData->speedx;
			playerData->jumpAirCounter = 1;
			playerData->facingDirection = !playerData->facingDirection;
		}
		else if (playerData->state == PLAYER_STATE_FALL)
		{
			Sound_Stop(SOUND_JUMP);
			// the original shows the standing frame while falling against a wall
			playerData->currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
	}

	if (requestRunSound)
	{
		Sound_Play(SOUND_RUN, TRUE);
	}

	// from the frame number, get the actual sprite to use
	playerData->currentSpriteNumber = computeSpriteNumber(playerData->facingDirection, playerData->currentFrameNumber);

	// door touching check
	doorInfoRunner = doorInfoData->doorInfos;

	for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
	{
		if (GET_HIGH_BYTE(playerData->y) == doorInfoRunner->y &&
			GET_HIGH_BYTE(playerData->x) == doorInfoRunner->x)
		{
			if (gameData_doorStateData[doorInfoRunner->globalDoorIndex] & playerData->playerMask)
			{
				// jump to next room
				Sound_Stop(SOUND_RUN);
				Sound_Stop(SOUND_JUMP);
				playerData->lastDoor = doorInfoRunner;
				return;
			}
		}

		doorInfoRunner++;
	}
}
