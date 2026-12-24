#include "game_runner.h"

// platform headers
#include "cdi_hw/video.h"
#include "cdi_hw/graphics.h"
#include "draw_erase/draw_sprite_384.h"
#include "draw_erase/draw_sprite_256.h"
#include "draw_erase/erase_sprite_utils.h"
#include "draw_erase/erase_system.h"
#include "draw_erase/draw_value.h"

// project headers
#include "image_utils.h"

// game headers
#include "game.h"
#include "game_data.h"
#include "joystick_data.h"
#include "ball.h"
#include "bird.h"
#include "drops_manager.h"
#include "draw_utils.h"
#include "dl_sound.h"
#include "string_utils.h"
#include "rooms/rooms.h"
#include "rooms/chambers.h"
#include "rooms/titlescreen.h"
#include "resources.h"

// the generated sprite sheets, one byte a pixel. each frame's height is padded up to a
// multiple of eight rows, so a sheet's frame size isn't always frameWidth * frameHeight.
extern unsigned char const ball8bpp[256];
extern unsigned char const bird8bpp[256];
extern unsigned char const characterFont8bpp[2496];
extern unsigned char const characterFont1bpp[312];
extern unsigned char const cursor8bpp[64];
extern unsigned char const diamond8bpp[256];
extern unsigned char const door8bpp[256];
extern unsigned char const drop8bpp[128];
extern unsigned char const key8bpp[256];
extern unsigned char const moneyBag8bpp[256];
extern unsigned char const player8bpp[2560];
extern unsigned char const playerLives8bpp[1280];
extern unsigned char const playerRegen8bpp[2048];
extern unsigned char const playerSplat8bpp[768];

#define FRAME_SIZE_8x8   (8 * 8)
#define FRAME_SIZE_16x8  (16 * 8)
#define FRAME_SIZE_16x16 (16 * 16)
#define FRAME_SIZE_24x16 (24 * 16)

#define SPRITE_WIDTH_16 16
#define CURSOR_SPRITE_WIDTH 8
#define CURSOR_SPRITE_ROWS 1
#define CHARACTER_FONT_WIDTH 8
#define CHARACTER_FONT_ROWS 7

#define NUM_REGEN_FRAMES 4

const GameSprite playerSprite   = { player8bpp,        SPRITE_WIDTH_16,          PLAYER_SPRITE_ROWS,        FRAME_SIZE_16x16 };
const GameSprite regenSprite    = { playerRegen8bpp,   SPRITE_WIDTH_16,          PLAYER_SPRITE_ROWS,        FRAME_SIZE_16x16 };
const GameSprite splatSprite    = { playerSplat8bpp,   PLAYER_SPLAT_SPRITE_WIDTH, PLAYER_SPLAT_SPRITE_ROWS, FRAME_SIZE_24x16 };
const GameSprite dropsSprite    = { drop8bpp,          SPRITE_WIDTH_16,          DROP_HEIGHT,               FRAME_SIZE_16x8 };
const GameSprite ballSprite     = { ball8bpp,          SPRITE_WIDTH_16,          BALL_SPRITE_ROWS,          FRAME_SIZE_16x8 };
const GameSprite birdSprite     = { bird8bpp,          SPRITE_WIDTH_16,          BIRD_SPRITE_ROWS,          FRAME_SIZE_16x8 };
const GameSprite keySprite      = { key8bpp,           PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS,   FRAME_SIZE_16x16 };
const GameSprite diamondSprite  = { diamond8bpp,       PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS,   FRAME_SIZE_16x16 };
const GameSprite moneyBagSprite = { moneyBag8bpp,      PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS,   FRAME_SIZE_16x16 };
const GameSprite doorSprite     = { door8bpp,          DOOR_SPRITE_WIDTH,        DOOR_SPRITE_ROWS,          FRAME_SIZE_16x16 };
const GameSprite cursorSprite   = { cursor8bpp,        CURSOR_SPRITE_WIDTH,      CURSOR_SPRITE_ROWS,        FRAME_SIZE_8x8 };
const GameSprite characterFont  = { characterFont8bpp, CHARACTER_FONT_WIDTH,     CHARACTER_FONT_ROWS,       FRAME_SIZE_8x8 };

// the lives icons are the top rows of the player and regen sheets
const GameSprite playerIconSprite      = { playerLives8bpp, SPRITE_WIDTH_16, PLAYERICON_NUM_SPRITE_ROWS, FRAME_SIZE_16x8 };
const GameSprite playerIconSpriteRegen = { playerRegen8bpp, SPRITE_WIDTH_16, PLAYERICON_NUM_SPRITE_ROWS, FRAME_SIZE_16x16 };

const GameSprite* g_pickUpSprites[PICKUP_TYPE_KEY + 1]; // diamond, bag, key

// the room's 8bpp picture with the UI text, doors and pickups drawn in. sprites are
// erased by copying it back over them.
dl_u8* g_cleanBackground;

// when the pickups are first drawn, save the clean background area 
// underneath them. we'll be making them part of the clean background
// instead of other ports where the pickups are drawn every frames 
// because the CD-i can't draw all the sprites fast enough.
// When a pickup is, uh, picked up, it's erased and replaced with its
// background snapshot.

typedef struct
{
	dl_u8 valid;
	const Pickup* pickup;
	dl_u8 pixels[PICKUPS_NUM_SPRITE_WIDTH * PICKUPS_NUM_SPRITE_ROWS];
} PickupBackgroundSnapshot;

PickupBackgroundSnapshot g_pickupBackgroundSnapshots[NUM_PICKUPS_PER_ROOM];

dl_u8 g_regenFrameCounter = 0;

// frames left to draw the room's open doors into, one for each video buffer
dl_u8 g_drawDoorsFrameCount;

dl_u8 g_oldTransitionCurrentLine;

typedef void (*DrawRoomFunction)(void);
DrawRoomFunction m_drawRoomFunctions[NUM_ROOMS_AND_ALL];

void drawChamber(void);
void drawTitleScreen(void);
void drawNothing(void);
void drawGetReadyScreen(void);

void GameRunner_Init(void)
{
	g_cleanBackground = (dl_u8*)malloc(FRAMEBUFFER_WIDTH * FRAMEBUFFER_HEIGHT);

	g_pickUpSprites[PICKUP_TYPE_DIAMOND] = &diamondSprite;
	g_pickUpSprites[PICKUP_TYPE_MONEYBAG] = &moneyBagSprite;
	g_pickUpSprites[PICKUP_TYPE_KEY] = &keySprite;

	// room draw setup
	m_drawRoomFunctions[0] = drawChamber;
	m_drawRoomFunctions[1] = drawChamber;
	m_drawRoomFunctions[2] = drawChamber;
	m_drawRoomFunctions[3] = drawChamber;
	m_drawRoomFunctions[4] = drawChamber;
	m_drawRoomFunctions[5] = drawChamber;
	m_drawRoomFunctions[6] = drawChamber;
	m_drawRoomFunctions[7] = drawChamber;
	m_drawRoomFunctions[8] = drawChamber;
	m_drawRoomFunctions[9] = drawChamber;
	m_drawRoomFunctions[TITLESCREEN_ROOM_INDEX] = drawTitleScreen;
	m_drawRoomFunctions[TRANSITION_ROOM_INDEX] = drawNothing;
	m_drawRoomFunctions[WIPE_TRANSITION_ROOM_INDEX] = drawNothing;
	m_drawRoomFunctions[GET_READY_ROOM_INDEX] = drawGetReadyScreen;

	g_drawDoorsFrameCount = 0;

	initEraseList();

	Game_Init();
}

void GameRunner_Draw(void)
{
	processEraseList();

	m_drawRoomFunctions[gameData_currentRoom->roomNumber]();
}

void drawNothing(void)
{
}

// moving the dropsDrawRunner to global memory makes drawDrops twice as fast
const Drop* dropsDrawRunner;

void drawDrops(void)
{
	dl_u8 loop;

	dropsDrawRunner = dropData_drops;

	for (loop = 0; loop < NUM_DROPS; loop++)
	{
		if ((dl_s8)dropsDrawRunner->wiggleTimer < 0 || // wiggling
			dropsDrawRunner->wiggleTimer > 1)   // falling
		{
			drawSpriteDrop_384((dropsDrawRunner->x << 1),
							   (dropsDrawRunner->y >> 8),
							   0,
							   &dropsSprite);
		}

		dropsDrawRunner++;
	}
}

void Ball_Draw(void)
{
	if (ballData_enabled)
	{
		drawSprite16_384((ballData_x >> 8) << 1,
						 ballData_y >> 8,
						 (dl_s8)ballData_fallStateCounter < 0,
						 &ballSprite,
						 TRUE);
	}
}

void Bird_Draw(dl_u16 currentTimer)
{
	if (birdData_state && currentTimer == 0)
	{
		drawSprite16_384((birdData_x >> 8) << 1,
						 birdData_y >> 8,
						 birdData_animationFrame,
						 &birdSprite,
						 TRUE);
	}
}

dl_u8 eraseRegenSprite = 0;

void drawUIPlayerLives(const PlayerData* playerData)
{
	dl_u8 x = PLAYERLIVES_ICON_X;
	dl_u8 y = PLAYERLIVES_ICON_Y;
	dl_u8 loop;

	for (loop = 0; loop < playerData->lives; loop++)
	{
		drawSprite16Opaque_384(x << 1,
							   y,
							   playerData->currentSpriteNumber,
							   &playerIconSprite);

		x += PLAYERLIVES_ICON_SPACING;
	}

	if (playerData->state == PLAYER_STATE_REGENERATION)
	{
		drawSprite16Opaque_384(x << 1,
							   y,
							   g_regenFrameCounter + (playerData->facingDirection ? 0 : NUM_REGEN_FRAMES),
							   &playerIconSpriteRegen);

		eraseRegenSprite = 2;
	}
	else if (eraseRegenSprite)
	{
		eraseRegenSprite--;
		addToEraseList(x << 1,
					   y,
					   playerIconSpriteRegen.frameHeight,
					   eraseSprite16);
	}
}

// the original game draws a door a few pixels to the side of its stored position
static dl_u16 doorDrawX(const DoorInfo* doorInfo)
{
	dl_u16 xPosition = doorInfo->x;

	if (xPosition > 40)
	{
		xPosition += 7;
	}
	else
	{
		xPosition -= 4;
	}

	return xPosition << 1;
}

// draws the room's open doors into the video buffer
void drawOpenDoors(dl_u8 roomNumber)
{
	const DoorInfoData* doorInfoData = &res_roomResources[roomNumber].doorInfoData;
	const DoorInfo* doorInfoRunner = doorInfoData->doorInfos;
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;
	dl_u8 loop;

	for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
	{
		if ((gameData_doorStateData[doorInfoRunner->globalDoorIndex] & playerMask) &&
			doorInfoRunner->x != 0xff)
		{
			drawSprite16_384(doorDrawX(doorInfoRunner),
							 doorInfoRunner->y,
							 0,
							 &doorSprite,
							 FALSE);
		}

		doorInfoRunner++;
	}
}

// draws the room's open doors into the clean background
void drawOpenDoorsIntoBackground(dl_u8 roomNumber)
{
	const DoorInfoData* doorInfoData = &res_roomResources[roomNumber].doorInfoData;
	const DoorInfo* doorInfoRunner = doorInfoData->doorInfos;
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;
	dl_u8 loop;

	for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
	{
		if ((gameData_doorStateData[doorInfoRunner->globalDoorIndex] & playerMask) &&
			doorInfoRunner->x != 0xff)
		{
			drawSprite16x16_256(doorDrawX(doorInfoRunner),
								doorInfoRunner->y,
								0,
								&doorSprite,
								g_cleanBackground);
		}

		doorInfoRunner++;
	}
}

void drawChamber(void)
{
	PlayerData* playerData = gameData_currentPlayerData;
	dl_u16 playerX = (playerData->x >> 8) << 1;
	dl_u16 playerY = (playerData->y >> 8);
	dl_u16 currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];
	dl_u8 roomNumber = gameData_currentRoom->roomNumber;

	// a key just opened a door. draw it into this video buffer too
	if (g_drawDoorsFrameCount)
	{
		g_drawDoorsFrameCount--;
		drawOpenDoors(roomNumber);
	}

	drawDrops();

	Ball_Draw();
	Bird_Draw(currentTimer);

	// draw player
	switch (playerData->state)
	{
	case PLAYER_STATE_SPLAT:
		drawSprite24_384(playerX,
						 playerY + 7,
						 playerData->splatFrameNumber,
						 &splatSprite);
		break;
	case PLAYER_STATE_REGENERATION:

		g_regenFrameCounter = (g_regenFrameCounter + 1) & 3;

		drawSprite16_384(playerX,
						 playerY,
						 g_regenFrameCounter + (playerData->facingDirection ? 0 : NUM_REGEN_FRAMES),
						 &regenSprite,
						 TRUE);
		break;
	default:
		drawSprite16_384(playerX,
						 playerY,
						 playerData->currentSpriteNumber,
						 &playerSprite,
						 TRUE);
	}

	// draw text
	drawUIText_384(gameData_string_timer, _1BPP_LOCATION_TO_384(TIMER_DRAW_LOCATION), &characterFont);
	drawUIText_384(playerData->scoreString, _1BPP_LOCATION_TO_384(SCORE_DRAW_LOCATION), &characterFont);  

	drawUIPlayerLives(playerData);
}

void drawTitleScreen(void)
{
	drawDrops();

	drawSprite8_384(gameData_numPlayers == 1 ? 32 : 128,
					123,
					0,
					&cursorSprite);
}

void drawGetReadyScreen(void)
{
	drawDrops();
}

void savePickupBackgrounds(dl_u8 roomNumber)
{
	const Pickup* pickups = gameData_pickups[roomNumber];
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;
	dl_u8 loop;

	for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
	{
		if (pickups->state & playerMask)
		{
			const dl_u8* backgroundRunner = g_cleanBackground + (pickups->x << 1) + (pickups->y * FRAMEBUFFER_WIDTH);
			dl_u8* snapshotRunner = g_pickupBackgroundSnapshots[loop].pixels;
			dl_u8 row;

			g_pickupBackgroundSnapshots[loop].valid = 1;
			g_pickupBackgroundSnapshots[loop].pickup = pickups;

			for (row = 0; row < PICKUPS_NUM_SPRITE_ROWS; row++)
			{
				memcpy(snapshotRunner, backgroundRunner, PICKUPS_NUM_SPRITE_WIDTH);
				backgroundRunner += FRAMEBUFFER_WIDTH;
				snapshotRunner += PICKUPS_NUM_SPRITE_WIDTH;
			}
		}
		else
		{
			g_pickupBackgroundSnapshots[loop].valid = 0;
		}

		pickups++;
	}
}

void restorePickupBackground(const PickupBackgroundSnapshot* snapshot)
{
	const dl_u8* snapshotRunner = snapshot->pixels;
	dl_u8* backgroundRunner = g_cleanBackground + (snapshot->pickup->x << 1) + (snapshot->pickup->y * FRAMEBUFFER_WIDTH);
	dl_u8 row;

	for (row = 0; row < PICKUPS_NUM_SPRITE_ROWS; row++)
	{
		memcpy(backgroundRunner, snapshotRunner, PICKUPS_NUM_SPRITE_WIDTH);
		backgroundRunner += FRAMEBUFFER_WIDTH;
		snapshotRunner += PICKUPS_NUM_SPRITE_WIDTH;
	}
}

void drawPickupsIntoBackground(dl_u8 roomNumber)
{
	const Pickup* pickups = gameData_pickups[roomNumber];
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;
	dl_u8 loop;

	for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
	{
		if (pickups->state & playerMask)
		{
			drawSprite16x10_256(pickups->x << 1,
								pickups->y,
								0,
								g_pickUpSprites[pickups->type],
								g_cleanBackground);
		}

		pickups++;
	}
}

// the pickups are part of the clean background, so a picked up one has to be taken
// out of it and rubbed off both video buffers
void erasePickedUpPickups(void)
{
	const Pickup* pickup;
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;
	dl_u8 loop;

	for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
	{
		if (!g_pickupBackgroundSnapshots[loop].valid)
		{
			continue;
		}

		pickup = g_pickupBackgroundSnapshots[loop].pickup;

		if (pickup->state & playerMask)
		{
			continue;
		}

		restorePickupBackground(&g_pickupBackgroundSnapshots[loop]);

		addToEraseList(pickup->x << 1,
					   pickup->y,
					   g_pickUpSprites[pickup->type]->frameHeight,
					   eraseSprite16);

		addToOtherEraseList(pickup->x << 1,
							pickup->y,
							g_pickUpSprites[pickup->type]->frameHeight,
							eraseSprite16);

		g_pickupBackgroundSnapshots[loop].valid = 0;
	}
}

// called by the game when a pickup is collected
void updateScore(void)
{
	PlayerData* playerData = gameData_currentPlayerData;
	dl_u8 roomNumber = gameData_currentRoom->roomNumber;

	convertScoreToString(playerData->score, playerData->scoreString);

	erasePickedUpPickups();

	// a key may have opened a door
	drawOpenDoorsIntoBackground(roomNumber);
	g_drawDoorsFrameCount = 2; // one for each video buffer
}

void drawStaticText(void)
{
	if (gameData_currentPlayerData->playerNumber == PLAYER_ONE)
	{
		drawUIText_256(res_string_pl1, _1BPP_LOCATION_TO_256(PLAYERLIVES_TEXT_DRAW_LOCATION), &characterFont, g_cleanBackground);
	}
	else
	{
		drawUIText_256(res_string_pl2, _1BPP_LOCATION_TO_256(PLAYERLIVES_TEXT_DRAW_LOCATION), &characterFont, g_cleanBackground);
	}

	drawUIText_256(res_string_chamber, _1BPP_LOCATION_TO_256(CHAMBER_TEXT_DRAW_LOCATION), &characterFont, g_cleanBackground);
	drawUIText_256(gameData_string_roomNumber, _1BPP_LOCATION_TO_256(CHAMBER_NUMBER_TEXT_DRAW_LOCATION), &characterFont, g_cleanBackground);
}

// turns the game's 1bpp background into the 8bpp picture the CD-i shows
void convertCleanBackground(void)
{
	convert1bppImageTo8bppCrtEffect(gameData_cleanBackground, 
									g_cleanBackground,
									FRAMEBUFFER_WIDTH,
									FRAMEBUFFER_HEIGHT,
									FRAMEBUFFER_WIDTH,
									4);
}

void blitCleanBackground(void)
{
	dl_u8* videoBufferRunner = BUFFER_START + SCREEN_OFFSET_X + (SCREEN_OFFSET_Y * SCREEN_WIDTH);
	dl_u8* cleanBackgroundRunner = g_cleanBackground;
	dl_u16 loop;

	for (loop = 0; loop < FRAMEBUFFER_HEIGHT; loop++)
	{
		memcpy(videoBufferRunner, cleanBackgroundRunner, FRAMEBUFFER_WIDTH);
		videoBufferRunner += SCREEN_WIDTH;
		cleanBackgroundRunner += FRAMEBUFFER_WIDTH;
	}
}

// puts the clean background in both video buffers
void showCleanBackground(void)
{
	blitCleanBackground();
	swapVideoBuffers();
	blitCleanBackground();
	swapVideoBuffers();

	initEraseList();
}

void chamber_draw(dl_u8 roomNumber)
{
	PlayerData* playerData = gameData_currentPlayerData;

	drawBackground(res_backgroundDrawData[roomNumber], &res_backgroundShapeDrawData, gameData_cleanBackground);

	convertCleanBackground();

	// the room is drawn before its init runs, so the strings it shows are made here
	gameData_string_roomNumber[0] = roomNumber;
	convertScoreToString(playerData->score, playerData->scoreString);

	drawStaticText();
	drawOpenDoorsIntoBackground(roomNumber);
	savePickupBackgrounds(roomNumber);
	drawPickupsIntoBackground(roomNumber);

	g_drawDoorsFrameCount = 0;
}

// text goes into the 1bpp background, which the conversion then shows, so the drops
// can land on it
void drawBackgroundText(const dl_u8* text, dl_u16 location)
{
	drawText(text, characterFont1bpp, gameData_cleanBackground, location);
}

void titleScreen_draw(dl_u8 roomNumber)
{
	drawBackground(res_backgroundDrawData[roomNumber], &res_backgroundShapeDrawData, gameData_cleanBackground);

	drawBackgroundText(res_string_downland, 0x03c9 + 64); // 0x07c9 original coco mem location
	drawBackgroundText(res_string_writtenBy, 0x050a); // 0x090A original coco mem location
	drawBackgroundText(res_string_michaelAichlmayer, 0x647); // 0x0A47 original coco mem location
	drawBackgroundText(res_string_copyright1983, 0x789); // 0x0B89 original coco mem location
	drawBackgroundText(res_string_spectralAssociates, 0x8c6); // 0x0CC6 original coco mem location
	drawBackgroundText(res_string_licensedTo, 0xa0a); // 0x0E0A original coco mem location
	drawBackgroundText(res_string_tandyCorporation, 0xb47); // 0x0F47 original coco mem location
	drawBackgroundText(res_string_allRightsReserved, 0xc86); // 0x1086 original coco mem location
	drawBackgroundText(res_string_onePlayer, 0xf05); // 0x1305 original coco mem location
	drawBackgroundText(res_string_twoPlayer, 0xf11); // 0x1311 original coco mem location
	drawBackgroundText(res_string_highScore, 0x118b); // 0x158B original coco mem location
	drawBackgroundText(res_string_playerOne, 0x1406); // 0x1806 original coco mem location
	drawBackgroundText(res_string_playerTwo, 0x1546); // 0x1946 original coco mem location

	drawBackgroundText(gameData_playerData[PLAYER_ONE].scoreString, TITLESCREEN_PLAYERONE_SCORE_LOCATION);
	drawBackgroundText(gameData_playerData[PLAYER_TWO].scoreString, TITLESCREEN_PLAYERTWO_SCORE_LOCATION);
	drawBackgroundText(gameData_string_highScore, TITLESCREEN_HIGHSCORE_LOCATION);

	convertCleanBackground();
}

#define GET_READY_TEXT_LOCATION 0x0b66

void get_ready_room_draw(dl_u8 roomNumber)
{
	const dl_u8* getReadyString;

	UNUSED(roomNumber);

	drawBackground(res_backgroundDrawData[TITLESCREEN_ROOM_INDEX], &res_backgroundShapeDrawData, gameData_cleanBackground);

	getReadyString = gameData_currentPlayerData->playerNumber == PLAYER_ONE ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo;
	drawBackgroundText(getReadyString, GET_READY_TEXT_LOCATION);

	convertCleanBackground();
}

// This simulates the pause before a room appears in the original game.
// In the original game, the pause is because the background is being
// drawn in the clearBackground off-screen buffer.
#define INITIAL_TRANSITION_DELAY 30

void transition_init(const Room* targetRoom)
{
	targetRoom->draw(gameData_transitionRoomNumber);

	showCleanBackground();

	gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
}

void transition_update(Room* room)
{
	UNUSED(room);

	// wait to draw anything until the delay is over
	if (gameData_transitionInitialDelay)
	{
		gameData_transitionInitialDelay--;
		return;
	}

	Game_EnterRoom(gameData_transitionRoomNumber);
}

void wipe_transition_init(const Room* targetRoom)
{
	// rub off the last frame's sprites while the clean background still holds the old room
	processEraseList();
	swapVideoBuffers();
	processEraseList();
	swapVideoBuffers();

	// the new room is revealed a line at a time during the transition
	targetRoom->draw(gameData_transitionRoomNumber);

	gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
	gameData_transitionCurrentLine = 0;
	gameData_transitionFrameDelay = 0;

	g_oldTransitionCurrentLine = 0;
}

// the screen is divided in six horizontal strips. the lines revealed since the last call
// are copied from the clean background, and a blue line is drawn at the current one.
#define TRANSITION_STRIP_COUNT 6
#define TRANSITION_STRIP_ROWS 32
#define TRANSITION_LINE_COLOR 0x01

void drawTransitionLines(void)
{
	dl_u8 lineLoop;
	dl_u8 stripLoop;
	dl_u32 framebufferOffset;
	const dl_u16* cleanBackgroundRunner;
	dl_u16* framebufferRunner;

	for (lineLoop = g_oldTransitionCurrentLine; lineLoop < gameData_transitionCurrentLine; lineLoop++)
	{
		framebufferOffset = (SCREEN_OFFSET_X + ((SCREEN_OFFSET_Y + lineLoop) * SCREEN_WIDTH)) >> 1;

		cleanBackgroundRunner = (const dl_u16*)g_cleanBackground + ((lineLoop * FRAMEBUFFER_WIDTH) >> 1);
		framebufferRunner = (dl_u16*)(BUFFER_START) + framebufferOffset;

		for (stripLoop = 0; stripLoop < TRANSITION_STRIP_COUNT; stripLoop++)
		{
			memcpy(framebufferRunner, cleanBackgroundRunner, FRAMEBUFFER_WIDTH);
			framebufferRunner += (TRANSITION_STRIP_ROWS * (SCREEN_WIDTH >> 1));
			cleanBackgroundRunner += (TRANSITION_STRIP_ROWS * (FRAMEBUFFER_WIDTH >> 1));
		}
	}

	if (gameData_transitionCurrentLine == TRANSITION_STRIP_ROWS)
	{
		return;
	}

	framebufferOffset = (SCREEN_OFFSET_X + ((SCREEN_OFFSET_Y + gameData_transitionCurrentLine) * SCREEN_WIDTH)) >> 1;
	framebufferRunner = (dl_u16*)(BUFFER_START) + framebufferOffset;

	for (stripLoop = 0; stripLoop < TRANSITION_STRIP_COUNT; stripLoop++)
	{
		memset(framebufferRunner, TRANSITION_LINE_COLOR, FRAMEBUFFER_WIDTH);
		framebufferRunner += (TRANSITION_STRIP_ROWS * (SCREEN_WIDTH >> 1));
	}
}

void wipe_transition_update(Room* room)
{
	dl_u8 lineCount;
	dl_u32 counter;

	UNUSED(room);

	// wait to draw anything until the delay is over
	if (gameData_transitionInitialDelay)
	{
		gameData_transitionInitialDelay--;
		return;
	}

	// only update every other frame to simulate the 
	// original game.
	gameData_transitionFrameDelay = !gameData_transitionFrameDelay;

	if (gameData_transitionFrameDelay)
	{
		return;
	}

	// play the transition sound effect at the start
	if (!gameData_transitionCurrentLine)
	{
		Sound_Play(SOUND_SCREEN_TRANSITION, FALSE);
	}

	// do two lines at every four so that we
	// can finish when the transition sound effect does.
	lineCount = (gameData_transitionCurrentLine & 3) == 0 ? 2 : 1;
	gameData_transitionCurrentLine += lineCount;

	drawTransitionLines();
	swapVideoBuffers();
	drawTransitionLines();

	// wait counter
	counter = 4;
	while (counter) 
	{
		counter--;
		swapVideoBuffers();
	}

	g_oldTransitionCurrentLine = gameData_transitionCurrentLine;

	// we're done
	if (gameData_transitionCurrentLine == TRANSITION_STRIP_ROWS)
	{
		initEraseList();

		Game_EnterRoom(gameData_transitionRoomNumber);
	}
}
