#include <stdio.h>
#include "SMSlib.h"
#include <PSGLib.h>

#include "base_types.h"
#include "game_data.h"
#include "game.h"
#include "custom_background_types.h"
#include "chambers.h"
#include "rooms/titlescreen.h"
#include "dl_sound.h"
#include "string.h"
#include "joystick_data.h"
#include "bird.h"
#include "drops_manager.h"
#include "resources.h"
#include "terrain_tiles.h"

#include "sounds.h"

dl_u8 g_regenSpriteIndex;
#define REGEN_NUM_FRAMES 4

#define SCROLL_MIN_X -48
#define SCROLL_MAX_X 48

#define SCROLL_MIN_Y -24
#define SCROLL_MAX_Y 24

dl_s16 g_scrollY;
dl_s16 g_scrollX;

dl_u16 g_oldPlayerX = 0;
dl_u16 g_oldPlayerY = 0;

//dl_u8 tileMapBuffer[32 * 16];

dl_u8 g_transitionDirection;

typedef void (*DrawRoomFunction)(void);
DrawRoomFunction m_drawRoomFunctions[NUM_ROOMS_AND_ALL];

void drawChamber(void);
void drawTitleScreen(void);
void drawTransition(void);
void drawWipeTransition(void);
void drawGetReadyScreen(void);

void dl_memset(void* source, dl_u8 value, dl_u16 count)
{
	dl_u8* src = (dl_u8*)source;

	while (count--)
	{
		*src = value;
		src++;
	}
}

const dl_u8* sounds[SOUND_NUM_SOUNDS] = 
{
	jump_psg, // SOUND_JUMP				
	land_psg, // SOUND_LAND				
	transition_psg, // SOUND_SCREEN_TRANSITION	
	splat_psg, // SOUND_SPLAT				
	pickup_psg, // SOUND_PICKUP			
	run_psg, // SOUND_RUN				
	climb_up_psg, // SOUND_CLIMB_UP			
	climb_down_psg, // SOUND_CLIMB_DOWN		
};


dl_u8 isPlaying[SOUND_NUM_SOUNDS];

const dl_u8 isLooped[SOUND_NUM_SOUNDS] = 
{
	FALSE, // SOUND_JUMP				
	FALSE, // SOUND_LAND				
	FALSE, // SOUND_SCREEN_TRANSITION	
	FALSE, // SOUND_SPLAT				
	FALSE, // SOUND_PICKUP			
	TRUE, // SOUND_RUN				
	TRUE, // SOUND_CLIMB_UP			
	TRUE, // SOUND_CLIMB_DOWN		
};

const dl_u8 channels[SOUND_NUM_SOUNDS] = 
{
	SFX_CHANNEL2,
	SFX_CHANNELS2AND3,
	SFX_CHANNEL2,
	SFX_CHANNELS2AND3,
	SFX_CHANNEL2,
	SFX_CHANNELS2AND3,
	SFX_CHANNELS2AND3,
	SFX_CHANNELS2AND3,
};

void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
	if (loop)
	{
		if (isPlaying[soundIndex])
			return;

		PSGSFXPlayLoop(sounds[soundIndex], channels[soundIndex]);
		isPlaying[soundIndex] = TRUE;
	}
	else
		PSGSFXPlay(sounds[soundIndex], channels[soundIndex]);
}

void Sound_Stop(dl_u8 soundIndex)
{
	if (isLooped[soundIndex] && isPlaying[soundIndex])
		PSGSFXStop();

	isPlaying[soundIndex] = FALSE;
}

void Sound_StopAll(void)
{
	for (dl_u8 loop = 0; loop < SOUND_NUM_SOUNDS; loop++)
		Sound_Stop(loop);
}

void Ball_Draw(void)
{
	if (ballData_enabled)
	{
		SMS_addTwoAdjoiningSprites((ballData_x >> 7) - g_scrollX, 
									(ballData_y >> 8) - g_scrollY, 
									((dl_s8)ballData_fallStateCounter < 0) << 2);
	}
}

#define BIRD_TILE_INDEX 8

void Bird_Draw(dl_u16 currentTimer)
{
	// draw bird
	if (birdData_state && currentTimer == 0)
	{
		SMS_addTwoAdjoiningSprites((birdData_x >> 7) - g_scrollX,
									(birdData_y >> 8) - g_scrollY,
									BIRD_TILE_INDEX + (birdData_animationFrame << 2));
	}
}

#define TRUE 1
#define FALSE 0

const dl_u16 downlandPalette[] = 
{
	0x00, 
	RGB(0, 0, 15), 
	RGB(15, 7, 0), 
	RGB(15, 15, 15), 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00, 
	0x00
};

const dl_u16 blackPalette[] = 
{
	0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00
};

extern unsigned char const characterFont4bpp[1248];

extern unsigned char const ball4bpp[128]; // 4 tiles x 32 bytes
extern unsigned char const bird4bpp[128]; // 4 tiles x 32 bytes
extern unsigned char const diamond4bpp[128];  // 4 tiles x 32 bytes
extern unsigned char const door4bpp[128]; // 4 tiles x 32 bytes
extern unsigned char const drop4bpp[64]; // 2 tiles x 32 bytes
extern unsigned char const key4bpp[128]; // 4 tiles x 32 bytes
extern unsigned char const moneyBag4bpp[128]; // 4 tiles x 32 bytes
extern unsigned char const player4bpp[1280]; // 40 tiles x 32 bytes
extern unsigned char const playerSplat4bpp[384];
extern unsigned char const playerLives4bpp[640]; // 20 tiles x 32 bytes
//extern unsigned char const playerLivesRegen4bpp[256]; // 10 tiles x 32 bytes
extern unsigned char const playerRegen4bpp[1024]; // 40 tiles x 32 bytes
extern unsigned char const cursor4bpp[32]; // 1 tiles x 32 bytes
extern unsigned char const characterUIFont4bpp[352]; // 11 tiles x 32 bytes

dl_u16 tileText[22];

void drawTileTextXY(const dl_u8* text, dl_u16 tilex, dl_u16 tiley)
{
	dl_u16* tileTextRunner = tileText;

    // for each character
    while (*text != 0xff)
    {
		*tileTextRunner = *text + 195; // text tiles offset in vdp
		tileTextRunner++;
		text++;
    }

	SMS_loadTileMap(tilex, tiley, tileText, (tileTextRunner - tileText) << 1);
}

void drawTileText(const dl_u8* text, dl_u16 xyLocation)
{
    dl_u16 tilex = (xyLocation & 31);
    dl_u16 tiley = (xyLocation >> 8);

	drawTileTextXY(text, tilex, tiley);
}

// The terrain tiles are built from the shared terrain rows instead of being stored again.
// Each 2 bit CRT pixel covers two screen pixels: 00 is color 0, 01 is color 1 and 11 is
// color 3 (10 never shows up), so only bit planes 0 and 1 are ever set.
#define LOW_BIT_OF_EACH_PIXEL 0x55
#define BYTES_PER_TILE_ROW 4

typedef struct
{
	dl_u8 tile;
	dl_u8 row;
	dl_u16 planes; // plane 0 in the low byte, plane 1 in the high byte
} TerrainRowPatch;

// the exporter also looked at neighbouring pixels, which colors these two rows differently
#define TERRAIN_ROW_PATCH_COUNT 2

const TerrainRowPatch terrainRowPatches[TERRAIN_ROW_PATCH_COUNT] =
{
	{ 128, 5, 0x0707 },
	{ 131, 7, 0x0101 },
};

void loadTerrainTiles(void)
{
	SMS_setAddr(TILEtoADDR(0));

	for (dl_u8 tile = 0; tile < TERRAIN_TILE_ROW_LENGTH; tile++)
	{
		for (dl_u8 row = 0; row < TERRAIN_TILE_HEIGHT; row++)
		{
			dl_u8 rowPixels = terrainTileRows[row][tile];
			dl_u8 lowBits = rowPixels & LOW_BIT_OF_EACH_PIXEL;
			dl_u8 bothBits = rowPixels & (rowPixels >> 1) & LOW_BIT_OF_EACH_PIXEL;
			dl_u8 plane0 = lowBits | (lowBits << 1); // colors 1 and 3
			dl_u8 plane1 = bothBits | (bothBits << 1); // color 3

			SMS_setTile(plane0 | ((dl_u16)plane1 << 8)); // planes 0 and 1
			SMS_setTile(0); // planes 2 and 3
		}
	}

	for (dl_u8 loop = 0; loop < TERRAIN_ROW_PATCH_COUNT; loop++)
	{
		const TerrainRowPatch* patch = &terrainRowPatches[loop];

		SMS_setAddr(TILEtoADDR(patch->tile) + patch->row * BYTES_PER_TILE_ROW);
		SMS_setTile(patch->planes);
	}
}

// The room maps hold one byte a tile. The screen map wants two: the tile, then its flags,
// which are all 0 here.
#define ROOM_TILE_COUNT (32 * 24)

void loadRoomTileMap(const dl_u8* tileMap)
{
	SMS_setNextTileatXY(0, 0);

	for (dl_u16 loop = 0; loop < ROOM_TILE_COUNT; loop++)
	{
		SMS_setTile(tileMap[loop]);
	}
}

void chamber_draw(dl_u8 roomNumber)
{
	const SMSBackgroundData* backgroundData = (const SMSBackgroundData*)res_roomResources[roomNumber].backgroundDrawData;
	cleanBackground_setTileMap(backgroundData->tileMap);
	loadRoomTileMap(backgroundData->tileMap);
}


void get_ready_room_draw(dl_u8 roomNumber)
{
	(void)roomNumber;

	const SMSBackgroundData* backgroundData = (const SMSBackgroundData*)res_roomResources[TITLESCREEN_ROOM_INDEX].backgroundDrawData;
	cleanBackground_setTileMap(backgroundData->tileMap); // the player isn't in this room, so the title's terrain will do
	loadRoomTileMap(backgroundData->tileMap);

	// get ready text
	const dl_u8* getReadyString = gameData_currentPlayerData->playerNumber == PLAYER_ONE ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo;
	drawTileText(getReadyString, 0x0b66);
}

void titleScreen_draw(dl_u8 roomNumber)
{
	const SMSBackgroundData* backgroundData = (const SMSBackgroundData*)res_roomResources[roomNumber].backgroundDrawData;
	cleanBackground_setTileMap(backgroundData->tileMap);
	loadRoomTileMap(backgroundData->tileMap);

	drawTileText(res_string_downland, 0x03c9 + 64); // 0x07c9 original coco mem location
	drawTileText(res_string_writtenBy, 0x050a); // 0x090A original coco mem location
	drawTileText(res_string_michaelAichlmayer, 0x647); // 0x0A47 original coco mem location
	drawTileText(res_string_copyright1983, 0x789); // 0x0B89 original coco mem location
	drawTileText(res_string_spectralAssociates, 0x8c6); // 0x0CC6 original coco mem location
	drawTileText(res_string_licensedTo, 0xa0a); // 0x0E0A original coco mem location
	drawTileText(res_string_tandyCorporation, 0xb47); // 0x0F47 original coco mem location
	drawTileText(res_string_allRightsReserved, 0xc86); // 0x1086 original coco mem location

	drawTileTextXY(res_string_onePlayer, 11, 14); // 0x1305 original coco mem location
	drawTileTextXY(res_string_twoPlayer, 11, 15); // 0x1311 original coco mem location
	drawTileTextXY(res_string_highScore, 6, 17); // 0x158B original coco mem location

	drawTileTextXY(res_string_playerOne, 6, 18); // 0x1806 original coco mem location
	drawTileTextXY(res_string_playerTwo, 6, 19); // 0x1946 original coco mem location

	drawTileTextXY(gameData_playerData[PLAYER_ONE].scoreString, 18, 18);

	drawTileTextXY(gameData_playerData[PLAYER_TWO].scoreString, 18, 19);

	drawTileTextXY(gameData_string_highScore, 18, 17);
}

void updateScore(void)
{
}

// moving the dropsDrawRunner to global memory makes drawDrops twice as fast
const Drop* dropsDrawRunner;

void drawDrops(void)
{
    // draw drops
    dropsDrawRunner = dropData_drops;

	int counter = NUM_DROPS;
	while (counter--)
    {
        if ((dl_s8)dropsDrawRunner->wiggleTimer < 0 || // wiggling
            dropsDrawRunner->wiggleTimer > 1)   // falling
        {
			SMS_addSprite((dropsDrawRunner->x << 1) - g_scrollX, 
						  (dropsDrawRunner->y >> 8) - g_scrollY, 
						  24);
        }

        dropsDrawRunner++;
    }
}

const dl_u8 pickUpSprites[] = { 16, 30, 26 };
dl_u8 pickupx;
dl_u8 pickupy;
const Pickup* pickups;
dl_u8 playerMask;

void drawPickups(void)
{
	// draw pickups
	int roomIndex = gameData_currentRoom->roomNumber;
	pickups = &gameData_pickups[roomIndex][0];
	playerMask = gameData_currentPlayerData->playerMask;

	for (int loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
	{
		if ((pickups->state & playerMask))
		{
			const dl_u8 tileIndex = pickUpSprites[pickups->type];

			pickupx = (pickups->x) << 1;
			pickupy = pickups->y;

			SMS_addTwoAdjoiningSprites(pickupx - g_scrollX, pickupy - g_scrollY, tileIndex);
		}

		pickups++;
	}
}

void drawDoors(void)
{
	// draw doors
    dl_u8 roomNumber = gameData_currentRoom->roomNumber;
	const DoorInfoData* doorInfoData = &res_roomResources[roomNumber].doorInfoData;
	const DoorInfo* doorInfoRunner = doorInfoData->doorInfos;

	const dl_u8* doorStateData = gameData_doorStateData;
	dl_u8 playerMask = gameData_currentPlayerData->playerMask;

	for (dl_u8 loop = 0; loop < doorInfoData->drawInfosCount; loop++)
	{
        if ((doorStateData[doorInfoRunner->globalDoorIndex] & playerMask) &&
			doorInfoRunner->x != 0xff)
		{
			dl_u8 xPosition = (dl_u8)(doorInfoRunner->x << 1);

			// adjust the door position, as per the original game.
			xPosition += (xPosition > 80 ? 14 : -8);

			SMS_addTwoAdjoiningSprites(xPosition - g_scrollX, doorInfoRunner->y - g_scrollY, 20);
		}

		doorInfoRunner++;
	}
}

dl_u8 g_playerTileIndex;

void drawLives(const PlayerData* playerData)
{
	dl_u8 tileIndex = 86 + (playerData->currentSpriteNumber << 2);
	SMS_addTwoAdjoiningSprites(48, 24, tileIndex);

	SMS_addSprite(64, 24, 180);
	SMS_addSprite(72, 24, 160 + (playerData->lives << 1));
}

extern volatile unsigned int KeysStatus;
extern volatile unsigned int PreviousKeysStatus;

void updateControls(dl_u8 controllerIndex)
{
	(void)controllerIndex;

    dl_u8 leftDown;
    dl_u8 rightDown;
    dl_u8 upDown;
    dl_u8 downDown;
    dl_u8 jumpDown;
	dl_u8 startDown;

    // use same controls for player 1 and 2
	leftDown = (KeysStatus & PORT_A_KEY_LEFT) != 0;
	rightDown = (KeysStatus & PORT_A_KEY_RIGHT) != 0;
	upDown = (KeysStatus & PORT_A_KEY_UP) != 0;
	downDown = (KeysStatus & PORT_A_KEY_DOWN) != 0;
	jumpDown = ((KeysStatus & PORT_A_KEY_1) != 0) || ((KeysStatus & PORT_A_KEY_2) != 0);

	startDown = (KeysStatus & GG_KEY_START) != 0;

    joystickState_leftPressed = (!joystickState_leftDown) & leftDown;
    joystickState_rightPressed = (!joystickState_rightDown) & rightDown;

	joystickState_upPressed = (!joystickState_upDown) & upDown;
	joystickState_downPressed = (!joystickState_downDown) & downDown;

    joystickState_jumpPressed =  (!joystickState_jumpDown) & jumpDown;
	joystickState_startPressed = (!joystickState_startDown) & startDown;

    joystickState_leftDown = leftDown;
    joystickState_rightDown = rightDown;
    joystickState_upDown = upDown;
    joystickState_downDown = downDown;
    joystickState_jumpDown = jumpDown;
	joystickState_startDown = startDown;

#ifdef DEV_MODE
    dl_u8 debugStateDown = (KeysStatus & PORT_A_KEY_2) != 0;

    joystickState_debugStatePressed = !joystickState_debugStateDown & debugStateDown;
    joystickState_debugStateDown = debugStateDown;
#endif
}



void GameRunner_ChangedRoomCallback(const dl_u8 roomNumber, dl_s8 transitionType);

// unsigned int dst, const void *src, unsigned int size
// SMS_VRAMmemcpy((tilefrom)*32,(src),(size))
void load16x8SpriteTiles(const dl_u8* src, dl_u16 tilefrom, dl_u8 tileWidth)
{
	for (dl_u8 loop = 0; loop < tileWidth; loop++)
	{
		SMS_loadTiles(src, tilefrom, 32); // 4 tiles x 32 bytes

		src += 32;
		tilefrom += 2;
	}
}

void load16x16SpriteTiles(const dl_u8* src, dl_u16 tilefrom, dl_u8 frames)
{
	for (dl_u8 loop = 0; loop < frames; loop++)
	{
		SMS_loadTiles(src, tilefrom, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 64, tilefrom + 1, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 32, tilefrom + 2, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 96, tilefrom + 3, 32); // 4 tiles x 32 bytes

		src += (32 * 4);
		tilefrom += 4;
	}
}

void load24x16SpriteTiles(const dl_u8* src, dl_u16 tilefrom, dl_u8 frames)
{
	for (dl_u8 loop = 0; loop < frames; loop++)
	{
		SMS_loadTiles(src, tilefrom, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 96, tilefrom + 1, 32); // 4 tiles x 32 bytes

		SMS_loadTiles(src + 32, tilefrom + 2, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 128, tilefrom + 3, 32); // 4 tiles x 32 bytes

		SMS_loadTiles(src + 64, tilefrom + 4, 32); // 4 tiles x 32 bytes
		SMS_loadTiles(src + 160, tilefrom + 5, 32); // 4 tiles x 32 bytes

		src += (32 * 6);
		tilefrom += 6;
	}
}

void PSGUpdate(void)
{
	PSGSFXFrame();
}

void main(void)
{
	/* Clear VRAM */
	SMS_VRAMmemsetW(0, 0x0000, 16384);
	SMS_setSpriteMode(SPRITEMODE_TALL);

	/* Turn on the display */
	SMS_displayOn();
	GG_loadBGPalette(blackPalette);
	GG_loadSpritePalette(blackPalette);
	SMS_waitForVBlank ();

	SMS_initSprites();
	SMS_copySpritestoSAT();

	// load tiles for background
	load16x8SpriteTiles(ball4bpp, 256, 4); // 4 tiles x 32 bytes
	load16x8SpriteTiles(bird4bpp, 256 + 8, 4); // 4 tiles x 32 bytes
	load16x16SpriteTiles(diamond4bpp, 256 + 16, 1);  // 4 tiles x 32 bytes
	load16x16SpriteTiles(door4bpp, 256 + 20, 1); // 4 tiles x 32 bytes
	SMS_loadTiles(drop4bpp, 256 + 24, 64); // 2 tiles x 32 bytes
	load16x16SpriteTiles(key4bpp, 256 + 26, 1); // 4 tiles x 32 bytes
	load16x16SpriteTiles(moneyBag4bpp, 256 + 30, 1); // 4 tiles x 32 bytes
	load16x16SpriteTiles(player4bpp, 256 + 34, 10); // 40 tiles x 32 bytes
	load24x16SpriteTiles(playerSplat4bpp, 256 + 74, 2); // 12 tiles x 32 bytes
	
	load16x8SpriteTiles(playerLives4bpp, 256 + 86, 20); // 20 tiles x 32 bytes
	load16x16SpriteTiles(playerRegen4bpp, 256 + 126, 8); // 32 tiles x 32 bytes
	load16x8SpriteTiles(cursor4bpp, 256 + 158, 1); // 1 tiles x 32 bytes

	load16x8SpriteTiles(characterUIFont4bpp, 256 + 160, 11); // 16 tiles x 32 bytes

	g_regenSpriteIndex = 0;

	loadTerrainTiles();
	SMS_loadTiles(characterFont4bpp, 195, 1248);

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
    m_drawRoomFunctions[TRANSITION_ROOM_INDEX] = drawTransition;
    m_drawRoomFunctions[WIPE_TRANSITION_ROOM_INDEX] = drawWipeTransition;
    m_drawRoomFunctions[GET_READY_ROOM_INDEX] = drawGetReadyScreen;

	Game_ChangedRoomCallback = GameRunner_ChangedRoomCallback;

    Game_Init();

	dl_u8 controllerIndex = 0;

	SMS_setFrameInterruptHandler(PSGUpdate);

	for(;;) 
	{ 
        if (gameData_currentPlayerData != NULL)
        {
            controllerIndex = gameData_currentPlayerData->playerNumber;
        }

		updateControls(controllerIndex);

		if (joystickState_startPressed)
		{
			gameData_paused = !gameData_paused;

			if (gameData_paused)
				Sound_StopAll();
		}

		// Game Loop
		SMS_initSprites();

		if (!gameData_paused)
		{
			Game_Update();
		}

		m_drawRoomFunctions[gameData_currentRoom->roomNumber]();

		SMS_setBGScrollX(-g_scrollX);

		dl_u8 effectiveScrolly = g_scrollY < 0 ? 224 + g_scrollY : g_scrollY;
		SMS_setBGScrollY(effectiveScrolly);
	

		// VBLANK
		SMS_waitForVBlank ();

		UNSAFE_SMS_copySpritestoSAT();
	}
}


void GameRunner_ChangedRoomCallback(const dl_u8 roomNumber, dl_s8 transitionType)
{
	g_oldPlayerX = 0xffff;
	g_oldPlayerY = 0xffff;

	UNUSED(roomNumber);

	SMS_waitForVBlank();
	SMS_initSprites();
	SMS_copySpritestoSAT();

	if (transitionType < 0)
	{
		//SMS_debugPrintf("downland palette 2\n");
		GG_loadBGPalette(downlandPalette);
		GG_loadSpritePalette(downlandPalette);
	}
}

SMS_EMBED_SEGA_ROM_HEADER(9999,0);
SMS_EMBED_SDSC_HEADER_AUTO_DATE(1,0,"pw","Downland","Downland ported to the Sega Game Gear");


void updateScroll(dl_u16 playerX, dl_u16 playerY)
{
	if (g_oldPlayerX == 0xffff)
	{
		g_oldPlayerX = playerX;
		g_oldPlayerY = playerY;

		g_scrollX = playerX > 128 ? SCROLL_MAX_X : SCROLL_MIN_X;
		g_scrollY = playerY > 96 ? SCROLL_MAX_Y : SCROLL_MIN_Y;
	}

	dl_u16 screenX = playerX - g_scrollX;
	dl_u16 screenY = playerY - g_scrollY;
	
	dl_s16 deltaX = (dl_s16)playerX - (dl_s16)g_oldPlayerX;
	dl_s16 deltaY = (dl_s16)playerY - (dl_s16)g_oldPlayerY;
	
	if (deltaX < 0 && screenX < 100)
	{
		g_scrollX += deltaX;
	}
	
	if (deltaX > 0 && screenX > 140)
	{
		g_scrollX += deltaX;
	}

	if (deltaY < 0 && screenY < 60)
	{
		g_scrollY += deltaY;
	}
	
	if (deltaY > 0 && screenY > 100)
	{
		g_scrollY += deltaY;
	}
	
	if (g_scrollX < SCROLL_MIN_X)
		g_scrollX = SCROLL_MIN_X;
	if (g_scrollX > SCROLL_MAX_X)
		g_scrollX = SCROLL_MAX_X;

	if (g_scrollY < SCROLL_MIN_Y)
		g_scrollY = SCROLL_MIN_Y;
	if (g_scrollY > SCROLL_MAX_Y)
		g_scrollY = SCROLL_MAX_Y;
	
	g_oldPlayerX = playerX;
	g_oldPlayerY = playerY;
}

dl_u8 tickTock;

void drawChamber(void)
{
	PlayerData* playerData = gameData_currentPlayerData;

	dl_u8 playerX = (playerData->x >> 8) << 1;
	dl_u8 playerY = (playerData->y >> 8);

	updateScroll(playerX, playerY);

	dl_u16 currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];



	dl_u8 tileIndex;

	SMS_addSprite(170, 160, 160 + (gameData_string_timer[1] << 1));
	SMS_addSprite(178, 160, 160 + (gameData_string_timer[2] << 1));
	SMS_addSprite(186, 160, 160 + (gameData_string_timer[3] << 1));
	SMS_addSprite(194, 160, 160 + (gameData_string_timer[4] << 1));

	// draw player
	switch (playerData->state)
	{
	case PLAYER_STATE_SPLAT: 

		tileIndex = 74 + (playerData->splatFrameNumber * 6);

		SMS_addThreeAdjoiningSprites(playerX - g_scrollX, playerY + 7 - g_scrollY, tileIndex);

		break;

	case PLAYER_STATE_REGENERATION: 

		if (!gameData_paused)
		{
			g_regenSpriteIndex++;
			if (g_regenSpriteIndex == REGEN_NUM_FRAMES)
				g_regenSpriteIndex = 0;
		}

		if (playerData->facingDirection)
		{
			tileIndex = 126 + (g_regenSpriteIndex << 2);
		}
		else
		{
			tileIndex = 126 + ((g_regenSpriteIndex + REGEN_NUM_FRAMES) << 2);
		}

		SMS_addTwoAdjoiningSprites(playerX - g_scrollX, playerY - g_scrollY, tileIndex);

		break;

	default: 
		g_playerTileIndex = 34 + (playerData->currentSpriteNumber << 2);

		SMS_addTwoAdjoiningSprites(playerX - g_scrollX, playerY - g_scrollY, g_playerTileIndex);
	}

	drawDoors();

	tickTock = !tickTock;

	if (tickTock)
	{
		drawLives(playerData);
		Ball_Draw();
		Bird_Draw(currentTimer);
		drawPickups();
		drawDrops();
	}
	else
	{
		drawDrops();
		drawPickups();
		Bird_Draw(currentTimer);
		Ball_Draw();
		drawLives(playerData);
	}


}

void drawTitleScreen(void)
{
	if (joystickState_upPressed)
	{
		gameData_numPlayers = 1;

	}
	else if (joystickState_downPressed)
	{
		gameData_numPlayers = 2;
	}

	g_scrollX = -4;
	g_scrollY = 0;

	drawDrops();

	dl_u8 y = gameData_numPlayers == 1 ? 115 : 123;

	SMS_addSprite(83, y, 158);
}

void drawTransition(void)
{
}

void drawWipeTransition(void)
{
	if (gameData_transitionInitialDelay == 29)
    {
		PlayerData* playerData = gameData_currentPlayerData;

		dl_u16 playerX;
		dl_u16 playerY;

		if (playerData->isDead)
		{
			//SMS_debugPrintf("respawn %d from death\n", playerData->playerNumber);
			playerX = GET_HIGH_BYTE(playerData->x) << 1;
			playerY = GET_HIGH_BYTE(playerData->y);
		}
		else if (playerData->lastDoor)
		{
			//SMS_debugPrintf("last door\n");
			playerX = playerData->lastDoor->xLocationInNextRoom << 1;
			playerY = playerData->lastDoor->yLocationInNextRoom;
		}
		else
		{
			//SMS_debugPrintf("player start\n");
			playerX = PLAYER_START_X << 1;
			playerY = PLAYER_START_Y;
		}

		updateScroll(playerX, playerY);
    }
}

void drawGetReadyScreen(void)
{
	g_scrollX = 0;
	g_scrollY = 0;

	drawDrops();
}

#define INITIAL_TRANSITION_DELAY 30

void transition_init(const Room* targetRoom)
{
	SMS_waitForVBlank();
	SMS_initSprites();
	SMS_copySpritestoSAT();
	SMS_VRAMmemset(XYtoADDR((0),(0)), 0, 32 * 24 * 2);

	////SMS_debugPrintf("black palette\n");
	GG_loadBGPalette(blackPalette);
	GG_loadSpritePalette(blackPalette);

	// init the clean background with the target room. 
	// it'll be revealed at the end of the transition.
	targetRoom->draw(gameData_transitionRoomNumber);

	// setup screen transition
	gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;

	////SMS_debugPrintf("transition_init\n");
}

void transition_update(Room* room)
{
	UNUSED(room);

	// wait to draw anything until the delay is over
	if (gameData_transitionInitialDelay)
	{
		gameData_transitionInitialDelay--;
		////SMS_debugPrintf("transition_update delay\n");
		return;
	}

	////SMS_debugPrintf("transition_update enter game room\n");
	Game_EnterRoom(gameData_transitionRoomNumber);
}

void wipe_transition_init(const Room* targetRoom)
{
	UNUSED(targetRoom);

	SMS_waitForVBlank();
	SMS_initSprites();
	SMS_copySpritestoSAT();
	SMS_VRAMmemset(XYtoADDR((0),(0)), 0, 32 * 24 * 2);

	// setup screen transition
	gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
	gameData_transitionCurrentLine = 0;
	gameData_transitionFrameDelay = 0;

	const PlayerData* playerData = gameData_currentPlayerData;
	g_transitionDirection = playerData->lastDoor->xLocationInNextRoom < 50;

	//SMS_debugPrintf("transition_init\n");
}

void wipe_transition_update(Room* room)
{
	UNUSED(room);

	// wait to draw anything until the delay is over
	if (gameData_transitionInitialDelay)
	{
		gameData_transitionInitialDelay--;
		//SMS_debugPrintf("transition_update delay\n");
		return;
	}

	// only update every other frame to simulate the 
	// original game.
	gameData_transitionFrameDelay = !gameData_transitionFrameDelay;

	if (gameData_transitionFrameDelay)
		return;

	// play the transition sound effect at the start
	if (!gameData_transitionCurrentLine)
	{
		Sound_Play(SOUND_SCREEN_TRANSITION, FALSE);
	}

	dl_u8 currentColumn = g_transitionDirection ? gameData_transitionCurrentLine : 31 - gameData_transitionCurrentLine;
	dl_s8 offset = g_transitionDirection ? 1 : -1;
	dl_u16 flip = g_transitionDirection ? TILE_FLIPPED_X : 0;

	const SMSBackgroundData* backgroundData = (const SMSBackgroundData*)res_roomResources[gameData_transitionRoomNumber].backgroundDrawData;
	for (dl_u8 loop = 0; loop < 24; loop++)
	{
		SMS_setTileatXY(currentColumn, 
						loop, 
						backgroundData->tileMap[currentColumn + (loop << 5)]);

		if (currentColumn > 0 && currentColumn < 30)
		{
			SMS_setTileatXY(currentColumn + offset, loop, 18 | flip);
		}
	}

	gameData_transitionCurrentLine++;

	// we're done
	if (gameData_transitionCurrentLine == 32)
	{
		const Room* transitionRoom = g_rooms[gameData_transitionRoomNumber];
		transitionRoom->draw(gameData_transitionRoomNumber);

		Game_EnterRoom(gameData_transitionRoomNumber);
	}
}
