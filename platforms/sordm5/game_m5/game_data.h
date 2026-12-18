#ifndef GAME_TYPES
#define GAME_TYPES

#include "base_types.h"
#include "base_defines.h"
#include "door_types.h"
#include "drops_types.h"
#include "rooms/rooms.h"
#include "resource_types.h"
#include "pickup_types.h"
#include "string_utils.h"
#include "ball.h"
#include "bird.h"
#include "player.h"

#define NUM_PLAYERS 2
#define PLAYER_ONE	0
#define PLAYER_TWO	1

// contains the global state of the game
//

// The game background without UI or objects, used for terrain collision detection.
// The Sord M5 has no room for it: it reads the byte at a framebuffer location through
// the room's tile map instead (cleanBackground_read in the port's source/room_map.c).
dl_u8 cleanBackground_read(dl_u16 framebufferLocation);

// objects
extern PlayerData gameData_playerData[NUM_PLAYERS];

// The player whose turn it is always has the first slot, so the game reaches their data at a
// fixed address, which takes far less code on the Z80 than going through a pointer. The two
// players' data swap slots when the turn passes (Game_SwapPlayers).
#define CURRENT_PLAYER_SLOT 0
#define OTHER_PLAYER_SLOT 1
#define gameData_currentPlayer (gameData_playerData[CURRENT_PLAYER_SLOT])

// the current player's slot, or NULL before a game starts; the other player's slot, or NULL
// in a one player game
extern PlayerData* gameData_currentPlayerData;
extern PlayerData* gameData_otherPlayerData;
extern dl_u8 gameData_numPlayers;

extern const Room* gameData_currentRoom;

// used for screen transitions
extern dl_u8 gameData_transitionRoomNumber;
extern dl_u16 gameData_transitionInitialDelay;
extern dl_u8 gameData_transitionCurrentLine;
extern dl_u8 gameData_transitionFrameDelay;

// strings. Number of expected characters + 0xff ending value
extern dl_u8 gameData_string_roomNumber[ROOM_NUMBER_STRING_SIZE];
extern dl_u8 gameData_string_timer[TIMER_STRING_SIZE]; // max timer is 65535
extern dl_u8 gameData_string_highScore[SCORE_STRING_SIZE];

extern dl_u32 gameData_highScore;
extern dl_u8 gameData_paused;

extern RoomPickups gameData_pickups;
extern dl_u8 gameData_doorStateData[DOOR_TOTAL_COUNT];
// shared by both players, like the pickups and doors: finishing a game loop
// switches both players to the hard mode keys and drops
extern dl_u8 gameData_gameCompletionCount;

#endif