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
#define PLAYER_ROPE_STEP		(4 << 8) // how far the player moves to hang from a rope, or let go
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

static void stopClimbSounds(void);

void playerKill(void)
{
	gameData_currentPlayer.speedx = 0;
	gameData_currentPlayer.speedy = 0;
	gameData_currentPlayer.regenerationCounter = 0;
	gameData_currentPlayer.isDead = TRUE;

	Sound_Stop(SOUND_RUN);
	stopClimbSounds();

	if (gameData_currentPlayer.state == PLAYER_STATE_STAND ||
		gameData_currentPlayer.state == PLAYER_STATE_RUN)
	{
		gameData_currentPlayer.state = PLAYER_STATE_SPLAT;
		Sound_Play(SOUND_SPLAT, FALSE);
		gameData_currentPlayer.cantMoveCounter = PLAYER_SPLAT_WAIT_TIME;
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_CLIMB ||
			 gameData_currentPlayer.state == PLAYER_STATE_HANG_LEFT ||
			 gameData_currentPlayer.state == PLAYER_STATE_HANG_RIGHT)
	{
		// the original doesn't count a player on a rope as in the air, so there's no mid-air
		// pause: the player drops straight away and splats on landing (downland.asm:1172-1207)
		gameData_currentPlayer.state = PLAYER_STATE_FALL;
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		gameData_currentPlayer.jumpAirCounter = 0;
		gameData_currentPlayer.preserveAirMomentum = FALSE;
	}
	else
	{
		gameData_currentPlayer.state = PLAYER_MIDAIR_DEATH;
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		gameData_currentPlayer.cantMoveCounter = PLAYER_MIDAIR_DEATH_PAUSE_TIME;
		gameData_currentPlayer.jumpAirCounter = 0;
		gameData_currentPlayer.preserveAirMomentum = FALSE;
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
	dl_u8 innerLoop;

	// init all the keys for all the rooms for both players

	dl_u8 pickUpTypes[NUM_PICKUPS_PER_ROOM];
	pickUpTypes[0] = PICKUP_TYPE_KEY; // the first two pickups are always keys
	pickUpTypes[1] = PICKUP_TYPE_KEY;

	for (loop = 0; loop < NUM_ROOMS; loop++)
	{
		Pickup* pickups = roomPickups[loop];

		// the last three pickups are random between diamonds and money bags
		pickUpTypes[2] = dl_rand() % 2;
		pickUpTypes[3] = dl_rand() % 2;
		pickUpTypes[4] = dl_rand() % 2;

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
	gameData_gameCompletionCount++;
	gameData_currentPlayer.score += GAME_LOOP_FINISHED_BONUS_POINTS;
	playerStartGameLoop(&gameData_currentPlayer);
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
	// setup initial state for room

	if (gameData_currentPlayer.isDead)
	{
		// we've died in a room and need to regenerate
		Player_StartRegen();
		gameData_currentPlayer.isDead = FALSE;
	}
	else if (gameData_currentPlayer.lastDoor)
	{	
		// we've entered a room
		if (gameData_currentPlayer.state != PLAYER_STATE_DEBUG)
			gameData_currentPlayer.state = PLAYER_STATE_STAND;

		// we've gone through a door
		gameData_currentPlayer.x = SET_HIGH_BYTE(gameData_currentPlayer.lastDoor->xLocationInNextRoom);
		gameData_currentPlayer.y = SET_HIGH_BYTE(gameData_currentPlayer.lastDoor->yLocationInNextRoom);
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
	}
	else
	{
		// we're starting the game
		gameData_currentPlayer.state = PLAYER_STATE_STAND;
		Player_StartRegen();
		gameData_currentPlayer.x = SET_HIGH_BYTE(PLAYER_START_X);
		gameData_currentPlayer.y = SET_HIGH_BYTE(PLAYER_START_Y);
	}

	gameData_currentPlayer.splatFrameNumber = 0;

	gameData_currentPlayer.speedx = 0;
	gameData_currentPlayer.speedy = 0;

	gameData_currentPlayer.preserveAirMomentum = FALSE;
	gameData_currentPlayer.isIgnoringRopes = FALSE;
	gameData_currentPlayer.cantJumpAfterLandingCounter = 0;
	gameData_currentPlayer.isJumpPressWaiting = FALSE;

	gameData_currentPlayer.currentSpriteNumber = computeSpriteNumber(gameData_currentPlayer.facingDirection, gameData_currentPlayer.currentFrameNumber);
}

void Player_StartRegen(void)
{
	gameData_currentPlayer.state = PLAYER_STATE_REGENERATION;
	gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
	gameData_currentPlayer.regenerationCounter = PLAYER_REGENERATION_TIME;
	gameData_currentPlayer.cantMoveCounter = PLAYER_REGENERATION_IMMOBILE_TIME;
}

// Tests the terrain at the player's position: see testTerrainCollision.
static dl_u8 testPlayerTerrain(dl_u8 yOffset, const dl_u16* collisionMasks)
{
	return testTerrainCollision(gameData_currentPlayer.x, gameData_currentPlayer.y, yOffset, collisionMasks);
}

static void stopClimbSounds(void)
{
	Sound_Stop(SOUND_CLIMB_UP);
	Sound_Stop(SOUND_CLIMB_DOWN);
}

// Runs the way the joystick is held, if it's held left or right; returns whether it is.
static BOOL runInHeldDirection(void)
{
	if (joystickState_leftDown)
	{
		gameData_currentPlayer.speedx = PLAYER_RUN_SPEED_LEFT;
		gameData_currentPlayer.facingDirection = PLAYER_FACING_LEFT;
		return TRUE;
	}

	if (joystickState_rightDown)
	{
		gameData_currentPlayer.speedx = PLAYER_RUN_SPEED_RIGHT;
		gameData_currentPlayer.facingDirection = PLAYER_FACING_RIGHT;
		return TRUE;
	}

	return FALSE;
}

static void startJump(void)
{
	gameData_currentPlayer.speedy = PLAYER_JUMP_SPEED;
	gameData_currentPlayer.jumpAirCounter = PLAYER_JUMP_AIR_COUNT;
	gameData_currentPlayer.state = PLAYER_STATE_JUMP;
	gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
	Sound_Play(SOUND_JUMP, FALSE);
}

// A step along the rope, into a new state: back to climbing, the climb starts on its first frame.
static void changeRopeState(dl_u8 newState)
{
	gameData_currentPlayer.state = newState;

	if (newState == PLAYER_STATE_CLIMB)
	{
		gameData_currentPlayer.currentFrameNumber = PLAYER_CLIMB_FRAME_0;
	}
}

// Holding left or right on a rope: held long enough, the player steps that way, into the state
// given for that side.
static void holdOnRope(dl_u8 stateAfterLeft, dl_u8 stateAfterRight)
{
	if (joystickState_leftDown)
	{
		gameData_currentPlayer.holdRightCounter = 0;
		gameData_currentPlayer.holdLeftCounter++;
		gameData_currentPlayer.facingDirection = PLAYER_FACING_LEFT;

		if (gameData_currentPlayer.holdLeftCounter > PLAYER_ROPE_HOLD_COUNT)
		{
			gameData_currentPlayer.x -= PLAYER_ROPE_STEP;
			gameData_currentPlayer.holdLeftCounter = 0;
			changeRopeState(stateAfterLeft);
		}
	}
	else if (joystickState_rightDown)
	{
		gameData_currentPlayer.holdLeftCounter = 0;
		gameData_currentPlayer.holdRightCounter++;
		gameData_currentPlayer.facingDirection = PLAYER_FACING_RIGHT;

		if (gameData_currentPlayer.holdRightCounter > PLAYER_ROPE_HOLD_COUNT)
		{
			gameData_currentPlayer.x += PLAYER_ROPE_STEP;
			gameData_currentPlayer.holdRightCounter = 0;
			changeRopeState(stateAfterRight);
		}
	}
	else
	{
		gameData_currentPlayer.holdLeftCounter = 0;
		gameData_currentPlayer.holdRightCounter = 0;
	}
}

void Player_Update(const DoorInfoData* doorInfoData)
{
	const DoorInfo* doorInfoRunner;
	dl_u8 testResult;
	dl_u8 loop;
	dl_u8 jumpFromGround = FALSE;
	// the run sound starts after the wall test, so running into a wall stays silent
	dl_u8 requestRunSound = FALSE;

	gameData_currentPlayer.globalAnimationCounter++;

	if (gameData_currentPlayer.state == PLAYER_MIDAIR_DEATH)
	{
		if (gameData_currentPlayer.cantMoveCounter)
			gameData_currentPlayer.cantMoveCounter--;

		gameData_currentPlayer.facingDirection = gameData_currentPlayer.cantMoveCounter & 4 ? PLAYER_FACING_LEFT : PLAYER_FACING_RIGHT;

		if (!gameData_currentPlayer.cantMoveCounter)
		{
			gameData_currentPlayer.state = PLAYER_STATE_FALL;
		}
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_SPLAT)
	{
		if (gameData_currentPlayer.cantMoveCounter == PLAYER_SPLAT_ANIMATION_TRIGGER_TIME)
		{
			gameData_currentPlayer.splatFrameNumber = 1;
		}

		if (gameData_currentPlayer.cantMoveCounter)
			gameData_currentPlayer.cantMoveCounter--;

		if (!gameData_currentPlayer.cantMoveCounter)
		{
			if (gameData_currentPlayer.lives)
			{
				gameData_currentPlayer.lives--;
			}
			else
			{
				gameData_currentPlayer.gameOver = TRUE;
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

		if (gameData_currentPlayer.state != PLAYER_STATE_DEBUG)
		{
			gameData_currentPlayer.state = PLAYER_STATE_DEBUG;
			gameData_currentPlayer.speedy = 0;
			gameData_currentPlayer.speedx = 0;
		}
		else
		{	
			gameData_currentPlayer.regenerationCounter = 0;
			gameData_currentPlayer.cantMoveCounter = 0;
			gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
			gameData_currentPlayer.state = PLAYER_STATE_JUMP;
			gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
			gameData_currentPlayer.speedy = 0;
			gameData_currentPlayer.preserveAirMomentum = TRUE;
			gameData_currentPlayer.jumpAirCounter = 1;
		}
	}


	if (gameData_currentPlayer.state == PLAYER_STATE_DEBUG)
	{
		// apply side movement if a direction was held
		if (joystickState_leftDown)
		{
			gameData_currentPlayer.x -= PLAYER_DEBUG_SPEED;
		}
		else if (joystickState_rightDown)
		{
			gameData_currentPlayer.x += PLAYER_DEBUG_SPEED;
		}

		if (joystickState_upDown)
		{
			gameData_currentPlayer.y -= PLAYER_DEBUG_SPEED;
		}	
		else if (joystickState_downDown)
		{
			gameData_currentPlayer.y += PLAYER_DEBUG_SPEED;
		}
	}
#endif

	if (gameData_currentPlayer.state == PLAYER_STATE_REGENERATION)
	{
		if (joystickState_leftDown ||
			joystickState_rightDown ||
			joystickState_upDown ||
			joystickState_downDown)
		{
			gameData_currentPlayer.regenerationCounter = 0;
		}

		if (gameData_currentPlayer.regenerationCounter)
			gameData_currentPlayer.regenerationCounter--;

		if (gameData_currentPlayer.cantMoveCounter)
			gameData_currentPlayer.cantMoveCounter--;

		if (!gameData_currentPlayer.cantMoveCounter && 
			!gameData_currentPlayer.regenerationCounter)
		{
			gameData_currentPlayer.state = PLAYER_STATE_STAND;
			gameData_currentPlayer.isDead = FALSE;
			gameData_currentPlayer.splatFrameNumber = 0;
		}
	}

	// the original blocks jumping for a few frames after landing; a press made meanwhile
	// still jumps when the block ends, if the button is held until then
	if (gameData_currentPlayer.state == PLAYER_STATE_STAND ||
		gameData_currentPlayer.state == PLAYER_STATE_RUN)
	{
		if (joystickState_jumpPressed)
		{
			gameData_currentPlayer.isJumpPressWaiting = TRUE;
		}

		if (!joystickState_jumpDown)
		{
			gameData_currentPlayer.isJumpPressWaiting = FALSE;
		}

		if (gameData_currentPlayer.isJumpPressWaiting && !gameData_currentPlayer.cantJumpAfterLandingCounter)
		{
			jumpFromGround = TRUE;
			gameData_currentPlayer.isJumpPressWaiting = FALSE;
		}

		if (gameData_currentPlayer.cantJumpAfterLandingCounter)
		{
			gameData_currentPlayer.cantJumpAfterLandingCounter--;
		}
	}

	// a direction held while standing starts the run on this frame, so the
	// player moves at once, as in the original
	if (gameData_currentPlayer.state == PLAYER_STATE_STAND &&
		!jumpFromGround &&
		(joystickState_leftDown || joystickState_rightDown))
	{
		gameData_currentPlayer.state = PLAYER_STATE_RUN;
		gameData_currentPlayer.speedx = 0;
	}

	if (gameData_currentPlayer.state == PLAYER_STATE_STAND)
	{
		gameData_currentPlayer.speedx = 0;
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;

		if (jumpFromGround)
		{
			startJump();
			runInHeldDirection();
		}
	}

	else if (gameData_currentPlayer.state == PLAYER_STATE_RUN)
	{
		if (jumpFromGround)
		{
			Sound_Stop(SOUND_RUN);
			startJump();
			runInHeldDirection();
		}
		else
		{
			// the run sound starts when the player sets off
			if (!gameData_currentPlayer.speedx && (joystickState_leftDown || joystickState_rightDown))
			{
				requestRunSound = TRUE;
			}

			if (!runInHeldDirection())
			{
				gameData_currentPlayer.state = PLAYER_STATE_STAND;
				gameData_currentPlayer.speedx = 0;
				Sound_Stop(SOUND_RUN);
			}

			gameData_currentPlayer.currentFrameNumber = (gameData_currentPlayer.globalAnimationCounter >> 2) & 0x3;

			// if still in run, check for falling
			if (!TOUCHES_TERRAIN(testPlayerTerrain(PLAYER_GROUND_SENSOR_YOFFSET, playerGroundCollisionMasks)))
			{
				Sound_Stop(SOUND_RUN);
				gameData_currentPlayer.state = PLAYER_STATE_FALL;
			}
		}
	}

	else if (gameData_currentPlayer.state == PLAYER_STATE_JUMP)
	{
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		gameData_currentPlayer.jumpAirCounter--;
		gameData_currentPlayer.preserveAirMomentum = TRUE;
		gameData_currentPlayer.speedy += 3; // apply gravity
		if (!gameData_currentPlayer.jumpAirCounter)
		{
			gameData_currentPlayer.state = PLAYER_STATE_FALL;
			gameData_currentPlayer.speedy = 0;
			gameData_currentPlayer.isIgnoringRopes = FALSE;
		}
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_FALL)
	{
		// the original decides whether a landing kills from the speed it fell at on the frame
		// before, without this frame's gravity (downland.asm:1164-1170)
		dl_u16 speedYBeforeGravity = gameData_currentPlayer.speedy;

		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		gameData_currentPlayer.speedy += 6; // apply more gravity

		if (gameData_currentPlayer.speedy > PLAYER_MAX_FALL_SPEED)
		{
			gameData_currentPlayer.speedy = PLAYER_MAX_FALL_SPEED;
			gameData_currentPlayer.preserveAirMomentum = FALSE;
		}

		if (!gameData_currentPlayer.preserveAirMomentum)
		{
			// when past the max fall speed, reduce the x speed
			// like the player is losing momentum.
			if (gameData_currentPlayer.facingDirection == PLAYER_FACING_LEFT)
			{
				if (gameData_currentPlayer.speedx != 0)
					gameData_currentPlayer.speedx++;
			}
			else
			{
				if (gameData_currentPlayer.speedx > 0)
					gameData_currentPlayer.speedx--;
			}
		}

		//// reduce x speed while falling by a little
		//if (gameData_currentPlayer.speedx)
		//	gameData_currentPlayer.facingDirection == PLAYER_FACING_LEFT ? gameData_currentPlayer.speedx++ : gameData_currentPlayer.speedx--;

		if (TOUCHES_TERRAIN(testPlayerTerrain(PLAYER_GROUND_SENSOR_YOFFSET, playerGroundCollisionMasks)))
		{
			dl_u8 killPlayer = (speedYBeforeGravity == PLAYER_MAX_FALL_SPEED || gameData_currentPlayer.isDead);

			gameData_currentPlayer.state = PLAYER_STATE_STAND;
			gameData_currentPlayer.preserveAirMomentum = FALSE;
			gameData_currentPlayer.speedy = 0;
			gameData_currentPlayer.cantJumpAfterLandingCounter = PLAYER_CANT_JUMP_AFTER_LANDING_TIME;
			gameData_currentPlayer.isJumpPressWaiting = FALSE;

			if (killPlayer)
			{
				playerKill();
				return;
			}

			Sound_Play(SOUND_LAND, FALSE);
			gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_CLIMB)
	{
		// the original's joystick reading lets left or right override up or down, so a
		// diagonal on a rope goes one-handed instead of climbing (downland.asm:6502-6532)
		BOOL horizontalDirectionHeld = joystickState_leftDown || joystickState_rightDown;

		gameData_currentPlayer.speedy = 0;
		testResult = testPlayerTerrain(PLAYER_OFF_ROPE_SENSOR_YOFFSET, ropeCollisionMasks);

		if (joystickState_jumpPressed)
		{
			// jumping off a rope takes a direction held
			if (runInHeldDirection())
			{
				stopClimbSounds();
				startJump();
				gameData_currentPlayer.preserveAirMomentum = FALSE;
				gameData_currentPlayer.isIgnoringRopes = TRUE;
			}
		}
		else if (joystickState_upDown && !horizontalDirectionHeld)
		{
			gameData_currentPlayer.holdLeftCounter = 0;
			gameData_currentPlayer.holdRightCounter = 0;

			if (!gameData_currentPlayer.speedy)
			{
				Sound_Play(SOUND_CLIMB_UP, TRUE);
			}

			gameData_currentPlayer.speedy = PLAYER_CLIMB_UP_SPEED;

			gameData_currentPlayer.currentFrameNumber = ((gameData_currentPlayer.globalAnimationCounter >> 3) & 0x1) + 4;

			if (!TOUCHES_VINE(testResult))
			{
				gameData_currentPlayer.speedy = 0;
				gameData_currentPlayer.currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				Sound_Stop(SOUND_CLIMB_UP);
			}
		}	
		else if (joystickState_downDown && !horizontalDirectionHeld)
		{
			gameData_currentPlayer.holdLeftCounter = 0;
			gameData_currentPlayer.holdRightCounter = 0;

			if (!gameData_currentPlayer.speedy)
			{
				Sound_Play(SOUND_CLIMB_DOWN, TRUE);
			}

			gameData_currentPlayer.speedy = PLAYER_CLIMB_DOWN_SPEED;
			gameData_currentPlayer.currentFrameNumber = ((gameData_currentPlayer.globalAnimationCounter >> 3) & 0x1) + 4;

			if (!TOUCHES_VINE(testResult))
			{
				gameData_currentPlayer.state = PLAYER_STATE_FALL;
				Sound_Stop(SOUND_CLIMB_DOWN);
			}
		}
		else
		{
			stopClimbSounds();
			holdOnRope(PLAYER_STATE_HANG_LEFT, PLAYER_STATE_HANG_RIGHT);
		}
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_HANG_LEFT)
	{
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		holdOnRope(PLAYER_STATE_FALL, PLAYER_STATE_CLIMB);
	}
	else if (gameData_currentPlayer.state == PLAYER_STATE_HANG_RIGHT)
	{
		gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_2_JUMP;
		holdOnRope(PLAYER_STATE_CLIMB, PLAYER_STATE_FALL);
	}

	gameData_currentPlayer.x += gameData_currentPlayer.speedx;
	gameData_currentPlayer.y += gameData_currentPlayer.speedy;

	// if in the air, check for ropes
	if ((gameData_currentPlayer.state == PLAYER_STATE_JUMP ||
		gameData_currentPlayer.state == PLAYER_STATE_FALL) &&
		!gameData_currentPlayer.isDead)
	{
		dl_u8 testResult = testPlayerTerrain(PLAYER_ROPE_SENSOR_YOFFSET, ropeCollisionMasks);
		// like the original, the rope jumped from is ignored until the rope sensor has
		// left it; after that, any rope the sensor touches is grabbed
		if (TOUCHES_VINE(testResult))
		{
			if (!gameData_currentPlayer.isIgnoringRopes)
			{
				Sound_Stop(SOUND_JUMP);
				gameData_currentPlayer.state = PLAYER_STATE_CLIMB;
				gameData_currentPlayer.speedx = 0;
				gameData_currentPlayer.speedy = 0;
				gameData_currentPlayer.preserveAirMomentum = FALSE;
				gameData_currentPlayer.holdLeftCounter = 0;
				gameData_currentPlayer.holdRightCounter = 0;
				gameData_currentPlayer.currentFrameNumber = PLAYER_CLIMB_FRAME_0;
				gameData_currentPlayer.jumpAirCounter = 0;
			}
		}
		else
		{
			gameData_currentPlayer.isIgnoringRopes = FALSE;
		}
	}

	// wall detection when moving
	if (TOUCHES_TERRAIN(testPlayerTerrain(PLAYER_WALL_SENSOR_YOFFSET, playerGroundCollisionMasks)))
	{
		gameData_currentPlayer.x -= gameData_currentPlayer.speedx;

		if (gameData_currentPlayer.state == PLAYER_STATE_RUN)
		{
			gameData_currentPlayer.speedx = 0;
			gameData_currentPlayer.state = PLAYER_STATE_STAND;
			Sound_Stop(SOUND_RUN);
			requestRunSound = FALSE;
			gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
		else if (gameData_currentPlayer.state == PLAYER_STATE_JUMP)
		{
			Sound_Stop(SOUND_JUMP);
			gameData_currentPlayer.speedx = -gameData_currentPlayer.speedx;
			gameData_currentPlayer.jumpAirCounter = 1;
			gameData_currentPlayer.facingDirection = !gameData_currentPlayer.facingDirection;
		}
		else if (gameData_currentPlayer.state == PLAYER_STATE_FALL)
		{
			Sound_Stop(SOUND_JUMP);
			// the original shows the standing frame while falling against a wall
			gameData_currentPlayer.currentFrameNumber = PLAYER_RUN_FRAME_0_STAND;
		}
	}

	if (requestRunSound)
	{
		Sound_Play(SOUND_RUN, TRUE);
	}

	// from the frame number, get the actual sprite to use
	gameData_currentPlayer.currentSpriteNumber = computeSpriteNumber(gameData_currentPlayer.facingDirection, gameData_currentPlayer.currentFrameNumber);

	// door touching check
	doorInfoRunner = doorInfoData->doorInfos;

	for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
	{
		if (GET_HIGH_BYTE(gameData_currentPlayer.y) == doorInfoRunner->y &&
			GET_HIGH_BYTE(gameData_currentPlayer.x) == doorInfoRunner->x)
		{
			if (gameData_doorStateData[doorInfoRunner->globalDoorIndex] & gameData_currentPlayer.playerMask)
			{
				// jump to next room
				Sound_Stop(SOUND_RUN);
				Sound_Stop(SOUND_JUMP);
				gameData_currentPlayer.lastDoor = doorInfoRunner;
				return;
			}
		}

		doorInfoRunner++;
	}
}
