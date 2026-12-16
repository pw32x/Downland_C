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

// the game background without UI or objects. Used for terrain collision detection.
#ifdef ENABLE_CLEAN_BACKGROUND_DRAW
extern dl_u8 gameData_cleanBackground[FRAMEBUFFER_SIZE_IN_BYTES]; 
#else
extern dl_u8* gameData_cleanBackground; 
#endif

// reading the clean background. Ports without the 6 KB background work out each byte
// from the room's tiles instead. Ports with it keep a pointer into it, which the z80
// handles much better than a 16 bit location. With CLEAN_BACKGROUND_FROM_PORT, the port
// reads its own copy of the background, and tests a terrain sensor's two bytes in one go.
#if defined(CLEAN_BACKGROUND_FROM_TILES) || defined(CLEAN_BACKGROUND_FROM_PORT)
#ifdef CLEAN_BACKGROUND_FROM_TILES
// the room's 32 x 24 tile map, as the port shows it
void cleanBackground_setTileMap(const dl_u8* tileMap);
#else
// the two bytes at x and y, each masked, then looked up in terrainTestResults
dl_u8 cleanBackground_testTerrainAt(dl_u8 x, dl_u8 y, dl_u8 firstMask, dl_u8 secondMask);
#endif
dl_u8 cleanBackground_read(dl_u16 framebufferLocation);
typedef dl_u16 CleanBackgroundPosition;
#define CLEAN_BACKGROUND_POSITION(framebufferLocation) (framebufferLocation)
#define CLEAN_BACKGROUND_READ(position, offset) cleanBackground_read((position) + (offset))
#else
typedef const dl_u8* CleanBackgroundPosition;
#define CLEAN_BACKGROUND_POSITION(framebufferLocation) (&gameData_cleanBackground[framebufferLocation])
#define CLEAN_BACKGROUND_READ(position, offset) ((position)[offset])
#endif

// objects
extern PlayerData gameData_playerData[NUM_PLAYERS];

// there's no distinct player one or player two
// the pointers swap every time a player dies.
extern PlayerData* gameData_currentPlayerData;
extern PlayerData* gameData_otherPlayerData;

// With FIXED_PLAYER_SLOT, the current player is always in gameData_playerData[0] and
// the players' data swap slots instead of the pointers. The player code then works on
// a fixed address, which is much faster on the Z80 and 6502.
#ifdef FIXED_PLAYER_SLOT
#define CURRENT_PLAYER_DATA (&gameData_playerData[0])
#else
#define CURRENT_PLAYER_DATA gameData_currentPlayerData
#endif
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