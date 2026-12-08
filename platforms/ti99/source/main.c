// Downland_C for the TI-99/4A (with the 32KB memory expansion).
//
// The game (game_8bit) is drawn the way the SG-1000 and ColecoVision ports draw it, as the
// TI has the same video chip: the rooms are tile maps, and everything that moves, the
// pickups and the doors are hardware sprites. The program runs from the memory expansion.
//
// As in the NABU port, the clean background the game uses for collisions is a buffer in RAM
// (ENABLE_CLEAN_BACKGROUND_DRAW): when a room is set up, drawBackground draws the room into
// it from the original game's shape data, and the title and get ready screens draw their
// text into it too, as the drops land on the text. Only the tile maps stay in the cartridge
// (see bank_header.asm and build/linker.ld).

#include "base_types.h"
#include "game_data.h"
#include "game.h"
#include "draw_utils.h"
#include "chambers.h"
#include "rooms/titlescreen.h"
#include "dl_sound.h"
#include "joystick_data.h"
#include "bird.h"
#include "drops_manager.h"
#include "resources.h"
#include "sprites.h"
#include "strings.h"

#include "ti99_hardware.h"

void Sound_Silence(void);
void Sound_PlayFrame(void);

// Cartridge banks: 0 to 3 hold the program, 4 the chambers' tile maps, 5 the title screen's
// (which the get ready screen uses too), 6 the tile set and sprite patterns (only needed at
// start up). The font stays in the program: drawText draws text into the clean background.
#define CHAMBER_TILE_MAP_BANK       4
#define TITLE_SCREEN_TILE_MAP_BANK  5
#define GRAPHICS_BANK               6

static const dl_u8 roomToBankNumber[NUM_ROOMS_AND_ALL] =
{
    CHAMBER_TILE_MAP_BANK, // chambers 0 to 9
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,
    TITLE_SCREEN_TILE_MAP_BANK,
    CHAMBER_TILE_MAP_BANK,      // transition screen: it draws nothing, so any bank will do
    CHAMBER_TILE_MAP_BANK,      // wipe transition screen: also any bank
    TITLE_SCREEN_TILE_MAP_BANK  // get ready screen
};

extern const dl_u8 tileSet1bpp[1560];
extern const dl_u8 characterFont1bpp[312];
extern const dl_u8 drop1bpp[8];
extern const dl_u8 cursor1bpp[8];

// Where things are in the video chip (the same as the SG-1000 port)
#define TEXT_FIRST_TILE             195
#define BALL_PATTERN                0
#define BIRD_PATTERN                8
#define DIAMOND_PATTERN             16
#define DOOR_PATTERN                20
#define DROP_PATTERN                24
#define KEY_PATTERN                 28
#define MONEY_BAG_PATTERN           32
#define PLAYER_PATTERN              36
#define PLAYER_SPLAT_PATTERN        76
#define PLAYER_LIVES_PATTERN        84
#define PLAYER_REGENERATION_PATTERN 124
#define CURSOR_PATTERN              156
#define PLAYER_LIVES_REGENERATION_PATTERN 160
#define PATTERNS_PER_16X16_SPRITE   4

#define REGENERATION_FRAME_COUNT    4
#define WIPE_LINE_TILE              18
#define TITLE_SCREEN_CURSOR_Y       122
#define TITLE_SCREEN_ONE_PLAYER_X   32
#define TITLE_SCREEN_TWO_PLAYER_X   128
#define GET_READY_TEXT_LOCATION     0x0b66
#define DOOR_RIGHT_SIDE_START_X     80
#define DOOR_RIGHT_SIDE_ADJUSTMENT  14
#define DOOR_LEFT_SIDE_ADJUSTMENT   (-8)
#define WIPE_DIRECTION_LEFT_LIMIT   50
#define INITIAL_TRANSITION_DELAY    30
#define PLAYER_SPLAT_Y_OFFSET       6

dl_u8 g_regenSpriteIndex;
dl_u8 g_transitionDirection;

typedef void (*DrawRoomFunction)(void);
static DrawRoomFunction drawRoomFunctions[NUM_ROOMS_AND_ALL];

// the pickup and door sprites are built again before they are next drawn (see drawPickups)
static dl_u8 roomSpritesNeedRebuilding = TRUE;

static void drawChamber(void);
static void drawTitleScreen(void);
static void drawNothing(void);
static void drawGetReadyScreen(void);

void dl_memset(void* destination, dl_u8 value, dl_u16 count)
{
    dl_u8* destinationRunner = (dl_u8*)destination;

    while (count--)
    {
        *destinationRunner = value;
        destinationRunner++;
    }
}

// Text

static void drawTileText(const dl_u8* text, dl_u16 xyLocation)
{
    dl_u16 tileX = xyLocation & 31;
    dl_u16 tileY = xyLocation >> 8;

    Vdp_WriteText(text, VRAM_NAME_TABLE + (tileY << 5) + tileX, TEXT_FIRST_TILE);
}

// For the title and get ready screens, where the drops land on the text.
static void drawTextOnScreenAndBackground(const dl_u8* text, dl_u16 xyLocation)
{
    drawTileText(text, xyLocation);
    drawText(text, characterFont1bpp, gameData_cleanBackground, xyLocation);
}

// Draws the room's clean background (for collisions) and its tile map. The room's tile map
// bank is selected (transition_init and wipe_transition_init select it).
static void drawRoomBackground(dl_u8 backgroundIndex)
{
    drawBackground(res_backgroundDrawData[backgroundIndex], &res_backgroundShapeDrawData, gameData_cleanBackground);
    Vdp_LoadTileMap(0, 0, res_backgroundTileMaps[backgroundIndex], SCREEN_TILE_COUNT);
}

// Room drawing, called by the game when a room is set up

void chamber_draw(dl_u8 roomNumber)
{
    PlayerData* playerData;

    roomSpritesNeedRebuilding = TRUE;

    drawRoomBackground(roomNumber);

    if (!gameData_currentPlayerData->playerNumber)
    {
        drawTileText(res_string_pl1, PLAYERLIVES_TEXT_DRAW_LOCATION);
    }
    else
    {
        drawTileText(res_string_pl2, PLAYERLIVES_TEXT_DRAW_LOCATION);
    }

    drawTileText(res_string_chamber, CHAMBER_TEXT_DRAW_LOCATION);

    gameData_string_roomNumber[0] = roomNumber;
    drawTileText(gameData_string_roomNumber, CHAMBER_NUMBER_TEXT_DRAW_LOCATION);

    // the score is only drawn here and when it changes (updateScore)
    playerData = gameData_currentPlayerData;
    convertScoreToString(playerData->score, playerData->scoreString);
    drawTileText(playerData->scoreString, SCORE_DRAW_LOCATION);

    drawTileText(gameData_string_timer, TIMER_DRAW_LOCATION);
}

void get_ready_room_draw(dl_u8 roomNumber)
{
    const dl_u8* getReadyString;

    UNUSED(roomNumber);

    // the title screen's background, with the get ready text
    drawRoomBackground(TITLESCREEN_ROOM_INDEX);

    getReadyString = gameData_currentPlayerData->playerNumber == PLAYER_ONE ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo;
    drawTextOnScreenAndBackground(getReadyString, GET_READY_TEXT_LOCATION);
}

void titleScreen_draw(dl_u8 roomNumber)
{
    drawRoomBackground(roomNumber);

    // the locations are the original CoCo screen locations less >400
    drawTextOnScreenAndBackground(res_string_downland, 0x03c9 + 64);
    drawTextOnScreenAndBackground(res_string_writtenBy, 0x050a);
    drawTextOnScreenAndBackground(res_string_michaelAichlmayer, 0x647);
    drawTextOnScreenAndBackground(res_string_copyright1983, 0x789);
    drawTextOnScreenAndBackground(res_string_spectralAssociates, 0x8c6);
    drawTextOnScreenAndBackground(res_string_licensedTo, 0xa0a);
    drawTextOnScreenAndBackground(res_string_tandyCorporation, 0xb47);
    drawTextOnScreenAndBackground(res_string_allRightsReserved, 0xc86);
    drawTextOnScreenAndBackground(res_string_onePlayer, 0xf05);
    drawTextOnScreenAndBackground(res_string_twoPlayer, 0xf11);
    drawTextOnScreenAndBackground(res_string_highScore, 0x118b);
    drawTextOnScreenAndBackground(res_string_playerOne, 0x1406);
    drawTextOnScreenAndBackground(res_string_playerTwo, 0x1546);

    // the score strings and the high score are kept up to date by Game_UpdateHighScores
    drawTextOnScreenAndBackground(gameData_playerData[PLAYER_ONE].scoreString, TITLESCREEN_PLAYERONE_SCORE_LOCATION);
    drawTextOnScreenAndBackground(gameData_playerData[PLAYER_TWO].scoreString, TITLESCREEN_PLAYERTWO_SCORE_LOCATION);
    drawTextOnScreenAndBackground(gameData_string_highScore, TITLESCREEN_HIGHSCORE_LOCATION);
}

void updateScore(void)
{
    // a pickup was collected (and a door may have opened)
    roomSpritesNeedRebuilding = TRUE;

    convertScoreToString(gameData_currentPlayerData->score, gameData_currentPlayerData->scoreString);
    drawTileText(gameData_currentPlayerData->scoreString, SCORE_DRAW_LOCATION);
}

// Sprites drawn every frame

void Ball_Draw(void)
{
    if (ballData_enabled)
    {
        Sprites_Add((ballData_x >> 8) << 1,
                    (ballData_y >> 8) - 1,
                    BALL_PATTERN + (((dl_s8)ballData_fallStateCounter < 0) << 2),
                    COLOR_LIGHT_BLUE);
    }
}

void Bird_Draw(dl_u16 currentTimer)
{
    if (birdData_state && currentTimer == 0)
    {
        Sprites_Add((birdData_x >> 8) << 1,
                    (birdData_y >> 8) - 1,
                    BIRD_PATTERN + (birdData_animationFrame << 2),
                    COLOR_WHITE);
    }
}

static void drawDrops(void)
{
    const Drop* dropsRunner = dropData_drops;
    dl_u8 loop;

    for (loop = 0; loop < NUM_DROPS; loop++)
    {
        // wiggling or falling
        if ((dl_s8)dropsRunner->wiggleTimer < 0 || dropsRunner->wiggleTimer > 1)
        {
            Sprites_Add(dropsRunner->x << 1, (dropsRunner->y >> 8) - 1, DROP_PATTERN, COLOR_WHITE);
        }

        dropsRunner++;
    }
}

// diamond, money bag, key
static const dl_u8 pickupPatterns[] = { DIAMOND_PATTERN, MONEY_BAG_PATTERN, KEY_PATTERN };
static const dl_u8 pickupColors[] = { COLOR_LIGHT_RED, COLOR_LIGHT_GREEN, COLOR_CYAN };

// The pickups and doors only change when a pickup is collected (which calls updateScore) or
// when a room is drawn (a new room, or the other player's turn), so their sprites are
// built then and copied into the sprite table each frame.

#define MAXIMUM_DOORS_PER_ROOM  8   // chamber 3 has the most, 7

static dl_u8 pickupSprites[NUM_PICKUPS_PER_ROOM * BYTES_PER_SPRITE] __attribute__((aligned(2)));
static dl_u8 pickupSpriteCount;
static dl_u8 doorSprites[MAXIMUM_DOORS_PER_ROOM * BYTES_PER_SPRITE] __attribute__((aligned(2)));
static dl_u8 doorSpriteCount;
// writes one sprite into a list; returns the number of sprites written (a y of >D0 would
// end the sprite list, so that sprite is left out)
static dl_u8 writeSprite(dl_u8* sprite, dl_u8 x, dl_u8 y, dl_u8 pattern, dl_u8 color)
{
    if (y == SPRITE_LIST_END_MARKER)
    {
        return 0;
    }

    sprite[0] = y;
    sprite[1] = x;
    sprite[2] = pattern;
    sprite[3] = color;
    return 1;
}

static void buildPickupSprites(void)
{
    const Pickup* pickups = &gameData_pickups[gameData_currentRoom->roomNumber][0];
    dl_u8 playerMask = gameData_currentPlayerData->playerMask;
    dl_u8 loop;

    pickupSpriteCount = 0;

    for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
    {
        if (pickups->state & playerMask)
        {
            pickupSpriteCount += writeSprite(&pickupSprites[pickupSpriteCount * BYTES_PER_SPRITE],
                                             pickups->x << 1,
                                             pickups->y - 1,
                                             pickupPatterns[pickups->type],
                                             pickupColors[pickups->type]);
        }

        pickups++;
    }
}

static void buildDoorSprites(void)
{
    const DoorInfoData* doorInfoData = &res_roomResources[gameData_currentRoom->roomNumber].doorInfoData;
    const DoorInfo* doorInfoRunner = doorInfoData->doorInfos;
    dl_u8 playerMask = gameData_currentPlayerData->playerMask;
    dl_u8 loop;

    doorSpriteCount = 0;

    for (loop = 0; loop < doorInfoData->drawInfosCount && doorSpriteCount < MAXIMUM_DOORS_PER_ROOM; loop++)
    {
        if ((gameData_doorStateData[doorInfoRunner->globalDoorIndex] & playerMask) &&
            doorInfoRunner->x != 0xff)
        {
            dl_u8 xPosition = (dl_u8)(doorInfoRunner->x << 1);

            // adjust the door position, as the original game does
            if (xPosition > DOOR_RIGHT_SIDE_START_X)
            {
                xPosition += DOOR_RIGHT_SIDE_ADJUSTMENT;
            }
            else
            {
                xPosition += DOOR_LEFT_SIDE_ADJUSTMENT;
            }

            doorSpriteCount += writeSprite(&doorSprites[doorSpriteCount * BYTES_PER_SPRITE],
                                           xPosition,
                                           doorInfoRunner->y - 1,
                                           DOOR_PATTERN,
                                           COLOR_MEDIUM_RED);
        }

        doorInfoRunner++;
    }
}

static void rebuildRoomSpritesIfNeeded(void)
{
    if (roomSpritesNeedRebuilding)
    {
        buildPickupSprites();
        buildDoorSprites();
        roomSpritesNeedRebuilding = FALSE;
    }
}

static void drawPickups(void)
{
    rebuildRoomSpritesIfNeeded();
    Sprites_AddPrebuilt(pickupSprites, pickupSpriteCount);
}

static void drawDoors(void)
{
    rebuildRoomSpritesIfNeeded();
    Sprites_AddPrebuilt(doorSprites, doorSpriteCount);
}

static void drawUIPlayerLives(const PlayerData* playerData)
{
    dl_u8 x = PLAYERLIVES_ICON_X << 1;
    dl_u8 y = PLAYERLIVES_ICON_Y - 2;
    dl_u8 pattern = PLAYER_LIVES_PATTERN + (playerData->currentSpriteNumber << 2);
    dl_u8 count = playerData->lives;

    while (count--)
    {
        Sprites_Add(x, y - 1, pattern, COLOR_WHITE);
        x += (PLAYERLIVES_ICON_SPACING << 1);
    }

    if (playerData->state == PLAYER_STATE_REGENERATION)
    {
        if (playerData->facingDirection)
        {
            pattern = PLAYER_LIVES_REGENERATION_PATTERN + (g_regenSpriteIndex << 2);
        }
        else
        {
            pattern = PLAYER_LIVES_REGENERATION_PATTERN + ((g_regenSpriteIndex + REGENERATION_FRAME_COUNT) << 2);
        }

        Sprites_Add(x, y - 1, pattern, COLOR_WHITE);
    }
}

// Controls: joystick 1 for player one, joystick 2 for player two. The TI joystick has one
// button, which jumps.

static void updateControls(dl_u8 joystickNumber)
{
    dl_u8 joystickBits = Joystick_Read(joystickNumber);
    dl_u8 leftDown = (joystickBits & JOYSTICK_LEFT) != 0;
    dl_u8 rightDown = (joystickBits & JOYSTICK_RIGHT) != 0;
    dl_u8 upDown = (joystickBits & JOYSTICK_UP) != 0;
    dl_u8 downDown = (joystickBits & JOYSTICK_DOWN) != 0;
    dl_u8 jumpDown = (joystickBits & JOYSTICK_FIRE) != 0;

    joystickState_leftPressed = (!joystickState_leftDown) & leftDown;
    joystickState_rightPressed = (!joystickState_rightDown) & rightDown;
    joystickState_jumpPressed = (!joystickState_jumpDown) & jumpDown;

    joystickState_leftDown = leftDown;
    joystickState_rightDown = rightDown;
    joystickState_upDown = upDown;
    joystickState_downDown = downDown;
    joystickState_jumpDown = jumpDown;

#ifdef DEV_MODE
    joystickState_debugStatePressed = FALSE;
    joystickState_debugStateDown = FALSE;
#endif
}

// Video setup

static void load16x8SpritePatterns(const dl_u8* source, dl_u16 firstPattern, dl_u8 frameCount)
{
    dl_u8 loop;

    for (loop = 0; loop < frameCount; loop++)
    {
        Vdp_LoadSpritePatterns(source, firstPattern, BYTES_PER_TILE);
        source += BYTES_PER_TILE;
        firstPattern += 2;
    }
}

// The data is stored row by row (top left, top right, bottom left, bottom right as 8x8
// tiles: 0, 2, 1, 3); the video chip wants the columns first.
static void load16x16SpritePatterns(const dl_u8* source, dl_u16 firstPattern, dl_u8 frameCount)
{
    dl_u8 loop;

    for (loop = 0; loop < frameCount; loop++)
    {
        Vdp_LoadSpritePatterns(source, firstPattern, BYTES_PER_TILE);
        Vdp_LoadSpritePatterns(source + 16, firstPattern + 1, BYTES_PER_TILE);
        Vdp_LoadSpritePatterns(source + 8, firstPattern + 2, BYTES_PER_TILE);
        Vdp_LoadSpritePatterns(source + 24, firstPattern + 3, BYTES_PER_TILE);

        source += BYTES_PER_TILE * PATTERNS_PER_16X16_SPRITE;
        firstPattern += PATTERNS_PER_16X16_SPRITE;
    }
}

// Graphics II mode has a pattern and colour table for each third of the screen.
static void loadTilePatternsInAllThirds(const dl_u8* tiles, dl_u16 firstTile, dl_u16 size)
{
    Vdp_LoadTilePatterns(tiles, firstTile, size);
    Vdp_LoadTilePatterns(tiles, firstTile + TILES_PER_SCREEN_THIRD, size);
    Vdp_LoadTilePatterns(tiles, firstTile + (TILES_PER_SCREEN_THIRD * 2), size);
}

static void setTileColorInAllThirds(const dl_u8* tileColors, dl_u16 tileIndex)
{
    Vdp_LoadTileColors(tileColors, tileIndex, BYTES_PER_TILE);
    Vdp_LoadTileColors(tileColors, tileIndex + TILES_PER_SCREEN_THIRD, BYTES_PER_TILE);
    Vdp_LoadTileColors(tileColors, tileIndex + (TILES_PER_SCREEN_THIRD * 2), BYTES_PER_TILE);
}

#define BLUE_ON_TRANSPARENT     0x50
#define WHITE_ON_TRANSPARENT    0xf0
#define TILE_COUNT              256
#define WHITE_TILE_COUNT        10

static const dl_u8 blueTileColors[BYTES_PER_TILE] =
{
    BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT,
    BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT, BLUE_ON_TRANSPARENT
};

static const dl_u8 whiteTileIndexes[WHITE_TILE_COUNT] = { 13, 14, 38, 63, 67, 75, 172, 173, 174, 183 };

// The tiles are blue, apart from the ropes and vines, which are white. Some tiles are part
// rope and part ground, so some rows are white and some blue (the same as the SG-1000 port).
static void setupTileColors(void)
{
    dl_u8 tileRowColors[BYTES_PER_TILE];
    dl_u16 loop;

    for (loop = 0; loop < TILE_COUNT; loop++)
    {
        setTileColorInAllThirds(blueTileColors, loop);
    }

    for (loop = 0; loop < BYTES_PER_TILE; loop++)
    {
        tileRowColors[loop] = WHITE_ON_TRANSPARENT;
    }

    for (loop = 0; loop < WHITE_TILE_COUNT; loop++)
    {
        setTileColorInAllThirds(tileRowColors, whiteTileIndexes[loop]);
    }

    tileRowColors[0] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 139);
    setTileColorInAllThirds(tileRowColors, 158);

    tileRowColors[1] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 133);

    tileRowColors[2] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 34);
    setTileColorInAllThirds(tileRowColors, 135);
    setTileColorInAllThirds(tileRowColors, 136);
    setTileColorInAllThirds(tileRowColors, 137);
    setTileColorInAllThirds(tileRowColors, 138);

    tileRowColors[3] = BLUE_ON_TRANSPARENT;
    tileRowColors[4] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 72);
    setTileColorInAllThirds(tileRowColors, 170);

    tileRowColors[5] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 5);
    setTileColorInAllThirds(tileRowColors, 171);

    tileRowColors[6] = BLUE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 186);
    setTileColorInAllThirds(tileRowColors, 129);
    setTileColorInAllThirds(tileRowColors, 131);
    setTileColorInAllThirds(tileRowColors, 132);

    tileRowColors[7] = BLUE_ON_TRANSPARENT;
    tileRowColors[1] = WHITE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 134);

    tileRowColors[1] = BLUE_ON_TRANSPARENT;
    tileRowColors[5] = WHITE_ON_TRANSPARENT;
    setTileColorInAllThirds(tileRowColors, 128);
}

static void loadSpritePatterns(void)
{
    load16x8SpritePatterns(ball1bpp, BALL_PATTERN, 4);
    load16x8SpritePatterns(bird1bpp, BIRD_PATTERN, 4);
    load16x16SpritePatterns(diamond1bpp, DIAMOND_PATTERN, 1);
    load16x16SpritePatterns(door1bpp, DOOR_PATTERN, 1);
    Vdp_LoadSpritePatterns(drop1bpp, DROP_PATTERN, sizeof(drop1bpp));
    load16x16SpritePatterns(key1bpp, KEY_PATTERN, 1);
    load16x16SpritePatterns(moneyBag1bpp, MONEY_BAG_PATTERN, 1);
    load16x16SpritePatterns(player1bpp, PLAYER_PATTERN, 10);
    load16x16SpritePatterns(playerSplat1bpp, PLAYER_SPLAT_PATTERN, 2);
    load16x8SpritePatterns(playerLives1bpp, PLAYER_LIVES_PATTERN, 20);
    load16x16SpritePatterns(playerRegen1bpp, PLAYER_REGENERATION_PATTERN, 8);
    load16x8SpritePatterns(cursor1bpp, CURSOR_PATTERN, 1);
    load16x8SpritePatterns(playerLivesRegen1bpp, PLAYER_LIVES_REGENERATION_PATTERN, 16);
}

int main(void)
{
    dl_u8 joystickNumber = 0;

    Sound_Silence();

    Vdp_Init();
    Vdp_DisplayOn();
    Vdp_SetBackdropColor(COLOR_BLACK);

    setupTileColors();

    Cartridge_SelectBank(GRAPHICS_BANK);
    loadSpritePatterns();
    loadTilePatternsInAllThirds(tileSet1bpp, 0, sizeof(tileSet1bpp));
    loadTilePatternsInAllThirds(characterFont1bpp, TEXT_FIRST_TILE, sizeof(characterFont1bpp));

    g_regenSpriteIndex = 0;

    drawRoomFunctions[0] = drawChamber;
    drawRoomFunctions[1] = drawChamber;
    drawRoomFunctions[2] = drawChamber;
    drawRoomFunctions[3] = drawChamber;
    drawRoomFunctions[4] = drawChamber;
    drawRoomFunctions[5] = drawChamber;
    drawRoomFunctions[6] = drawChamber;
    drawRoomFunctions[7] = drawChamber;
    drawRoomFunctions[8] = drawChamber;
    drawRoomFunctions[9] = drawChamber;
    drawRoomFunctions[TITLESCREEN_ROOM_INDEX] = drawTitleScreen;
    drawRoomFunctions[TRANSITION_ROOM_INDEX] = drawNothing;
    drawRoomFunctions[WIPE_TRANSITION_ROOM_INDEX] = drawNothing;
    drawRoomFunctions[GET_READY_ROOM_INDEX] = drawGetReadyScreen;

    Game_Init();

    for (;;)
    {
        if (gameData_currentPlayerData != NULL)
        {
            joystickNumber = gameData_currentPlayerData->playerNumber;
        }

        updateControls(joystickNumber);

        Sprites_Begin();

        if (!gameData_paused)
        {
            Game_Update();
        }

        drawRoomFunctions[gameData_currentRoom->roomNumber]();

        Sprites_End();

        Vdp_WaitForVerticalBlank();
        Sprites_CopyToVdp();

        // play this frame's part of the sound effect now, so that its timing is always the same
        Sound_PlayFrame();
    }

    return 0;
}

// Per frame drawing for each kind of room

static dl_u8 tickTock;

static void drawChamber(void)
{
    PlayerData* playerData = gameData_currentPlayerData;
    dl_u8 playerX = (playerData->x >> 8) << 1;
    dl_u8 playerY = (playerData->y >> 8);
    dl_u16 currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];
    dl_u8 pattern;

    switch (playerData->state)
    {
    case PLAYER_STATE_SPLAT:
        pattern = PLAYER_SPLAT_PATTERN + (playerData->splatFrameNumber * PATTERNS_PER_16X16_SPRITE);
        Sprites_Add(playerX, playerY + PLAYER_SPLAT_Y_OFFSET, pattern, COLOR_WHITE);
        break;

    case PLAYER_STATE_REGENERATION:
        if (!gameData_paused)
        {
            g_regenSpriteIndex++;

            if (g_regenSpriteIndex == REGENERATION_FRAME_COUNT)
            {
                g_regenSpriteIndex = 0;
            }
        }

        if (playerData->facingDirection)
        {
            pattern = PLAYER_REGENERATION_PATTERN + (g_regenSpriteIndex << 2);
        }
        else
        {
            pattern = PLAYER_REGENERATION_PATTERN + ((g_regenSpriteIndex + REGENERATION_FRAME_COUNT) << 2);
        }

        Sprites_Add(playerX, playerY - 1, pattern, COLOR_WHITE);
        break;

    default:
        pattern = PLAYER_PATTERN + (playerData->currentSpriteNumber << 2);
        Sprites_Add(playerX, playerY - 1, pattern, COLOR_WHITE);
    }

    drawDoors();

    // Only four sprites show on a line; swapping the order every frame makes the extra
    // ones flicker instead of vanishing.
    tickTock = !tickTock;

    if (tickTock)
    {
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
    }

    drawTileText(gameData_string_timer, TIMER_DRAW_LOCATION);

    drawUIPlayerLives(playerData);
}

static void drawTitleScreen(void)
{
    dl_u8 cursorX = gameData_numPlayers == 1 ? TITLE_SCREEN_ONE_PLAYER_X : TITLE_SCREEN_TWO_PLAYER_X;

    drawDrops();
    Sprites_Add(cursorX, TITLE_SCREEN_CURSOR_Y, CURSOR_PATTERN, COLOR_WHITE);
}

static void drawNothing(void)
{
}

static void drawGetReadyScreen(void)
{
    drawDrops();
}

// Transitions

static void clearSpritesInVerticalBlank(void)
{
    Vdp_WaitForVerticalBlank();
    Sprites_Begin();
    Sprites_End();
    Sprites_CopyToVdp();
}

void transition_init(const Room* targetRoom)
{
    clearSpritesInVerticalBlank();

    Cartridge_SelectBank(roomToBankNumber[gameData_transitionRoomNumber]);

    // draw the target room now; it is revealed at the end of the transition
    targetRoom->draw(gameData_transitionRoomNumber);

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
    const PlayerData* playerData = gameData_currentPlayerData;

    UNUSED(targetRoom);

    clearSpritesInVerticalBlank();

    Cartridge_SelectBank(roomToBankNumber[gameData_transitionRoomNumber]);

    gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
    gameData_transitionCurrentLine = 0;
    gameData_transitionFrameDelay = 0;

    g_transitionDirection = playerData->lastDoor->xLocationInNextRoom < WIPE_DIRECTION_LEFT_LIMIT;
}

void wipe_transition_update(Room* room)
{
    const dl_u8* tileMap;
    dl_u8 currentColumn;
    dl_s8 nextColumnOffset;
    dl_u8 loop;

    UNUSED(room);

    // wait to draw anything until the delay is over
    if (gameData_transitionInitialDelay)
    {
        gameData_transitionInitialDelay--;
        return;
    }

    // only update every other frame, like the original game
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

    currentColumn = g_transitionDirection ? gameData_transitionCurrentLine : (SCREEN_WIDTH_IN_TILES - 1) - gameData_transitionCurrentLine;
    nextColumnOffset = g_transitionDirection ? 1 : -1;

    tileMap = res_backgroundTileMaps[gameData_transitionRoomNumber];

    for (loop = 0; loop < SCREEN_HEIGHT_IN_TILES; loop++)
    {
        Vdp_SetTileAt(currentColumn, loop, tileMap[currentColumn + (loop << 5)]);

        if (currentColumn > 0 && currentColumn < SCREEN_WIDTH_IN_TILES - 2)
        {
            Vdp_SetTileAt(currentColumn + nextColumnOffset, loop, WIPE_LINE_TILE);
        }
    }

    gameData_transitionCurrentLine++;

    // done
    if (gameData_transitionCurrentLine == SCREEN_WIDTH_IN_TILES)
    {
        const Room* transitionRoom = g_rooms[gameData_transitionRoomNumber];
        transitionRoom->draw(gameData_transitionRoomNumber);

        Game_EnterRoom(gameData_transitionRoomNumber);
    }
}
