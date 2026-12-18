// Downland for the Sord M5. Based on the MSX port's main.c.
//
// The rooms are tile maps (room_map.c): the video chip shows the current one, and the game's
// terrain collisions read it. The tiles and the font come from the Downland rom as it has them,
// and the startup code turns them into the video chip's patterns and colours with tables of the
// CoCo's CRT rule (makeCrtTables). The sprites are the shared 1-bit ones the other ports use.

#include "base_types.h"
#include "game_data.h"
#include "game.h"
#include "chambers.h"
#include "rooms/titlescreen.h"
#include "dl_sound.h"
#include "joystick_data.h"
#include "bird.h"
#include "drops_manager.h"
#include "resources.h"
#include "graphics.h"
#include "packed_sprites.h"
#include "m5_hardware.h"
#include "room_map.h"

// The sprite patterns (each 16 x 16 sprite uses four): each part's first pattern number
#define PATTERNS_PER_SPRITE             4
#define PLAYER_PATTERNS                 0
#define PLAYER_REGENERATION_PATTERNS    (PLAYER_PATTERNS + PLAYER_SPRITE_COUNT * PATTERNS_PER_SPRITE)
#define REGENERATION_FRAME_COUNT        4       // for each direction
#define SPLAT_PATTERNS                  (PLAYER_REGENERATION_PATTERNS + 2 * REGENERATION_FRAME_COUNT * PATTERNS_PER_SPRITE)
#define SPLAT_FRAME_COUNT               2
#define BALL_PATTERNS                   (SPLAT_PATTERNS + SPLAT_FRAME_COUNT * PATTERNS_PER_SPRITE)
#define BIRD_PATTERNS                   (BALL_PATTERNS + BALL_SPRITE_COUNT * PATTERNS_PER_SPRITE)
#define DIAMOND_PATTERNS                (BIRD_PATTERNS + BIRD_SPRITE_COUNT * PATTERNS_PER_SPRITE)
#define MONEY_BAG_PATTERNS              (DIAMOND_PATTERNS + PATTERNS_PER_SPRITE)
#define KEY_PATTERNS                    (MONEY_BAG_PATTERNS + PATTERNS_PER_SPRITE)
#define DOOR_PATTERNS                   (KEY_PATTERNS + PATTERNS_PER_SPRITE)
#define DROP_PATTERNS                   (DOOR_PATTERNS + PATTERNS_PER_SPRITE)
#define LIVES_PATTERNS                  (DROP_PATTERNS + PATTERNS_PER_SPRITE)
#define LIVES_REGENERATION_PATTERNS     ((dl_u8)(LIVES_PATTERNS + PLAYER_SPRITE_COUNT * PATTERNS_PER_SPRITE))
#define CURSOR_PATTERNS                 ((dl_u8)(LIVES_REGENERATION_PATTERNS + 2 * REGENERATION_FRAME_COUNT * PATTERNS_PER_SPRITE))

#define SPLAT_Y_OFFSET                  6
#define SPRITE_Y_OFFSET                 1       // the video chip shows a sprite a line below its y
#define LIVES_ICON_Y_OFFSET             3

// the title screen's cursor: one row of 8 pixels
#define CURSOR_ROW                      0xFF
// the CoCo byte whose pattern is the wipe's border: a line down the right of the tile
#define WIPE_BORDER_BYTE                0x01
#define BLANK_BYTE                      0x00

// the game draws text bytes with the CRT effect mask (draw_utils.c)
#define TEXT_MASK                       0x55
#define TEXT_END                        0xFF
#define TEXT_LOCATION_COLUMN_MASK       0x1F
#define TEXT_LOCATION_ROW_SHIFT         8       // a framebuffer location >> 8 is its tile row
#define LONGEST_TEXT                    32

// the CRT tables: for each CoCo byte, its pattern and its colour on the video chip. They're made
// at startup in the room map's buffer, which is free until the first room is shown.
#define CRT_TABLE_SIZE                  256
#define crtPatterns                     (roomMap)
#define crtColours                      (roomMap + CRT_TABLE_SIZE)
#define PAIRS_PER_BYTE                  4
#define BITS_PER_PAIR                   2
#define PAIR_SHIFT                      6       // a byte's top pair, shifted down
#define LEFT_BIT_OF_TOP_PAIR            0x80
#define PAIR_BLACK                      0x0
#define PAIR_BLUE                       0x1     // the right pixel bit
#define PAIR_ORANGE                     0x2     // the left pixel bit
#define PAIR_WHITE                      0x3
#define PATTERN_RIGHT_PIXEL             0x1
#define PATTERN_LEFT_PIXEL              0x2
#define PATTERN_BOTH_PIXELS             0x3
#define FOREGROUND_COLOUR_SHIFT         4       // a colour byte has the lit pixels' colour on top

#define INITIAL_TRANSITION_DELAY        30
#define WIPE_LAST_COLUMN                31
#define WIPE_BORDER_FIRST_COLUMN        1
#define WIPE_BORDER_LAST_COLUMN         29
#define SCREEN_HEIGHT_IN_TILES          24
#define TITLE_CURSOR_PLAYER_ONE_X       32
#define TITLE_CURSOR_PLAYER_TWO_X       128
#define TITLE_CURSOR_Y                  122
#define GET_READY_TEXT_LOCATION         0x0b66
#define DOOR_X_MIDDLE                   80
#define DOOR_RIGHT_SIDE_X_OFFSET        14
#define DOOR_LEFT_SIDE_X_OFFSET         (-8)

typedef void (*DrawRoomFunction)(void);

static DrawRoomFunction drawRoomFunctions[NUM_ROOMS_AND_ALL];
static dl_u8 regenerationFrame;
static dl_u8 wipeGoesRight;
static dl_u8 drawOrderFlip;

static void drawChamber(void);
static void drawTitleScreen(void);
static void drawTransition(void);
static void drawWipeTransition(void);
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

// --- loading the graphics ---------------------------------------------------------------------

// the video chip's colour byte for each CoCo colour: the lit pixels' colour, on transparent
static const dl_u8 pairColours[] =
{
    0x00,
    (dl_u8)(COLOUR_LIGHT_BLUE << FOREGROUND_COLOUR_SHIFT),
    (dl_u8)(COLOUR_LIGHT_RED << FOREGROUND_COLOUR_SHIFT),
    (dl_u8)(COLOUR_WHITE << FOREGROUND_COLOUR_SHIFT)
};

// Makes the CRT tables (crtPatterns and crtColours), the CoCo's CRT rule applied to one byte, as
// tools/make_m5_data.py checks it. Each pair of bits lights both its pixels in its colour, except
// that a blue pair before a pair whose left bit is set lights only its right pixel, white, and an
// orange pair after a pair whose right bit is set lights only its left pixel, white. The byte's
// colour is the one most of its lit pixels have.
static void makeCrtTables(void)
{
    dl_u8 pixelCounts[PAIR_WHITE + 1];
    dl_u8 value = 0;
    dl_u8 remaining;
    dl_u8 pair;
    dl_u8 previousPair;
    dl_u8 pattern;
    dl_u8 commonest;
    dl_u8 pairLoop;

    do
    {
        remaining = value;
        previousPair = PAIR_BLACK;
        pattern = 0;
        pixelCounts[PAIR_BLUE] = 0;
        pixelCounts[PAIR_ORANGE] = 0;
        pixelCounts[PAIR_WHITE] = 0;

        for (pairLoop = 0; pairLoop < PAIRS_PER_BYTE; pairLoop++)
        {
            pair = remaining >> PAIR_SHIFT;
            remaining <<= BITS_PER_PAIR;
            pattern <<= BITS_PER_PAIR;

            if (pair == PAIR_BLUE && (remaining & LEFT_BIT_OF_TOP_PAIR))
            {
                pattern |= PATTERN_RIGHT_PIXEL;
                pixelCounts[PAIR_WHITE]++;
            }
            else if (pair == PAIR_ORANGE && (previousPair & PAIR_BLUE))
            {
                pattern |= PATTERN_LEFT_PIXEL;
                pixelCounts[PAIR_WHITE]++;
            }
            else if (pair != PAIR_BLACK)
            {
                pattern |= PATTERN_BOTH_PIXELS;
                pixelCounts[pair] += 2;
            }

            previousPair = pair;
        }

        // a byte with no lit pixels is blue too, which doesn't show
        commonest = PAIR_BLUE;
        if (pixelCounts[PAIR_WHITE] > pixelCounts[commonest])
        {
            commonest = PAIR_WHITE;
        }
        if (pixelCounts[PAIR_ORANGE] > pixelCounts[commonest])
        {
            commonest = PAIR_ORANGE;
        }

        crtPatterns[value] = pattern;
        crtColours[value] = pairColours[commonest];
        value++;
    }
    while (value);
}

// Writes CoCo bytes to the video chip through one of the CRT tables (crtPatterns or crtColours),
// at the address already set.
static void writeConverted(const dl_u8* cocoBytes, dl_u16 count, const dl_u8* conversionTable)
{
    while (count)
    {
        video_writeByte(conversionTable[*cocoBytes]);
        cocoBytes++;
        count--;
    }
}

static void writeConvertedRepeat(dl_u8 cocoByte, dl_u8 count, const dl_u8* conversionTable)
{
    while (count)
    {
        video_writeByte(conversionTable[cocoByte]);
        count--;
    }
}

// Writes one third of the pattern or colour table: the background's tiles, the font, then the
// wipe's border.
static void writeTileThird(dl_u16 address, const dl_u8* conversionTable)
{
    const dl_u8* fontRunner = characterFont;
    dl_u8 characterLoop;
    dl_u8 rowLoop;

    video_setWriteAddress(address);
    writeConverted(backgroundTiles, BACKGROUND_TILE_COUNT * TILE_HEIGHT, conversionTable);

    // the font's characters are 7 rows; the tile's last row is blank
    for (characterLoop = 0; characterLoop < FONT_CHARACTER_COUNT; characterLoop++)
    {
        for (rowLoop = 0; rowLoop < FONT_CHARACTER_HEIGHT; rowLoop++)
        {
            video_writeByte(conversionTable[*fontRunner & TEXT_MASK]);
            fontRunner++;
        }
        video_writeByte(conversionTable[BLANK_BYTE]);
    }

    writeConvertedRepeat(WIPE_BORDER_BYTE, TILE_HEIGHT, conversionTable);
}

static void loadTiles(void)
{
    dl_u8 thirdLoop;

    // the same tiles in each third of the screen
    for (thirdLoop = 0; thirdLoop < TABLE_THIRD_COUNT; thirdLoop++)
    {
        writeTileThird(PATTERN_TABLE_ADDRESS + thirdLoop * TABLE_THIRD_SIZE, crtPatterns);
        writeTileThird(COLOUR_TABLE_ADDRESS + thirdLoop * TABLE_THIRD_SIZE, crtColours);
    }
}

// the shared sprite sheets, unpacked into backgroundTiles at startup. they're rows of 8 x 8
// tiles, a left tile then a right tile. a sprite is one row of tiles (the bottom half stays
// blank) or two.
typedef struct
{
    const dl_u8* tiles;
    dl_u8 spriteCount;
    dl_u8 tileRowsPerSprite;
    dl_u8 firstPattern;
} SpriteSheet;

#define SHORT_SPRITE        1 // 8 pixels high
#define TALL_SPRITE         2 // 16 pixels high
#define RIGHT_HALF_PATTERN  2 // a sprite's patterns are its left half, top to bottom, then its right half

static const SpriteSheet spriteSheets[] =
{
    { backgroundTiles + PLAYER_SHEET_OFFSET, PLAYER_SPRITE_COUNT, TALL_SPRITE, PLAYER_PATTERNS },
    { backgroundTiles + PLAYER_REGEN_SHEET_OFFSET, 2 * REGENERATION_FRAME_COUNT, TALL_SPRITE, PLAYER_REGENERATION_PATTERNS },
    { backgroundTiles + PLAYER_SPLAT_SHEET_OFFSET, SPLAT_FRAME_COUNT, TALL_SPRITE, SPLAT_PATTERNS },
    { backgroundTiles + BALL_SHEET_OFFSET, BALL_SPRITE_COUNT, SHORT_SPRITE, BALL_PATTERNS },
    { backgroundTiles + BIRD_SHEET_OFFSET, BIRD_SPRITE_COUNT, SHORT_SPRITE, BIRD_PATTERNS },
    { backgroundTiles + DIAMOND_SHEET_OFFSET, 1, TALL_SPRITE, DIAMOND_PATTERNS },
    { backgroundTiles + MONEY_BAG_SHEET_OFFSET, 1, TALL_SPRITE, MONEY_BAG_PATTERNS },
    { backgroundTiles + KEY_SHEET_OFFSET, 1, TALL_SPRITE, KEY_PATTERNS },
    { backgroundTiles + DOOR_SHEET_OFFSET, 1, TALL_SPRITE, DOOR_PATTERNS },
    { backgroundTiles + PLAYER_LIVES_SHEET_OFFSET, PLAYER_SPRITE_COUNT, SHORT_SPRITE, LIVES_PATTERNS },
    { backgroundTiles + PLAYER_LIVES_REGEN_SHEET_OFFSET, 2 * REGENERATION_FRAME_COUNT, SHORT_SPRITE, LIVES_REGENERATION_PATTERNS },
};

static void loadSprites(void)
{
    const SpriteSheet* sheetRunner = spriteSheets;
    const dl_u8* tiles;
    dl_u16 address;
    dl_u8 sheetLoop;
    dl_u8 spriteLoop;
    dl_u8 rowLoop;

    for (sheetLoop = 0; sheetLoop < sizeof(spriteSheets) / sizeof(spriteSheets[0]); sheetLoop++)
    {
        tiles = sheetRunner->tiles;
        address = SPRITE_PATTERN_TABLE_ADDRESS + (dl_u16)sheetRunner->firstPattern * SPRITE_PATTERN_BYTES;

        for (spriteLoop = 0; spriteLoop < sheetRunner->spriteCount; spriteLoop++)
        {
            for (rowLoop = 0; rowLoop < sheetRunner->tileRowsPerSprite; rowLoop++)
            {
                video_copy(tiles, address + rowLoop * SPRITE_PATTERN_BYTES, SPRITE_PATTERN_BYTES);
                video_copy(tiles + SPRITE_PATTERN_BYTES, address + (rowLoop + RIGHT_HALF_PATTERN) * SPRITE_PATTERN_BYTES, SPRITE_PATTERN_BYTES);
                tiles += 2 * SPRITE_PATTERN_BYTES;
            }
            address += PATTERNS_PER_SPRITE * SPRITE_PATTERN_BYTES;
        }

        sheetRunner++;
    }

    video_copy(drop1bpp, SPRITE_PATTERN_TABLE_ADDRESS + DROP_PATTERNS * SPRITE_PATTERN_BYTES, sizeof(drop1bpp));
    video_fill(SPRITE_PATTERN_TABLE_ADDRESS + (dl_u16)CURSOR_PATTERNS * SPRITE_PATTERN_BYTES, CURSOR_ROW, 1);
}

// --- drawing the rooms ------------------------------------------------------------------------

// Shows text with the font's tiles. The location is a framebuffer location: its row is the tile
// row the text goes on.
static void drawTileText(const dl_u8* text, dl_u16 framebufferLocation)
{
    dl_u8 tiles[LONGEST_TEXT];
    dl_u8 length = 0;

    while (*text != TEXT_END)
    {
        tiles[length] = *text + FONT_FIRST_TILE;
        length++;
        text++;
    }

    video_copy(tiles,
               NAME_TABLE_ADDRESS + ((framebufferLocation >> TEXT_LOCATION_ROW_SHIFT) * SCREEN_WIDTH_IN_TILES) + (framebufferLocation & TEXT_LOCATION_COLUMN_MASK),
               length);
}

static void showRoomMap(dl_u8 mapIndex)
{
    roomMap_unpack(mapIndex);
    video_copy(roomMap, NAME_TABLE_ADDRESS, ROOM_MAP_SIZE);
}

void chamber_draw(dl_u8 roomNumber)
{
    showRoomMap(roomNumber);
    roomMap_setText(NULL, 0);

    if (!gameData_currentPlayer.playerNumber)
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

    convertScoreToString(gameData_currentPlayer.score, gameData_currentPlayer.scoreString);
    drawTileText(gameData_currentPlayer.scoreString, SCORE_DRAW_LOCATION);

    drawTileText(gameData_string_timer, TIMER_DRAW_LOCATION);
}

void get_ready_room_draw(dl_u8 roomNumber)
{
    const dl_u8* getReadyString;

    UNUSED(roomNumber);

    showRoomMap(TITLE_SCREEN_MAP_INDEX);
    roomMap_setText(getReadyScreenText, GET_READY_SCREEN_TEXT_COUNT);

    getReadyString = gameData_currentPlayer.playerNumber == PLAYER_ONE ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo;
    drawTileText(getReadyString, GET_READY_TEXT_LOCATION);
}

// text on a screen, at a framebuffer location (the original's CoCo location less $0400)
typedef struct
{
    const dl_u8* text;
    dl_u16 location;
} ScreenText;

// the title screen's text, a little lower than the original in places, to sit on the tile rows
static const ScreenText titleScreenTexts[] =
{
    { res_string_downland, 0x03c9 + 64 },
    { res_string_writtenBy, 0x050a },
    { res_string_michaelAichlmayer, 0x0647 },
    { res_string_copyright1983, 0x0789 },
    { res_string_spectralAssociates, 0x08c6 },
    { res_string_licensedTo, 0x0a0a },
    { res_string_tandyCorporation, 0x0b47 },
    { res_string_allRightsReserved, 0x0c86 },
    { res_string_onePlayer, 0x0f05 },
    { res_string_twoPlayer, 0x0f11 },
    { res_string_highScore, 0x118b },
    { res_string_playerOne, 0x1406 },
    { res_string_playerTwo, 0x1546 },
    { gameData_playerData[PLAYER_ONE].scoreString, TITLESCREEN_PLAYERONE_SCORE_LOCATION },
    { gameData_playerData[PLAYER_TWO].scoreString, TITLESCREEN_PLAYERTWO_SCORE_LOCATION },
    { gameData_string_highScore, TITLESCREEN_HIGHSCORE_LOCATION },
};

void titleScreen_draw(dl_u8 roomNumber)
{
    const ScreenText* textRunner = titleScreenTexts;
    dl_u8 loop;

    UNUSED(roomNumber);

    showRoomMap(TITLE_SCREEN_MAP_INDEX);
    roomMap_setText(titleScreenText, TITLE_SCREEN_TEXT_COUNT);

    for (loop = 0; loop < sizeof(titleScreenTexts) / sizeof(titleScreenTexts[0]); loop++)
    {
        drawTileText(textRunner->text, textRunner->location);
        textRunner++;
    }
}

void updateScore(void)
{
    convertScoreToString(gameData_currentPlayer.score, gameData_currentPlayer.scoreString);
    drawTileText(gameData_currentPlayer.scoreString, SCORE_DRAW_LOCATION);
}

// --- the sprites ------------------------------------------------------------------------------

void Ball_Draw(void)
{
    if (ballData_enabled)
    {
        sprites_add((ballData_x >> 8) << 1,
                    (ballData_y >> 8) - SPRITE_Y_OFFSET,
                    BALL_PATTERNS + (((dl_s8)ballData_fallStateCounter < 0) * PATTERNS_PER_SPRITE),
                    COLOUR_LIGHT_BLUE);
    }
}

void Bird_Draw(dl_u16 currentTimer)
{
    if (birdData_state && currentTimer == 0)
    {
        sprites_add((birdData_x >> 8) << 1,
                    (birdData_y >> 8) - SPRITE_Y_OFFSET,
                    BIRD_PATTERNS + (birdData_animationFrame * PATTERNS_PER_SPRITE),
                    COLOUR_WHITE);
    }
}

static void drawDrops(void)
{
    const Drop* dropRunner = dropData_drops;
    dl_u8 counter = NUM_DROPS;

    while (counter--)
    {
        if ((dl_s8)dropRunner->wiggleTimer < 0 || // wiggling
            dropRunner->wiggleTimer > 1)          // falling
        {
            sprites_add(dropRunner->x << 1, (dropRunner->y >> 8) - SPRITE_Y_OFFSET, DROP_PATTERNS, COLOUR_WHITE);
        }

        dropRunner++;
    }
}

static const dl_u8 pickupPatterns[] = { DIAMOND_PATTERNS, MONEY_BAG_PATTERNS, KEY_PATTERNS };
static const dl_u8 pickupColours[] = { COLOUR_LIGHT_RED, COLOUR_LIGHT_GREEN, COLOUR_CYAN };

static void drawPickups(void)
{
    const Pickup* pickupRunner = &gameData_pickups[gameData_currentRoom->roomNumber][0];
    dl_u8 playerMask = gameData_currentPlayer.playerMask;
    dl_u8 loop;

    for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
    {
        if (pickupRunner->state & playerMask)
        {
            sprites_add(pickupRunner->x << 1,
                        pickupRunner->y - SPRITE_Y_OFFSET,
                        pickupPatterns[pickupRunner->type],
                        pickupColours[pickupRunner->type]);
        }

        pickupRunner++;
    }
}

static void drawDoors(void)
{
    const DoorInfoData* doorInfoData = &res_roomResources[gameData_currentRoom->roomNumber].doorInfoData;
    const DoorInfo* doorInfoRunner = doorInfoData->doorInfos;
    dl_u8 playerMask = gameData_currentPlayer.playerMask;
    dl_u8 xPosition;
    dl_u8 loop;

    for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
    {
        if ((gameData_doorStateData[doorInfoRunner->globalDoorIndex] & playerMask) &&
            doorInfoRunner->x != 0xff)
        {
            xPosition = (dl_u8)(doorInfoRunner->x << 1);

            // adjust the door position, as per the original game.
            xPosition += (xPosition > DOOR_X_MIDDLE ? DOOR_RIGHT_SIDE_X_OFFSET : DOOR_LEFT_SIDE_X_OFFSET);

            sprites_add(xPosition, doorInfoRunner->y - SPRITE_Y_OFFSET, DOOR_PATTERNS, COLOUR_MEDIUM_RED);
        }

        doorInfoRunner++;
    }
}

static dl_u8 regenerationPattern(dl_u8 firstPattern, dl_u8 facingDirection)
{
    dl_u8 frame = regenerationFrame;

    if (!facingDirection)
    {
        frame += REGENERATION_FRAME_COUNT;
    }
    return firstPattern + frame * PATTERNS_PER_SPRITE;
}

static void drawPlayerLives(void)
{
    dl_u8 x = PLAYERLIVES_ICON_X << 1;
    dl_u8 y = (dl_u8)(PLAYERLIVES_ICON_Y - LIVES_ICON_Y_OFFSET);   // wraps round to the top line
    dl_u8 pattern = LIVES_PATTERNS + gameData_currentPlayer.currentSpriteNumber * PATTERNS_PER_SPRITE;
    dl_u8 count = gameData_currentPlayer.lives;

    while (count--)
    {
        sprites_add(x, y, pattern, COLOUR_WHITE);
        x += (PLAYERLIVES_ICON_SPACING << 1);
    }

    if (gameData_currentPlayer.state == PLAYER_STATE_REGENERATION)
    {
        sprites_add(x, y, regenerationPattern(LIVES_REGENERATION_PATTERNS, gameData_currentPlayer.facingDirection), COLOUR_WHITE);
    }
}

static void drawChamber(void)
{
    dl_u8 playerX = (gameData_currentPlayer.x >> 8) << 1;
    dl_u8 playerY = (gameData_currentPlayer.y >> 8);
    dl_u16 currentTimer = gameData_currentPlayer.roomTimers[gameData_currentPlayer.currentRoom->roomNumber];

    switch (gameData_currentPlayer.state)
    {
    case PLAYER_STATE_SPLAT:
        sprites_add(playerX, playerY + SPLAT_Y_OFFSET, SPLAT_PATTERNS + gameData_currentPlayer.splatFrameNumber * PATTERNS_PER_SPRITE, COLOUR_WHITE);
        break;

    case PLAYER_STATE_REGENERATION:
        if (!gameData_paused)
        {
            regenerationFrame++;
            if (regenerationFrame == REGENERATION_FRAME_COUNT)
            {
                regenerationFrame = 0;
            }
        }

        sprites_add(playerX, playerY - SPRITE_Y_OFFSET, regenerationPattern(PLAYER_REGENERATION_PATTERNS, gameData_currentPlayer.facingDirection), COLOUR_WHITE);
        break;

    default:
        sprites_add(playerX, playerY - SPRITE_Y_OFFSET, PLAYER_PATTERNS + gameData_currentPlayer.currentSpriteNumber * PATTERNS_PER_SPRITE, COLOUR_WHITE);
    }

    drawDoors();

    // the video chip shows only four sprites on a line: changing the order every frame makes
    // the ones left out flicker instead of vanishing
    drawOrderFlip = !drawOrderFlip;

    if (drawOrderFlip)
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
    drawTileText(gameData_currentPlayer.scoreString, SCORE_DRAW_LOCATION);

    drawPlayerLives();
}

static void drawTitleScreen(void)
{
    drawDrops();

    sprites_add(gameData_numPlayers == 1 ? TITLE_CURSOR_PLAYER_ONE_X : (dl_u8)TITLE_CURSOR_PLAYER_TWO_X, TITLE_CURSOR_Y, CURSOR_PATTERNS, COLOUR_WHITE);
}

static void drawTransition(void)
{
}

static void drawWipeTransition(void)
{
}

static void drawGetReadyScreen(void)
{
    drawDrops();
}

// --- the transitions --------------------------------------------------------------------------

static void clearSprites(void)
{
    frame_wait();
    sprites_begin();
    sprites_end();
    sprites_copyToVideo();
}

void transition_init(const Room* targetRoom)
{
    clearSprites();

    // show the target room; the game enters it after the delay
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
    UNUSED(targetRoom);

    clearSprites();

    // the wipe shows the target room's map a column at a time
    roomMap_unpack(gameData_transitionRoomNumber);

    gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
    gameData_transitionCurrentLine = 0;
    gameData_transitionFrameDelay = 0;

    wipeGoesRight = gameData_currentPlayer.lastDoor->xLocationInNextRoom < 50;
}

void wipe_transition_update(Room* room)
{
    dl_u8 currentColumn;
    dl_u8 borderColumn;
    dl_u16 rowAddress;
    const dl_u8* mapRunner;
    dl_u8 rowLoop;
    const Room* transitionRoom;

    UNUSED(room);

    // wait to draw anything until the delay is over
    if (gameData_transitionInitialDelay)
    {
        gameData_transitionInitialDelay--;
        return;
    }

    // only update every other frame to simulate the original game.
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

    // the border goes just ahead of the column the wipe shows
    if (wipeGoesRight)
    {
        currentColumn = gameData_transitionCurrentLine;
        borderColumn = currentColumn + 1;
    }
    else
    {
        currentColumn = WIPE_LAST_COLUMN - gameData_transitionCurrentLine;
        borderColumn = currentColumn - 1;
    }

    rowAddress = NAME_TABLE_ADDRESS;
    mapRunner = roomMap + currentColumn;

    for (rowLoop = 0; rowLoop < SCREEN_HEIGHT_IN_TILES; rowLoop++)
    {
        video_setWriteAddress(rowAddress + currentColumn);
        video_writeByte(*mapRunner);

        if (currentColumn >= WIPE_BORDER_FIRST_COLUMN && currentColumn <= WIPE_BORDER_LAST_COLUMN)
        {
            video_setWriteAddress(rowAddress + borderColumn);
            video_writeByte((dl_u8)WIPE_BORDER_TILE);
        }

        rowAddress += SCREEN_WIDTH_IN_TILES;
        mapRunner += SCREEN_WIDTH_IN_TILES;
    }

    gameData_transitionCurrentLine++;

    // we're done
    if (gameData_transitionCurrentLine == WIPE_LAST_COLUMN + 1)
    {
        transitionRoom = g_rooms[gameData_transitionRoomNumber];
        transitionRoom->draw(gameData_transitionRoomNumber);

        Game_EnterRoom(gameData_transitionRoomNumber);
    }
}

// --- the controls -----------------------------------------------------------------------------

// the controls of the last frame, to tell which have just been pressed
static dl_u8 previousControls;

// The game's joystick flags (0 or 1) from a player's controls.
static void updateControls(dl_u8 controllerIndex)
{
    dl_u8 controls = controllerIndex ? controls_playerTwo : controls_playerOne;
    dl_u8 pressed = controls & ~previousControls;

    previousControls = controls;

    joystickState_leftPressed = (pressed >> CONTROL_LEFT_BIT) & 1;
    joystickState_rightPressed = (pressed >> CONTROL_RIGHT_BIT) & 1;
    joystickState_jumpPressed = (pressed >> CONTROL_JUMP_BIT) & 1;

    joystickState_leftDown = (controls >> CONTROL_LEFT_BIT) & 1;
    joystickState_rightDown = (controls >> CONTROL_RIGHT_BIT) & 1;
    joystickState_upDown = (controls >> CONTROL_UP_BIT) & 1;
    joystickState_downDown = (controls >> CONTROL_DOWN_BIT) & 1;
    joystickState_jumpDown = (controls >> CONTROL_JUMP_BIT) & 1;
}

// --- the main loop ----------------------------------------------------------------------------

void main(void)
{
    dl_u8 controllerIndex = 0;
    dl_u8 roomLoop;

    video_initialise();
    video_fill(0, 0, VIDEO_MEMORY_SIZE);
    roomMap_unpackSpriteSheets();
    loadSprites();
    roomMap_unpackTiles();
    makeCrtTables();
    loadTiles();
    video_turnDisplayOn();

    for (roomLoop = 0; roomLoop < NUM_ROOMS; roomLoop++)
    {
        drawRoomFunctions[roomLoop] = drawChamber;
    }
    drawRoomFunctions[TITLESCREEN_ROOM_INDEX] = drawTitleScreen;
    drawRoomFunctions[TRANSITION_ROOM_INDEX] = drawTransition;
    drawRoomFunctions[WIPE_TRANSITION_ROOM_INDEX] = drawWipeTransition;
    drawRoomFunctions[GET_READY_ROOM_INDEX] = drawGetReadyScreen;

    Game_Init();

    for (;;)
    {
        if (gameData_currentPlayerData != NULL)
        {
            controllerIndex = gameData_currentPlayerData->playerNumber;
        }

        updateControls(controllerIndex);

        sprites_begin();

        if (!gameData_paused)
        {
            Game_Update();
        }

        drawRoomFunctions[gameData_currentRoom->roomNumber]();

        sprites_end();
        frame_wait();
        sprites_copyToVideo();
    }
}
