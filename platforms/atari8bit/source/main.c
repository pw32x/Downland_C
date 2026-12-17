// Downland for the Atari 5200 and the 400/800/XL/XE computers
//
// the main loop waits for ANTIC to finish the screen, draws the sprites in the blank,
// then runs the game for the next frame

#include <stddef.h>

#include "base_types.h"
#include "game_data.h"
#include "game.h"
#include "draw_utils.h"
#include "chambers.h"
#include "rooms/titlescreen.h"
#include "dl_sound.h"
#include "joystick_data.h"
#include "bird.h"
#include "ball.h"
#include "drops_manager.h"
#include "string_utils.h"
#include "resources.h"
#include "sprite_graphics.h"

#include "atari_hardware.h"
#include "banking.h"
#include "memory_map.h"
#include "sprites.h"
#include "sound.h"

// the coco's artifact colours on black
#define COLOR_BLACK                     0x00
#define COLOR_BLUE                      0x86
#define COLOR_ORANGE                    0x38
#define COLOR_WHITE                     0x0F

// build with EXTRA_CFLAGS=-DSHOW_CPU_TIME_COLORS to see how much of the frame
// the drawing (red) and the update (green) take
#ifdef SHOW_CPU_TIME_COLORS
#define SHOW_CPU_TIME(color)            (GTIA_BACKGROUND_COLOR = (color))
#else
#define SHOW_CPU_TIME(color)
#endif
#define COLOR_CPU_TIME_DRAW             0x44
#define COLOR_CPU_TIME_UPDATE           0xC4

// ANTIC counts lines in pairs. 8 overscan + 24 blank + 192 screen lines = 224
#define VERTICAL_COUNT_SCREEN_END       112

// in the linker script
extern dl_u8 screenMemory[SCREEN_SIZE];
extern const dl_u8 displayList[];

// in character_font.c
extern const dl_u8 characterFont[];

// what the clean background holds: a room number, or a get ready screen
#define GET_READY_PLAYER_ONE_SCREEN     NUM_ROOMS_PLUS_TITLESCREN
#define GET_READY_PLAYER_TWO_SCREEN     (NUM_ROOMS_PLUS_TITLESCREN + 1)
#define NO_SCREEN                       0xff
dl_u8 cleanBackgroundScreen = NO_SCREEN;

#define GET_READY_TEXT_LOCATION         0x0b66

// the moving sprites first, then the doors and pickups
#define MOVING_SPRITES_FIRST_ENTRY      0
#define MOVING_SPRITE_CAPACITY          16
#define ROOM_SPRITES_FIRST_ENTRY        (MOVING_SPRITES_FIRST_ENTRY + MOVING_SPRITE_CAPACITY)
#define ROOM_SPRITE_CAPACITY            16

static_assert(ROOM_SPRITES_FIRST_ENTRY + ROOM_SPRITE_CAPACITY <= SPRITE_ENTRY_COUNT, "The sprite lists need more entries");

SpriteList movingSprites = SPRITE_LIST(MOVING_SPRITES_FIRST_ENTRY, MOVING_SPRITE_CAPACITY, TRUE);
SpriteList roomSprites = SPRITE_LIST(ROOM_SPRITES_FIRST_ENTRY, ROOM_SPRITE_CAPACITY, FALSE);

// doors and pickups only change when the room is drawn or a pickup is taken
dl_u8 roomSpritesChanged = TRUE;

// what the lives icons were last drawn with
#define NOTHING_DRAWN                   0xff
dl_u8 livesIconsCount = NOTHING_DRAWN;
dl_u8 livesIconsFrame = NOTHING_DRAWN;

#define REGENERATION_FRAME_COUNT        4
dl_u8 regenerationFrameIndex;
dl_u8 transitionDirection;

// the drawing's own copy. gameData_currentRoom points into the update bank
dl_u8 currentRoomNumber;

void dl_memset(void* destination, dl_u8 value, dl_u16 count)
{
    dl_u8* destinationRunner = (dl_u8*)destination;

    while (count--)
    {
        *destinationRunner = value;
        destinationRunner++;
    }
}

static void copyMemory(dl_u8* destination, const dl_u8* source, dl_u16 count)
{
    while (count--)
    {
        *destination = *source;
        destination++;
        source++;
    }
}

// Screen

static void waitForScreenEnd(void)
{
    while (ANTIC_VERTICAL_COUNT >= VERTICAL_COUNT_SCREEN_END)
    {
    }

    while (ANTIC_VERTICAL_COUNT < VERTICAL_COUNT_SCREEN_END)
    {
    }
}

static void drawScreenText(const dl_u8* text, dl_u16 location)
{
    drawText(text, characterFont, screenMemory, location);
}

#define STRING_END                      0xff

// the timer as it's on screen. usually only the last digit changes
dl_u8 drawnTimerString[TIMER_STRING_SIZE];

static void drawTimer(void)
{
    copyMemory(drawnTimerString, gameData_string_timer, TIMER_STRING_SIZE);
    drawScreenText(drawnTimerString, TIMER_DRAW_LOCATION);
}

#define CHARACTER_ROWS                  7
#define CHARACTER_PIXEL_MASK            0x55

// drawText takes about 11 lines a character. too slow for every frame
static void drawTimerCharacter(dl_u8 character, dl_u8 index)
{
    const dl_u8* characterRows = &characterFont[(dl_u16)character * CHARACTER_ROWS];
    dl_u8* screen = &screenMemory[TIMER_DRAW_LOCATION + index];
    dl_u8 row;

    for (row = 0; row < CHARACTER_ROWS; row++)
    {
        *screen = characterRows[row] & CHARACTER_PIXEL_MASK;
        screen += SCREEN_PITCH;
    }
}

static void drawTimerChanges(void)
{
    dl_u8 index;

    for (index = 0; gameData_string_timer[index] != STRING_END; index++)
    {
        if (gameData_string_timer[index] != drawnTimerString[index])
        {
            drawnTimerString[index] = gameData_string_timer[index];
            drawTimerCharacter(drawnTimerString[index], index);
        }
    }
}

// title and get ready text goes in the clean background. the drops land on it
static void drawCleanBackgroundText(const dl_u8* text, dl_u16 location)
{
    drawText(text, characterFont, gameData_cleanBackground, location);
}

static void drawCleanBackground(dl_u8 roomNumber)
{
    if (cleanBackgroundScreen != roomNumber)
    {
        drawBackground(res_backgroundDrawData[roomNumber], &res_backgroundShapeDrawData, gameData_cleanBackground);
        cleanBackgroundScreen = roomNumber;
    }
}

// the copy wipes out every sprite
static void showCleanBackground(void)
{
    copyMemory(screenMemory, gameData_cleanBackground, SCREEN_SIZE);

    Sprites_Forget(&movingSprites);
    Sprites_Forget(&roomSprites);
    roomSpritesChanged = TRUE;
    livesIconsCount = NOTHING_DRAWN;
}

// before the clean background changes
BANK_ENTRY(BANK_DRAW, eraseAllSprites)
void eraseAllSprites(void)
{
    Sprites_Erase(&movingSprites);
    Sprites_Erase(&roomSprites);
    roomSpritesChanged = TRUE;
    livesIconsCount = NOTHING_DRAWN;
}

// Room drawing

// passes the room number into the room setup bank
static dl_u8 roomToDraw;

BANK_ENTRY(BANK_ROOM_SETUP, setUpCleanBackground)
void setUpCleanBackground(void)
{
    drawCleanBackground(roomToDraw);
}

BANK_ENTRY(BANK_ROOM_SETUP, setUpChamberText)
void setUpChamberText(void)
{
    PlayerData* playerData = gameData_currentPlayerData;

    drawScreenText(playerData->playerNumber == PLAYER_ONE ? res_string_pl1 : res_string_pl2, PLAYERLIVES_TEXT_DRAW_LOCATION);
    drawScreenText(res_string_chamber, CHAMBER_TEXT_DRAW_LOCATION);

    gameData_string_roomNumber[0] = roomToDraw;
    drawScreenText(gameData_string_roomNumber, CHAMBER_NUMBER_TEXT_DRAW_LOCATION);

    convertScoreToString(playerData->score, playerData->scoreString);
    drawScreenText(playerData->scoreString, SCORE_DRAW_LOCATION);
    drawTimer();
}

BANK_ENTRY(BANK_ROOM_SETUP, setUpChamberScreen)
void setUpChamberScreen(void)
{
    drawCleanBackground(roomToDraw);
    showCleanBackground();
    setUpChamberText();
}

void chamber_draw(dl_u8 roomNumber)
{
    roomToDraw = roomNumber;
    BANKED_CALL(BANK_ROOM_SETUP, setUpChamberScreen);
}

BANK_ENTRY(BANK_ROOM_SETUP, setUpGetReadyScreen)
void setUpGetReadyScreen(void)
{
    dl_u8 screen = gameData_currentPlayerData->playerNumber == PLAYER_ONE ? GET_READY_PLAYER_ONE_SCREEN : GET_READY_PLAYER_TWO_SCREEN;

    // title screen background plus the get ready text
    if (cleanBackgroundScreen != screen)
    {
        cleanBackgroundScreen = NO_SCREEN;
        drawCleanBackground(TITLESCREEN_ROOM_INDEX);
        drawCleanBackgroundText(screen == GET_READY_PLAYER_ONE_SCREEN ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo,
                                GET_READY_TEXT_LOCATION);
        cleanBackgroundScreen = screen;
    }

    showCleanBackground();
}

void get_ready_room_draw(dl_u8 roomNumber)
{
    UNUSED(roomNumber);

    BANKED_CALL(BANK_ROOM_SETUP, setUpGetReadyScreen);
}

typedef struct
{
    const dl_u8* text;
    dl_u16 location;
} PlacedText;

// original coco screen locations minus 0x400
static const PlacedText titleScreenText[] =
{
    { res_string_downland, 0x03c9 },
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

#define TITLE_SCREEN_TEXT_COUNT         (sizeof(titleScreenText) / sizeof(titleScreenText[0]))

BANK_ENTRY(BANK_ROOM_SETUP, setUpTitleScreen)
void setUpTitleScreen(void)
{
    const PlacedText* placedText = titleScreenText;
    dl_u8 loop;

    cleanBackgroundScreen = NO_SCREEN;
    drawCleanBackground(roomToDraw);

    for (loop = 0; loop < TITLE_SCREEN_TEXT_COUNT; loop++)
    {
        drawCleanBackgroundText(placedText->text, placedText->location);
        placedText++;
    }

    // the text makes it more than just the room
    cleanBackgroundScreen = NO_SCREEN;

    showCleanBackground();
}

void titleScreen_draw(dl_u8 roomNumber)
{
    roomToDraw = roomNumber;
    BANKED_CALL(BANK_ROOM_SETUP, setUpTitleScreen);
}

// a pickup always adds to the score, so redraw the pickups too
void updateScore(void)
{
    convertScoreToString(gameData_currentPlayerData->score, gameData_currentPlayerData->scoreString);
    drawScreenText(gameData_currentPlayerData->scoreString, SCORE_DRAW_LOCATION);

    roomSpritesChanged = TRUE;
}

// Moving sprites

// Sprites_DrawDrops reads the drops directly
static_assert(NUM_DROPS == SPRITE_DROP_COUNT, "Drop layout");
static_assert(sizeof(Drop) == SPRITE_DROP_SIZE, "Drop layout");
static_assert(offsetof(Drop, wiggleTimer) == SPRITE_DROP_WIGGLE_TIMER_OFFSET, "Drop layout");
static_assert(offsetof(Drop, y) + 1 == SPRITE_DROP_Y_HIGH_OFFSET, "Drop layout");
static_assert(offsetof(Drop, x) == SPRITE_DROP_X_OFFSET, "Drop layout");

#define TOP_HALF_END_ROW                (SCREEN_HEIGHT / 2)
#define ALL_ROWS_END                    0xff

static void drawDrops(void)
{
    Sprites_DrawDrops(&movingSprites, 0, ALL_ROWS_END);
}

static void drawBall(void)
{
    if (ballData_enabled)
    {
        dl_u8 x = GET_HIGH_BYTE(ballData_x);
        dl_u8 frame = (dl_s8)ballData_fallStateCounter < 0;

        Sprites_Draw(&movingSprites,
                     x,
                     GET_HIGH_BYTE(ballData_y),
                     Sprites_ShiftedFrame(ballSprites, frame, x),
                     Sprites_ShiftedWidth(ballShiftWidths, x),
                     SPRITE_BALL_ROWS);
    }
}

static void drawBird(dl_u16 currentTimer)
{
    if (birdData_state && currentTimer == 0)
    {
        dl_u8 x = GET_HIGH_BYTE(birdData_x);

        Sprites_Draw(&movingSprites,
                     x,
                     GET_HIGH_BYTE(birdData_y),
                     Sprites_ShiftedFrame(birdSprites, birdData_animationFrame, x),
                     Sprites_ShiftedWidth(birdShiftWidths, x),
                     SPRITE_BIRD_ROWS);
    }
}

static dl_u8 regenerationFrame(const PlayerData* playerData)
{
    return playerData->facingDirection ? regenerationFrameIndex : regenerationFrameIndex + REGENERATION_FRAME_COUNT;
}

// as in the original
#define SPLAT_Y_OFFSET                  7

// the original hides the rope behind the player's top 12 rows
#define ROPE_X_OFFSET                   3
#define ROPE_HIDDEN_ROWS                12

// 2 bit pixels, 4 to a byte, leftmost in the top bits
#define PIXELS_PER_BYTE_SHIFT           2
#define PIXEL_POSITION_MASK             0x03
#define BITS_PER_PIXEL                  2
#define LEFTMOST_PIXEL_MASK             0xC0

// clears the rope pixels the player leaves unlit. the save buffer still has them,
// so they come back when the player is erased
static void hideRopeBehindPlayer(dl_u8 x, dl_u8 y, const dl_u8* graphics)
{
    dl_u8 ropeX = x + ROPE_X_OFFSET;
    dl_u8 ropeColumn = ropeX >> PIXELS_PER_BYTE_SHIFT;
    dl_u8 ropeMask = LEFTMOST_PIXEL_MASK >> ((ropeX & PIXEL_POSITION_MASK) * BITS_PER_PIXEL);
    dl_u8* screen = &screenMemory[((dl_u16)y * SCREEN_PITCH) + ropeColumn];
    const dl_u8* playerBytes = graphics + (ropeColumn - (x >> PIXELS_PER_BYTE_SHIFT));
    dl_u8 row;

    for (row = 0; row < ROPE_HIDDEN_ROWS; row++)
    {
        *screen &= (dl_u8)~ropeMask | *playerBytes;
        screen += SCREEN_PITCH;
        playerBytes += SPRITE_SHEET_PITCH;
    }
}

static void drawPlayer(PlayerData* playerData)
{
    dl_u8 x = GET_HIGH_BYTE(playerData->x);
    dl_u8 y = GET_HIGH_BYTE(playerData->y);

    switch (playerData->state)
    {
    case PLAYER_STATE_SPLAT:
        Sprites_Draw(&movingSprites,
                     x,
                     y + SPLAT_Y_OFFSET,
                     Sprites_ShiftedFrame(playerSplatSprites, playerData->splatFrameNumber, x),
                     Sprites_ShiftedWidth(playerSplatShiftWidths, x),
                     SPRITE_PLAYER_SPLAT_ROWS);
        break;

    case PLAYER_STATE_REGENERATION:
        if (!gameData_paused)
        {
            regenerationFrameIndex++;
            if (regenerationFrameIndex == REGENERATION_FRAME_COUNT)
            {
                regenerationFrameIndex = 0;
            }
        }

        Sprites_Draw(&movingSprites,
                     x,
                     y,
                     Sprites_ShiftedFrame(playerRegenerationSprites, regenerationFrame(playerData), x),
                     Sprites_ShiftedWidth(playerRegenerationShiftWidths, x),
                     SPRITE_PLAYER_REGENERATION_ROWS);

        // the icon after the lives icons
        Sprites_Draw(&movingSprites,
                     PLAYERLIVES_ICON_X + (playerData->lives * PLAYERLIVES_ICON_SPACING),
                     PLAYERLIVES_ICON_Y,
                     playerRegenerationIconSprites[regenerationFrame(playerData)],
                     SPRITE_PLAYER_REGENERATION_ICON_WIDTH,
                     SPRITE_PLAYER_REGENERATION_ICON_ROWS);
        break;

    default:
    {
        const dl_u8* graphics = Sprites_ShiftedFrame(playerSprites, playerData->currentSpriteNumber, x);

        Sprites_Draw(&movingSprites,
                     x,
                     y,
                     graphics,
                     Sprites_ShiftedWidth(playerShiftWidths, x),
                     SPRITE_PLAYER_ROWS);

        if (playerData->state == PLAYER_STATE_CLIMB)
        {
            hideRopeBehindPlayer(x, y, graphics);
        }
    }
    }
}

// Doors, pickups and lives icons

#define DOOR_NOT_DRAWN_X                0xff

// as in the original
#define DOOR_RIGHT_SIDE_START           40
#define DOOR_RIGHT_SIDE_ADJUSTMENT      7
#define DOOR_LEFT_SIDE_ADJUSTMENT       4

// a bit per pickup the player hasn't taken, first pickup in bit 0
static dl_u8 visiblePickupBits(const Pickup* pickup, dl_u8 playerMask)
{
    dl_u8 bits = 0;
    dl_u8 bit = 1;
    dl_u8 loop;

    for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
    {
        if (pickup->state & playerMask)
        {
            bits |= bit;
        }

        bit <<= 1;
        pickup++;
    }

    return bits;
}

// a bit per door still shut for the player, first door in bit 0
static dl_u8 visibleDoorBits(const DoorInfoData* doorInfoData, dl_u8 playerMask)
{
    const DoorInfo* doorInfo = doorInfoData->doorInfos;
    dl_u8 bits = 0;
    dl_u8 bit = 1;
    dl_u8 loop;

    for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
    {
        if ((gameData_doorStateData[doorInfo->globalDoorIndex] & playerMask) && doorInfo->x != DOOR_NOT_DRAWN_X)
        {
            bits |= bit;
        }

        bit <<= 1;
        doorInfo++;
    }

    return bits;
}

static void drawPickups(const Pickup* pickup, dl_u8 visibleBits)
{
    dl_u8 loop;

    for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
    {
        if (visibleBits & 1)
        {
            Sprites_Draw(&roomSprites,
                         pickup->x,
                         pickup->y,
                         Sprites_ShiftedFrame(pickupSprites, pickup->type, pickup->x),
                         Sprites_ShiftedWidth(pickupShiftWidths, pickup->x),
                         SPRITE_PICKUP_ROWS);
        }

        visibleBits >>= 1;
        pickup++;
    }
}

static void drawDoors(const DoorInfoData* doorInfoData, dl_u8 visibleBits)
{
    const DoorInfo* doorInfo = doorInfoData->doorInfos;
    dl_u8 loop;

    for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
    {
        if (visibleBits & 1)
        {
            dl_u8 x = doorInfo->x;

            if (x > DOOR_RIGHT_SIDE_START)
            {
                x += DOOR_RIGHT_SIDE_ADJUSTMENT;
            }
            else
            {
                x -= DOOR_LEFT_SIDE_ADJUSTMENT;
            }

            Sprites_Draw(&roomSprites,
                         x,
                         doorInfo->y,
                         Sprites_ShiftedFrame(doorSprites, 0, x),
                         Sprites_ShiftedWidth(doorShiftWidths, x),
                         SPRITE_DOOR_ROWS);
        }

        visibleBits >>= 1;
        doorInfo++;
    }
}

static void drawRoomSprites(dl_u8 roomNumber, dl_u8 playerMask)
{
    const Pickup* pickups = gameData_pickups[roomNumber];
    const DoorInfoData* doorInfoData = &res_roomResources[roomNumber].doorInfoData;

    Sprites_Erase(&roomSprites);
    drawDoors(doorInfoData, visibleDoorBits(doorInfoData, playerMask));
    drawPickups(pickups, visiblePickupBits(pickups, playerMask));
}

// the status line is blank, so the icons are just copied in, no sprite list needed
static void drawLivesIconsIfChanged(const PlayerData* playerData)
{
    if (playerData->lives != livesIconsCount || playerData->currentSpriteNumber != livesIconsFrame)
    {
        const dl_u8* graphics = playerIconSprites[playerData->currentSpriteNumber];
        dl_u8 iconsOnScreen = livesIconsCount == NOTHING_DRAWN ? 0 : livesIconsCount;
        dl_u8 index;

        dl_u8 x = PLAYERLIVES_ICON_X;

        for (index = 0; index < playerData->lives; index++)
        {
            Sprites_Copy(x, PLAYERLIVES_ICON_Y, graphics, SPRITE_PLAYER_ICON_WIDTH, SPRITE_PLAYER_ICON_ROWS);
            x += PLAYERLIVES_ICON_SPACING;
        }

        // lives lost since last time
        for (; index < iconsOnScreen; index++)
        {
            Sprites_Restore(x, PLAYERLIVES_ICON_Y, SPRITE_PLAYER_ICON_WIDTH, SPRITE_PLAYER_ICON_ROWS);
            x += PLAYERLIVES_ICON_SPACING;
        }

        livesIconsCount = playerData->lives;
        livesIconsFrame = playerData->currentSpriteNumber;
    }
}

// Each frame's drawing

static void drawChamber(void)
{
    PlayerData* playerData = gameData_currentPlayerData;
    dl_u8 roomNumber = currentRoomNumber;
    dl_u16 currentTimer = playerData->roomTimers[roomNumber];

    if (roomSpritesChanged)
    {
        drawRoomSprites(roomNumber, playerData->playerMask);
        roomSpritesChanged = FALSE;
    }

    drawLivesIconsIfChanged(playerData);

    // the drawing runs into the top of the screen, so draw what can be up there first
    // to keep it from flickering. the player goes first so it hides the rope before
    // the drops are ORed in
    drawPlayer(playerData);
    Sprites_DrawDrops(&movingSprites, 0, TOP_HALF_END_ROW);
    drawBird(currentTimer);
    drawBall();
    Sprites_DrawDrops(&movingSprites, TOP_HALF_END_ROW, ALL_ROWS_END);

    drawTimerChanges();
}

// under "ONE PLAYER" or "TWO PLAYER"
#define CURSOR_ONE_PLAYER_X             16
#define CURSOR_TWO_PLAYER_X             64
#define CURSOR_Y                        123

static void drawTitleScreen(void)
{
    drawDrops();
    Sprites_Draw(&movingSprites,
                 gameData_numPlayers == 1 ? CURSOR_ONE_PLAYER_X : CURSOR_TWO_PLAYER_X,
                 CURSOR_Y,
                 cursorSprites[0],
                 SPRITE_CURSOR_WIDTH,
                 SPRITE_CURSOR_ROWS);
}

static void drawNothing(void)
{
}

typedef void (*DrawFrameFunction)(void);
static const DrawFrameFunction drawFrameFunctions[NUM_ROOMS_AND_ALL] =
{
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawChamber,
    drawTitleScreen,
    drawNothing,        // transition
    drawNothing,        // wipe transition
    drawDrops           // get ready
};

// Transitions

#define INITIAL_TRANSITION_DELAY        30
#define WIPE_COLUMN_COUNT               SCREEN_PITCH
#define WIPE_DIRECTION_LEFT_LIMIT       50

// dotted line down the left pixel of the next column
#define WIPE_BORDER_BYTE                0xC0

void transition_init(const Room* targetRoom)
{
    BANKED_CALL(BANK_DRAW, eraseAllSprites);

    // show the room now, enter it after the delay
    targetRoom->draw(gameData_transitionRoomNumber);

    gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
}

void transition_update(Room* room)
{
    UNUSED(room);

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

    // erase while the clean background still has the old room, then draw the new one into it
    BANKED_CALL(BANK_DRAW, eraseAllSprites);
    roomToDraw = gameData_transitionRoomNumber;
    BANKED_CALL(BANK_ROOM_SETUP, setUpCleanBackground);

    gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
    gameData_transitionCurrentLine = 0;
    gameData_transitionFrameDelay = 0;

    transitionDirection = gameData_currentPlayerData->lastDoor->xLocationInNextRoom < WIPE_DIRECTION_LEFT_LIMIT;
}

// uncovers the new room a byte column at a time, from the side the player comes in
void wipe_transition_update(Room* room)
{
    dl_u8 column;
    dl_u8 borderColumn;
    dl_u8 row;
    dl_u8* destination;
    const dl_u8* source;

    UNUSED(room);

    if (gameData_transitionInitialDelay)
    {
        gameData_transitionInitialDelay--;
        return;
    }

    // a column every other frame, as in the original
    gameData_transitionFrameDelay = !gameData_transitionFrameDelay;
    if (gameData_transitionFrameDelay)
    {
        return;
    }

    if (!gameData_transitionCurrentLine)
    {
        Sound_Play(SOUND_SCREEN_TRANSITION, FALSE);
    }

    column = transitionDirection ? gameData_transitionCurrentLine : (WIPE_COLUMN_COUNT - 1) - gameData_transitionCurrentLine;
    borderColumn = transitionDirection ? column + 1 : column - 1;

    destination = &screenMemory[column];
    source = &gameData_cleanBackground[column];

    for (row = 0; row < SCREEN_HEIGHT; row++)
    {
        *destination = *source;

        if (gameData_transitionCurrentLine < WIPE_COLUMN_COUNT - 1)
        {
            destination[borderColumn - column] = (row & 1) ? 0 : WIPE_BORDER_BYTE;
        }

        destination += SCREEN_PITCH;
        source += SCREEN_PITCH;
    }

    gameData_transitionCurrentLine++;

    if (gameData_transitionCurrentLine == WIPE_COLUMN_COUNT)
    {
        // the wipe already drew the background
        BANKED_CALL(BANK_ROOM_SETUP, setUpChamberText);
        Game_EnterRoom(gameData_transitionRoomNumber);
    }
}

// Controls. each player uses their own controller

#ifdef ATARI5200

// either fire button jumps, the keypad's pause key pauses
#define STICK_CENTER                    114
#define STICK_DEAD_ZONE                 40
#define POTS_PER_CONTROLLER             2
#define KEYPAD_CODE_SHIFT               1
#define KEYPAD_CODE_MASK                0x0F
#define KEYPAD_PAUSE                    8

static void setUpControls(void)
{
    GTIA_CONSOLE = CONSOLE_POT_ENABLE;
    POKEY_SERIAL_CONTROL = SERIAL_CONTROL_KEYBOARD_DEBOUNCE | SERIAL_CONTROL_KEYBOARD_SCAN;
    POKEY_POT_GO = 0;
}

static void updateControls(dl_u8 controllerIndex)
{
    dl_u8 horizontal = POKEY_POT(controllerIndex * POTS_PER_CONTROLLER);
    dl_u8 vertical = POKEY_POT((controllerIndex * POTS_PER_CONTROLLER) + 1);
    dl_u8 serialStatus = POKEY_SERIAL_STATUS;
    dl_u8 leftDown = horizontal < STICK_CENTER - STICK_DEAD_ZONE;
    dl_u8 rightDown = horizontal > STICK_CENTER + STICK_DEAD_ZONE;
    dl_u8 upDown = vertical < STICK_CENTER - STICK_DEAD_ZONE;
    dl_u8 downDown = vertical > STICK_CENTER + STICK_DEAD_ZONE;
    dl_u8 topButtonDown = !(GTIA_TRIGGER(controllerIndex) & TRIGGER_PRESSED_BIT);
    dl_u8 bottomButtonDown = !(serialStatus & SERIAL_STATUS_SHIFT_DOWN_BIT);
    dl_u8 jumpDown = topButtonDown | bottomButtonDown;
    dl_u8 keyDown = !(serialStatus & SERIAL_STATUS_KEY_DOWN_BIT);
    dl_u8 startDown = keyDown && ((POKEY_KEYBOARD_CODE >> KEYPAD_CODE_SHIFT) & KEYPAD_CODE_MASK) == KEYPAD_PAUSE;

    // start the next pot scan, and scan this controller's keypad
    GTIA_CONSOLE = CONSOLE_POT_ENABLE | controllerIndex;
    POKEY_POT_GO = 0;

#else

// fire jumps, START pauses

static void setUpControls(void)
{
    GTIA_CONSOLE = CONSOLE_KEYS_READABLE;
    POKEY_SERIAL_CONTROL = SERIAL_CONTROL_KEYBOARD_DEBOUNCE | SERIAL_CONTROL_KEYBOARD_SCAN;
}

static void updateControls(dl_u8 controllerIndex)
{
    dl_u8 joystickBits = controllerIndex ? PIA_PORT_A >> JOYSTICK_SECOND_PORT_SHIFT : PIA_PORT_A;
    dl_u8 leftDown = !(joystickBits & JOYSTICK_LEFT_BIT);
    dl_u8 rightDown = !(joystickBits & JOYSTICK_RIGHT_BIT);
    dl_u8 upDown = !(joystickBits & JOYSTICK_UP_BIT);
    dl_u8 downDown = !(joystickBits & JOYSTICK_DOWN_BIT);
    dl_u8 jumpDown = !(GTIA_TRIGGER(controllerIndex) & TRIGGER_PRESSED_BIT);
    dl_u8 startDown = !(GTIA_CONSOLE & CONSOLE_START_KEY_BIT);

#endif

    joystickState_leftPressed = (!joystickState_leftDown) & leftDown;
    joystickState_rightPressed = (!joystickState_rightDown) & rightDown;
    joystickState_jumpPressed = (!joystickState_jumpDown) & jumpDown;
    joystickState_startPressed = (!joystickState_startDown) & startDown;

    joystickState_leftDown = leftDown;
    joystickState_rightDown = rightDown;
    joystickState_upDown = upDown;
    joystickState_downDown = downDown;
    joystickState_jumpDown = jumpDown;
    joystickState_startDown = startDown;
}

BANK_ENTRY(BANK_DRAW, drawFrame)
void drawFrame(void)
{
    Sound_Update();
    SHOW_CPU_TIME(COLOR_CPU_TIME_DRAW);
    Sprites_Erase(&movingSprites);
    drawFrameFunctions[currentRoomNumber]();
    SHOW_CPU_TIME(COLOR_BLACK);
}

BANK_ENTRY(BANK_UPDATE, updateFrame)
void updateFrame(void)
{
    // no player before a game starts, so use the first controller
    dl_u8 controllerIndex = gameData_currentPlayerData != NULL ? gameData_currentPlayerData->playerNumber : 0;

    updateControls(controllerIndex);

    if (joystickState_startPressed)
    {
        gameData_paused = !gameData_paused;

        if (gameData_paused)
        {
            Sound_StopAll();
        }
    }

    if (!gameData_paused)
    {
        SHOW_CPU_TIME(COLOR_CPU_TIME_UPDATE);
        Game_Update();
        SHOW_CPU_TIME(COLOR_BLACK);
    }

    currentRoomNumber = gameData_currentRoom->roomNumber;
}

BANK_ENTRY(BANK_UPDATE, startGame)
void startGame(void)
{
    Game_Init();
    currentRoomNumber = gameData_currentRoom->roomNumber;
}

int main(void)
{
    GTIA_BACKGROUND_COLOR = COLOR_BLACK;
    GTIA_PLAYFIELD_COLOR_0 = COLOR_BLUE;
    GTIA_PLAYFIELD_COLOR_1 = COLOR_ORANGE;
    GTIA_PLAYFIELD_COLOR_2 = COLOR_WHITE;

    setUpControls();

    dl_memset(screenMemory, 0, SCREEN_SIZE);

    // turn ANTIC on in the blank so it starts at the top of the display list
    waitForScreenEnd();
    ANTIC_DISPLAY_LIST_LOW = GET_LOW_BYTE((dl_u16)displayList);
    ANTIC_DISPLAY_LIST_HIGH = GET_HIGH_BYTE((dl_u16)displayList);
    ANTIC_DMA_CONTROL = DMA_NARROW_PLAYFIELD | DMA_DISPLAY_LIST;

    Sound_Init();

    BANK_SELECT(BANK_UPDATE);
    startGame();

    for (;;)
    {
        waitForScreenEnd();

        BANK_SELECT(BANK_DRAW);
        drawFrame();

        BANK_SELECT(BANK_UPDATE);
        updateFrame();
    }

    return 0;
}
