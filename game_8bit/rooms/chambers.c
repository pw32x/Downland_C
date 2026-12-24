#include "chambers.h"
#include "room_types.h"

#include "../game.h"
#include "../game_data.h"
#include "../drops_manager.h"
#include "../ball.h"
#include "../bird.h"
#include "../player.h"
#include "resources.h"

// frames spent in the current room. the other rooms' timers refill by one every
// frame, so they're caught up all at once when the player leaves the room.
static dl_u16 framesInRoom = 0;

// not inlined: it's called from three places, and doesn't run every frame
static NOINLINE void refillOtherRoomTimers(void)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;
	dl_u8 loop;
	dl_u8 roomNumber = playerData->currentRoom->roomNumber;
	dl_u16 timer;

	for (loop = 0; loop < NUM_ROOMS; loop++)
	{
		if (loop != roomNumber)
		{
			timer = playerData->roomTimers[loop] + framesInRoom;

			if (timer > ROOM_TIMER_DEFAULT)
			{
				timer = ROOM_TIMER_DEFAULT;
			}

			playerData->roomTimers[loop] = timer;
		}
	}

	framesInRoom = 0;
}

// the current room's timer holds while the player regenerates (downland.asm:2346-2375)
void updateTimers(dl_u8 roomNumber, dl_u16* roomTimers, BOOL countDownCurrentRoom)
{
	if (framesInRoom < ROOM_TIMER_DEFAULT)
	{
		framesInRoom++;
	}

	if (countDownCurrentRoom && roomTimers[roomNumber])
	{
		roomTimers[roomNumber]--;
	}
}

void updateTimerText(dl_u16 currentTimer)
{
#define ZEROS		 4
#define TENS		 3
#define HUNDREDS	 2
#define THOUSANDS	 1

	if (!currentTimer)
	{
		gameData_string_timer[ZEROS] = 0;
		return;
	}

	if (gameData_string_timer[ZEROS] != 0) { gameData_string_timer[ZEROS]--; return; } else { gameData_string_timer[ZEROS] = 9; }
	if (gameData_string_timer[TENS] != 0) { gameData_string_timer[TENS]--; return; } else { gameData_string_timer[TENS] = 9; }
	if (gameData_string_timer[HUNDREDS] != 0) { gameData_string_timer[HUNDREDS]--; return; } else { gameData_string_timer[HUNDREDS] = 9; }
	if (gameData_string_timer[THOUSANDS] != 0) { gameData_string_timer[THOUSANDS]--; return; } else { gameData_string_timer[THOUSANDS] = 9; }
}

void chamber_draw(dl_u8 roomNumber);

void chamber_init(const Room* room)
{
	dl_u8 roomNumber = room->roomNumber;
	PlayerData* playerData = CURRENT_PLAYER_DATA;
	dl_u16 currentTimer;

	// init drops
	DropsManager_Init(&res_roomResources[roomNumber].dropSpawnPositions,
					  roomNumber, 
					  gameData_gameCompletionCount);

	Ball_Init(roomNumber);
	Bird_Init();
	Player_RoomInit();

	convertScoreToString(playerData->score, playerData->scoreString);

	currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];
	convertTimerToString(currentTimer, gameData_string_timer);


	gameData_string_roomNumber[0] = roomNumber;
}



void chamber_update(Room* room)
{
	PlayerData* playerData = CURRENT_PLAYER_DATA;
	dl_u16 currentTimer;
	const DoorInfo* lastDoor;
	dl_u8 playerLives;
#ifndef FIXED_PLAYER_SLOT
	PlayerData* temp;
#endif

	updateTimers(playerData->currentRoom->roomNumber,
				 playerData->roomTimers,
				 playerData->state != PLAYER_STATE_REGENERATION);

	currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];

	if (playerData->state != PLAYER_STATE_REGENERATION)
	{
		updateTimerText(currentTimer);
	}

#ifndef DISABLE_ENEMIES
	DropsManager_Update(gameData_gameCompletionCount);	
#endif

	lastDoor = playerData->lastDoor;

	playerLives = playerData->lives;

	Player_Update(&res_roomResources[room->roomNumber].doorInfoData);

	// player lost a life check
	if (playerData->lives < playerLives ||
		playerData->gameOver)
	{
		// on every death, before any player switch, the original shuts
		// the bird down and gives the dying player's room half its time back
		if (birdData_state == BIRD_ACTIVE)
		{
			birdData_state = BIRD_SHUTDOWN;
		}

		if (!currentTimer)
		{
			currentTimer = ROOM_TIMER_HALF_TIME;
			playerData->roomTimers[playerData->currentRoom->roomNumber] = currentTimer;
			convertTimerToString(currentTimer, gameData_string_timer);
		}

		// if there's another player and they
		// have lives left, then switch.
		if (gameData_otherPlayerData != NULL &&
			!gameData_otherPlayerData->gameOver)
		{
			// switch players
			refillOtherRoomTimers();
#ifdef FIXED_PLAYER_SLOT
			Game_SwapPlayers();
#else
			temp = gameData_otherPlayerData;
			gameData_otherPlayerData = gameData_currentPlayerData;
			gameData_currentPlayerData = temp;
#endif

			Game_TransitionToRoom(GET_READY_ROOM_INDEX);
			return;
		}
		else
		{
			// if there's only one player left and
			// they have lives left, then regen.
			// if not, then game over.

			if (playerData->gameOver)
			{
				refillOtherRoomTimers();
				Game_UpdateHighScores();

				Game_TransitionToRoom(TITLESCREEN_ROOM_INDEX);
				return;
			}
			else
			{
				Player_StartRegen();
			}
		}
	}

	if (lastDoor != playerData->lastDoor)
	{
		refillOtherRoomTimers();

		if (playerData->lastDoor->globalDoorIndex == LAST_DOOR_INDEX)
		{
			Player_CompleteGameLoop();
		}

		Game_WipeTransitionToRoom(playerData->lastDoor->nextRoomNumber);
		return;
	}

#ifndef DISABLE_ENEMIES
	Bird_Update(currentTimer);
#endif

	// compute collisions
	// pick up item or die
	Player_PerformCollisions();

#ifndef DISABLE_ENEMIES
	// move the ball after testing collisions. the original game tests the player against the
	// ball where it was before it moves
	Ball_Update();
#endif

}

// All the chambers are the same, but this makes it easier
// to index them in g_rooms like any other screen.

const Room chamber0 =
{
	0,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber1 =
{
	1,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber2 =
{
	2,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber3 =
{
	3,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber4 =
{
	4,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber5 =
{
	5,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber6 =
{
	6,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber7 =
{
	7,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber8 =
{
	8,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};

const Room chamber9 =
{
	9,
	(InitRoomFunctionType)chamber_init,
	(DrawRoomFunctionType)chamber_draw,
	(UpdateRoomFunctionType)chamber_update
};
