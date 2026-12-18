#include "chambers.h"
#include "room_types.h"

#include "../game.h"
#include "../game_data.h"
#include "../drops_manager.h"
#include "../ball.h"
#include "../bird.h"
#include "../player.h"
#include "resources.h"

// The other rooms' timers always refill. The current room's counts down unless
// countDownCurrentRoom is FALSE: the original holds it while the player regenerates
// but keeps refilling the others (downland.asm:2346-2375).
void updateTimers(dl_u8 roomNumber, dl_u16* roomTimers, BOOL countDownCurrentRoom)
{
#define ROOM_TIMER_MAX_MASK 4095

	dl_u16 currentRoomTimer = roomTimers[roomNumber];
	dl_u16* timerRunner = roomTimers;
	dl_u8 loop;

	for (loop = 0; loop < NUM_ROOMS; loop++)
	{
		if (*timerRunner < ROOM_TIMER_DEFAULT)
		{
			(*timerRunner)++;
		}
		timerRunner++;
	}

	if (countDownCurrentRoom && currentRoomTimer)
	{
		currentRoomTimer--;
	}

	// replace the current room's refill above with its held or counted-down value
	roomTimers[roomNumber] = currentRoomTimer;
}

void updateTimerText(void)
{
#define ZEROS		 4
#define TENS		 3
#define HUNDREDS	 2
#define THOUSANDS	 1

	dl_u16 currentTimer = gameData_currentPlayer.roomTimers[gameData_currentPlayer.currentRoom->roomNumber];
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

	// init drops
	DropsManager_Init(&res_roomResources[roomNumber].dropSpawnPositions,
					  roomNumber, 
					  gameData_gameCompletionCount);

	Ball_Init(roomNumber);
	Bird_Init();
	Player_RoomInit();

	convertScoreToString(gameData_currentPlayer.score, gameData_currentPlayer.scoreString);

	dl_u16 currentTimer = gameData_currentPlayer.roomTimers[gameData_currentPlayer.currentRoom->roomNumber];
	convertTimerToString(currentTimer, gameData_string_timer);


	gameData_string_roomNumber[0] = roomNumber;
}



void chamber_update(Room* room)
{
	dl_u16 currentTimer;
	const DoorInfo* lastDoor;
	dl_u8 playerLives;

	updateTimers(gameData_currentPlayer.currentRoom->roomNumber,
				 gameData_currentPlayer.roomTimers,
				 gameData_currentPlayer.state != PLAYER_STATE_REGENERATION);

	if (gameData_currentPlayer.state != PLAYER_STATE_REGENERATION)
	{
		updateTimerText();
	}

	currentTimer = gameData_currentPlayer.roomTimers[gameData_currentPlayer.currentRoom->roomNumber];

#ifndef DISABLE_ENEMIES
	DropsManager_Update(gameData_gameCompletionCount);	
#endif

	lastDoor = gameData_currentPlayer.lastDoor;

	playerLives = gameData_currentPlayer.lives;

	Player_Update(&res_roomResources[room->roomNumber].doorInfoData);

	// player lost a life check
	if (gameData_currentPlayer.lives < playerLives ||
		gameData_currentPlayer.gameOver)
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
			gameData_currentPlayer.roomTimers[gameData_currentPlayer.currentRoom->roomNumber] = currentTimer;
			convertTimerToString(currentTimer, gameData_string_timer);
		}

		// if there's another player and they
		// have lives left, then switch.
		if (gameData_otherPlayerData != NULL &&
			!gameData_otherPlayerData->gameOver)
		{
			// switch players
			Game_SwapPlayers();

			Game_TransitionToRoom(GET_READY_ROOM_INDEX);
			return;
		}
		else
		{
			// if there's only one player left and
			// they have lives left, then regen.
			// if not, then game over.

			if (gameData_currentPlayer.gameOver)
			{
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

	if (lastDoor != gameData_currentPlayer.lastDoor)
	{
		if (gameData_currentPlayer.lastDoor->globalDoorIndex == LAST_DOOR_INDEX)
		{
			Player_CompleteGameLoop();
		}

		Game_WipeTransitionToRoom(gameData_currentPlayer.lastDoor->nextRoomNumber);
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
