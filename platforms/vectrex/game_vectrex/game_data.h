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

// Vectrex: there's no clean background in RAM. The game reads the terrain
// from the collision maps instead (source/collision.c).

// Reads one byte of the clean background.
dl_u8 cleanBackground_read(dl_u16 position);
// The terrain test's reading of the background (testTerrainCollision): the byte at the frame
// buffer location of (x, y) masked with firstMask, and the one after it with secondMask, each
// looked up in terrainTestResults, the two results put together. Done from x and y, in one go.
dl_u8 cleanBackground_testTerrainAt(dl_u8 x, dl_u8 y, dl_u8 firstMask, dl_u8 secondMask);
// How many updates a drop from a spawn point of the current screen falls before the update it
// lands on: the terrain never changes, so this is worked out when the cartridge is built
// (tools/vectrex_exporter.c), instead of testing the background on every update of the fall.
// pointIndex counts the area's points with their x as it is, then again with x made even.
dl_u8 dropFalls_lookup(dl_u8 spawnAreaIndex, dl_u8 pointIndex);

// objects
extern PlayerData gameData_playerData[NUM_PLAYERS];

// there's no distinct player one or player two
// the pointers swap every time a player dies.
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