#include "game.h"
#include "string_utils.h"

#include "dl_platform.h"
#include "rooms/rooms.h"
#include "game_data.h"
#include "joystick_data.h"

Game_ChangedRoomCallbackType Game_ChangedRoomCallback = NULL;

void Game_Init(void)
{
	dl_memset((void*)&gameData_playerData, 0, sizeof(gameData_playerData));
	
	joystickState_leftDown = FALSE;
	joystickState_rightDown = FALSE;
	joystickState_upDown = FALSE;
	joystickState_downDown = FALSE;
	joystickState_jumpDown = FALSE;
	joystickState_leftPressed = FALSE;
	joystickState_rightPressed = FALSE;
	joystickState_jumpPressed = FALSE;

	gameData_paused = 0;
	gameData_numPlayers = 1;

	// init strings
	gameData_string_roomNumber[ROOM_NUMBER_STRING_SIZE - 1] = 0xff; // end of line
	gameData_string_timer[TIMER_STRING_SIZE - 1] = 0xff;
	gameData_playerData[PLAYER_ONE].scoreString[SCORE_STRING_SIZE - 1] = 0xff;
	gameData_playerData[PLAYER_TWO].scoreString[SCORE_STRING_SIZE - 1] = 0xff;
	gameData_string_highScore[SCORE_STRING_SIZE - 1] = 0xff;

	gameData_highScore = 0;
	Game_UpdateHighScores();

	gameData_playerData[PLAYER_ONE].playerNumber = PLAYER_ONE;
	gameData_playerData[PLAYER_ONE].playerMask = PLAYERONE_BITMASK;

	gameData_playerData[PLAYER_TWO].playerNumber = PLAYER_TWO;
	gameData_playerData[PLAYER_TWO].playerMask = PLAYERTWO_BITMASK;

#if START_AT_TITLESCREEN
	// init title screen
	Game_TransitionToRoom(TITLESCREEN_ROOM_INDEX);
#else
	gameData_currentPlayerData = &gameData_playerData[PLAYER_ONE];
	gameData_otherPlayerData = NULL;
	gameData_gameCompletionCount = 0;
	Player_GameInit(gameData_currentPlayerData);
	Game_TransitionToRoom(STARTING_ROOM_NUMBER);
#endif
}

void Game_InitPlayers(void)
{
	dl_u8 loop;

	gameData_currentPlayerData = &gameData_playerData[PLAYER_ONE];

	gameData_otherPlayerData = gameData_numPlayers > 1 ? &gameData_playerData[PLAYER_TWO] : NULL;

	// before the players' init, which sets up the pickups from it
	gameData_gameCompletionCount = 0;

	for (loop = 0; loop < gameData_numPlayers; loop++)
	{
		Player_GameInit(&gameData_playerData[loop]);
	}
}

void Game_UpdateHighScores(void)
{
	dl_u8 loop;

	for (loop = 0; loop < NUM_PLAYERS; loop++)
	{
		if (gameData_playerData[loop].score > gameData_highScore)
		{
			gameData_highScore = gameData_playerData[loop].score;
		}

		convertScoreToString(gameData_playerData[loop].score, gameData_playerData[loop].scoreString);
	}

	convertScoreToString(gameData_highScore, gameData_string_highScore);
}

void Game_Update(void)
{
	gameData_currentRoom->update((struct Room*)gameData_currentRoom);
}

#ifdef NES
extern const dl_u8 roomToBankIndex[13] ;
void set_prg_bank(dl_u8 bankNumber);
#endif

void Game_EnterRoom(dl_u8 roomNumber)
{
	gameData_currentRoom = g_rooms[roomNumber];

	if (gameData_currentPlayerData != NULL)
		gameData_currentPlayerData->currentRoom = gameData_currentRoom;

#ifdef NES
	set_prg_bank(5);
#endif

	gameData_currentRoom->init(gameData_currentRoom);

#ifdef NES
	set_prg_bank(roomToBankIndex[roomNumber]);
#endif

	if (Game_ChangedRoomCallback != NULL)
		Game_ChangedRoomCallback(roomNumber, -1);
}

void Game_TransitionToRoom(dl_u8 roomNumber)
{
	gameData_transitionRoomNumber = roomNumber;

	gameData_currentRoom = g_rooms[roomNumber];

	if (gameData_currentPlayerData != NULL)
		gameData_currentPlayerData->currentRoom = gameData_currentRoom;

	gameData_currentRoom = g_rooms[TRANSITION_ROOM_INDEX];
	gameData_currentRoom->init(g_rooms[roomNumber]);

	if (Game_ChangedRoomCallback != NULL)
		Game_ChangedRoomCallback(roomNumber, TRANSITION_ROOM_INDEX);
}

void Game_WipeTransitionToRoom(dl_u8 roomNumber)
{
	gameData_transitionRoomNumber = roomNumber;

	gameData_currentRoom = g_rooms[roomNumber];

	if (gameData_currentPlayerData != NULL)
		gameData_currentPlayerData->currentRoom = gameData_currentRoom;

	gameData_currentRoom = g_rooms[WIPE_TRANSITION_ROOM_INDEX];

#ifdef NES
	set_prg_bank(5);
#endif

	gameData_currentRoom->init(g_rooms[roomNumber]);

#ifdef NES
	set_prg_bank(roomToBankIndex[roomNumber]);
#endif

	if (Game_ChangedRoomCallback != NULL)
		Game_ChangedRoomCallback(roomNumber, WIPE_TRANSITION_ROOM_INDEX);
}
