#include "chambers.h"
#include "room_types.h"

#include "../game.h"
#include "../game_data.h"
#include "../drops_manager.h"
#include "../ball.h"
#include "../bird.h"
#include "../player.h"
#include "resources.h"

// ROOM_TIMER_DEFAULT is 4096 (0x1000). Compare the high byte of this maximum
// timer value with a u16 timer's high byte. If the timer's high byte is lower
// then we know we haven't hit the maximum yet, so increment it. 
// Warning: This only works on big endian CPUs like the 6809.
#define ROOM_TIMER_DEFAULT_HIGH_BYTE (ROOM_TIMER_DEFAULT >> 8)

// a room's timer recovers by one each tick, up to the full time
static inline void recoverTimer(dl_u16* timer)
{
	if (*(const dl_u8*)timer < ROOM_TIMER_DEFAULT_HIGH_BYTE)
	{
		(*timer)++;
	}
}

// The other rooms' timers always refill. The current room's counts down unless
// countDownCurrentRoom is FALSE: the original holds it while the player regenerates
// but keeps refilling the others (downland.asm:2346-2375).
void updateTimers(dl_u8 roomNumber, dl_u16* roomTimers, BOOL countDownCurrentRoom)
{
	dl_u16 currentRoomTimer = roomTimers[roomNumber];

	recoverTimer(&roomTimers[0]);
	recoverTimer(&roomTimers[1]);
	recoverTimer(&roomTimers[2]);
	recoverTimer(&roomTimers[3]);
	recoverTimer(&roomTimers[4]);
	recoverTimer(&roomTimers[5]);
	recoverTimer(&roomTimers[6]);
	recoverTimer(&roomTimers[7]);
	recoverTimer(&roomTimers[8]);
	recoverTimer(&roomTimers[9]);

	if (countDownCurrentRoom && currentRoomTimer)
	{
		currentRoomTimer--;
	}

	// replace the current room's refill above with its held or counted-down value
	roomTimers[roomNumber] = currentRoomTimer;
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

#ifdef NES
__attribute__((section(".prg_rom_5")))
#endif

void chamber_init(const Room* room)
{
	dl_u8 roomNumber = room->roomNumber;
	PlayerData* playerData = gameData_currentPlayerData;

	// init drops
	DropsManager_Init(&res_roomResources[roomNumber].dropSpawnPositions,
					  roomNumber, 
					  playerData->gameCompletionCount);

	Ball_Init(roomNumber);
	Bird_Init();
	Player_RoomInit(playerData);

	convertScoreToString(playerData->score, playerData->scoreString);

	dl_u16 currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];
	convertTimerToString(currentTimer, gameData_string_timer);


	gameData_string_roomNumber[0] = roomNumber;
}



void chamber_update(Room* room)
{
	PlayerData* playerData = gameData_currentPlayerData;
	dl_u16 currentTimer;
	const DoorInfo* lastDoor;
	dl_u8 playerLives;
	PlayerData* temp;

	// Vectrex: read once (it doesn't change during the update; the room changes only after it)
	dl_u8 timerRoomNumber = playerData->currentRoom->roomNumber;
	dl_u16* currentRoomTimer = &playerData->roomTimers[timerRoomNumber];

	updateTimers(timerRoomNumber,
				 playerData->roomTimers,
				 playerData->state != PLAYER_STATE_REGENERATION);

	if (playerData->state != PLAYER_STATE_REGENERATION)
	{
		updateTimerText(*currentRoomTimer);
	}

	currentTimer = *currentRoomTimer;

#ifndef DISABLE_ENEMIES
	DropsManager_Update(playerData->gameCompletionCount);	
#endif

	lastDoor = playerData->lastDoor;

	playerLives = playerData->lives;

	Player_Update(playerData,
				  &res_roomResources[room->roomNumber].doorInfoData);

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
			*currentRoomTimer = currentTimer;
			convertTimerToString(currentTimer, gameData_string_timer);
		}

		// if there's another player and they
		// have lives left, then switch.
		if (gameData_otherPlayerData != NULL &&
			!gameData_otherPlayerData->gameOver)
		{
			// switch players
			temp = gameData_otherPlayerData;
			gameData_otherPlayerData = gameData_currentPlayerData;
			gameData_currentPlayerData = temp;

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
				Game_UpdateHighScores();

				Game_TransitionToRoom(TITLESCREEN_ROOM_INDEX);
				return;
			}
			else
			{
				Player_StartRegen(playerData);
			}
		}
	}

	if (lastDoor != playerData->lastDoor)
	{
		if (playerData->lastDoor->globalDoorIndex == LAST_DOOR_INDEX)
		{
			Player_CompleteGameLoop(playerData);
		}

		Game_WipeTransitionToRoom(playerData->lastDoor->nextRoomNumber);
		return;
	}

#ifndef DISABLE_ENEMIES
	Ball_Update();
	Bird_Update(currentTimer);
#endif

	// compute collisions
	// pick up item or die
	Player_PerformCollisions();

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
