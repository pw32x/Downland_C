// Downland for the Atari 7800, in MARIA's 320C mode.
//
// 320C has one pixel for each CoCo pixel. The game's x positions, 0 to 127, are two pixels each.
//
// The 192 lines are 24 zones of 8 lines. A zone's display list has, in order:
//   - the background's character entries, copied in when the room changes
//   - the static sprites, like doors and pickups
//   - the moving sprites, added every frame while MARIA is below the visible zones
//
// The fixed text is part of the background's characters. A chamber's score and timer are
// characters in RAM. The title screen's scores aren't on whole zones, so they're sprites.

#include "base_types.h"
#include "game_data.h"
#include "game.h"
#include "room_backgrounds.h"
#include "chambers.h"
#include "rooms/titlescreen.h"
#include "dl_sound.h"
#include "joystick_data.h"
#include "bird.h"
#include "ball.h"
#include "drops_manager.h"
#include "string_utils.h"
#include "resources.h"
#include "graphics.h"
#include "atari7800_hardware.h"
#include "display_list_layout.h"
#include "collision.h"

#define CHARACTERS_PER_ZONE             64

// text locations are CoCo screen offsets: 32 bytes a line, four game pixels each
#define TEXT_END                        0xff
#define TEXT_LOCATION_COLUMN_MASK       (FRAMEBUFFER_PITCH - 1)
#define TEXT_LOCATION_LINE_SHIFT        5
#define TEXT_CHARACTER_WIDTH            4
#define HORIZONTAL_UNITS_PER_CHARACTER  2

// a column's horizontal position, for a display list entry
#define COLUMN_POSITION(column)         (HORIZONTAL_OFFSET + ((column) * HORIZONTAL_UNITS_PER_CHARACTER))

// blank zones, to cover all the lines MARIA shows: 25 lines above (16 + 9), and plenty below
#define TOP_BLANK_ZONE_COUNT            2
#define BOTTOM_BLANK_ZONE_COUNT         3
#define MAXIMUM_ZONE_HEIGHT             16
#define FIRST_TOP_BLANK_ZONE_HEIGHT     16
#define SECOND_TOP_BLANK_ZONE_HEIGHT    9
#define ZONE_COUNT                      (TOP_BLANK_ZONE_COUNT + VISIBLE_ZONE_COUNT + BOTTOM_BLANK_ZONE_COUNT)
#define DLL_ENTRY_SIZE                  3

// $4000 to $7FFF is for the code that runs every frame. Screen change code goes at $F000
#define SCREEN_CHANGE_CODE(name)        __attribute__((section(".text_tail." name)))

// CoCo artifact colours on black
#define COLOR_BLACK                     0x00
#define COLOR_BLUE                      0x86
#define COLOR_ORANGE                    0x38
#define COLOR_WHITE                     0x0F

// -DSHOW_CPU_TIME_COLORS colours the background to show how long things take:
// red for the update, green for rebuilding the sprites
#ifdef SHOW_CPU_TIME_COLORS
#define SHOW_CPU_TIME(color)            (MARIA_BACKGROUND_COLOR = (color))
#else
#define SHOW_CPU_TIME(color)
#endif
#define COLOR_CPU_TIME_UPDATE           0x44
#define COLOR_CPU_TIME_DRAW             0xC4

// -DMEASURE_FRAME_TIME times each pass of the main loop, for a test script to read from RAM.
// The times are in ticks of 64 cycles, 255 at most, for the last 64 passes.
// Drawing has about 125 ticks before MARIA reaches the first visible zone.
//
// To time parts of the update too, build with EXTRA_LDFLAGS="-Wl,--wrap=DropsManager_Update
// -Wl,--wrap=Player_Update -Wl,--wrap=Ball_Update -Wl,--wrap=Bird_Update
// -Wl,--wrap=Player_PerformCollisions"
#ifdef MEASURE_FRAME_TIME
#include "player.h"
#define MEASURE_TIMER_START             0xff
#define MEASURE_HISTORY_SIZE            64
#define MEASURE_HISTORY_MASK            (MEASURE_HISTORY_SIZE - 1)
// volatile, because only the script reads them
volatile dl_u8 measureUpdateTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureWaitTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureDrawTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureFramesPassed[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureDropsTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measurePlayerTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureBallTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureBirdTicks[MEASURE_HISTORY_SIZE];
volatile dl_u8 measureCollisionTicks[MEASURE_HISTORY_SIZE];
__attribute__((section(".bss.measure"))) dl_u8 measureLoopCount;
__attribute__((section(".bss.measure"))) dl_u8 measurePreviousFrame;
#define MEASURE_WAIT_START()            measureWaitStart()
#define MEASURE_WAIT_END()              measureWaitEnd()
#define MEASURE_DRAW_END()              measureDrawEnd()
#else
#define MEASURE_WAIT_START()
#define MEASURE_WAIT_END()
#define MEASURE_DRAW_END()
#endif

// MARIA reads these, so they can't be in the zero page
__attribute__((section(".display_lists"))) dl_u8 displayLists[VISIBLE_ZONE_COUNT][DISPLAY_LIST_SIZE];
__attribute__((section(".display_lists"))) dl_u8 displayListList[ZONE_COUNT * DLL_ENTRY_SIZE];
__attribute__((section(".display_lists"))) dl_u8 emptyDisplayList[DISPLAY_LIST_END_SIZE];

// offsets into each zone's display list
dl_u8 zoneDisplayListFill[VISIBLE_ZONE_COUNT];  // where the next entry goes
dl_u8 zoneBackgroundFill[VISIBLE_ZONE_COUNT];   // where the background's entries end
dl_u8 zoneStaticFill[VISIBLE_ZONE_COUNT];       // where the static sprites end

// the background being shown
const dl_u8* backgroundDisplayLists;
dl_u8 backgroundCharacterSetPage;
// the part shown. it's all of it, except during the wipe transition
dl_u8 backgroundFirstHorizontal = COLUMN_POSITION(0);
dl_u8 backgroundEndHorizontal = COLUMN_POSITION(CHARACTERS_PER_ZONE);
dl_u8 backgroundBorderHorizontal = NO_POSITION; // the wipe's border
dl_u8 backgroundHasScoreAndTimer;
dl_u8 backgroundStale;                      // set when the background changes

// a chamber's score and timer, two characters for each digit
#define TEXT_ZONE                       ((SCORE_DRAW_LOCATION >> TEXT_LOCATION_LINE_SHIFT) / ZONE_HEIGHT)
#define SCORE_TEXT_LENGTH               (SCORE_STRING_SIZE - 1)
#define TIMER_TEXT_LENGTH               (TIMER_STRING_SIZE - 1)
dl_u8 textRow[CHARACTERS_PER_ZONE];

// the wipe transition's border
const dl_u8 wipeBorderCharacter = WIPE_BORDER_CHARACTER;

// in display_lists.s
void addSprite(dl_u8 x, dl_u8 y, dl_u8 graphicsColumn, dl_u8 widthInBytes, dl_u8 rows);
void resetSprites(void);
void finishSprites(void);
void copyBackgroundEntries(const dl_u8* source);
void startStaticSprites(void);
void keepStaticSprites(void);

// static sprites: the lives icons, doors, pickups and the title screen's scores.
// They rarely change, so they're only rebuilt when they do.
#define NO_ROOM                         0xff
dl_u8 staticSpritesRoomNumber = NO_ROOM;    // the room they were built for
dl_u8 staticSpritesStale;                   // set when a room is drawn
dl_u8 staticSpritesPlayerMask;              // what the chamber's were built from
dl_u8 staticSpritesPickupBits;
dl_u8 staticSpritesDoorBits;
dl_u8 staticSpritesLives;

#define REGENERATION_FRAME_COUNT        4
dl_u8 regenerationFrameIndex;
dl_u8 transitionDirection;
dl_u8 drawOrderToggle;

void dl_memset(void* source, dl_u8 value, dl_u16 count)
{
	dl_u8* destination = (dl_u8*)source;

	while (count--)
	{
		*destination = value;
		destination++;
	}
}

// sound: not done yet
void Sound_Play(dl_u8 soundIndex, dl_u8 loop)
{
	UNUSED(soundIndex);
	UNUSED(loop);
}

void Sound_Stop(dl_u8 soundIndex)
{
	UNUSED(soundIndex);
}

static void Sound_StopAll(void)
{
}

// display lists

static void setDisplayListListEntry(dl_u8 zone, dl_u8 flagsAndHeight, const dl_u8* displayList)
{
	dl_u8* entry = &displayListList[zone * DLL_ENTRY_SIZE];

	entry[0] = flagsAndHeight;
	entry[1] = GET_HIGH_BYTE((dl_u16)displayList);
	entry[2] = GET_LOW_BYTE((dl_u16)displayList);
}

SCREEN_CHANGE_CODE("initDisplayLists")
static void initDisplayLists(void)
{
	dl_u8 zone;
	dl_u8 flagsAndHeight;

	emptyDisplayList[0] = 0;
	emptyDisplayList[1] = 0;

	setDisplayListListEntry(0, FIRST_TOP_BLANK_ZONE_HEIGHT - 1, emptyDisplayList);
	setDisplayListListEntry(1, SECOND_TOP_BLANK_ZONE_HEIGHT - 1, emptyDisplayList);

	for (zone = 0; zone < VISIBLE_ZONE_COUNT; zone++)
	{
		dl_u8* displayList = displayLists[zone];

		// empty until a room is shown
		displayList[0] = 0;
		displayList[1] = 0;
		zoneBackgroundFill[zone] = 0;
		zoneStaticFill[zone] = 0;

		flagsAndHeight = DLL_HOLEY_DMA_16_HIGH_ZONES | (ZONE_HEIGHT - 1);

		// the last visible zone interrupts, so we know MARIA is done with the display lists
		if (zone == VISIBLE_ZONE_COUNT - 1)
		{
			flagsAndHeight |= DLL_DISPLAY_LIST_INTERRUPT;
		}

		setDisplayListListEntry(TOP_BLANK_ZONE_COUNT + zone, flagsAndHeight, displayList);
	}

	for (zone = 0; zone < BOTTOM_BLANK_ZONE_COUNT; zone++)
	{
		setDisplayListListEntry(TOP_BLANK_ZONE_COUNT + VISIBLE_ZONE_COUNT + zone, MAXIMUM_ZONE_HEIGHT - 1, emptyDisplayList);
	}
}

// empties the display lists, so the old screen isn't shown half replaced
SCREEN_CHANGE_CODE("hideDisplayLists")
static void hideDisplayLists(void)
{
	dl_u8 zone;

	for (zone = 0; zone < VISIBLE_ZONE_COUNT; zone++)
	{
		displayLists[zone][DISPLAY_LIST_END_MARKER_OFFSET] = 0;
	}
}

// column is 0 to 63, width is in characters
SCREEN_CHANGE_CODE("addCharacterEntry")
static void addCharacterEntry(dl_u8 zone, const dl_u8* characters, dl_u8 column, dl_u8 width)
{
	dl_u8 fill = zoneDisplayListFill[zone];
	dl_u8* entry = &displayLists[zone][fill];

	entry[0] = GET_LOW_BYTE((dl_u16)characters);
	entry[1] = DISPLAY_LIST_CHARACTER_MODE;
	entry[2] = GET_HIGH_BYTE((dl_u16)characters);
	entry[3] = (dl_u8)(-width) & DISPLAY_LIST_WIDTH_MASK;
	entry[4] = HORIZONTAL_OFFSET + (column * HORIZONTAL_UNITS_PER_CHARACTER);
	zoneDisplayListFill[zone] = fill + CHARACTER_ENTRY_SIZE;
}

SCREEN_CHANGE_CODE("buildBackground")
static void buildBackground(void)
{
	// switch this while the zones are still empty, so nothing shows with the wrong characters
	MARIA_CHARACTER_BASE = backgroundCharacterSetPage;

	copyBackgroundEntries(backgroundDisplayLists);

	if (backgroundHasScoreAndTimer)
	{
		dl_u8 scoreColumn = (SCORE_DRAW_LOCATION & TEXT_LOCATION_COLUMN_MASK) * CHARACTERS_PER_DIGIT;
		dl_u8 timerColumn = (TIMER_DRAW_LOCATION & TEXT_LOCATION_COLUMN_MASK) * CHARACTERS_PER_DIGIT;
		dl_u8 fill;

		addCharacterEntry(TEXT_ZONE, &textRow[scoreColumn], scoreColumn, SCORE_TEXT_LENGTH * CHARACTERS_PER_DIGIT);
		addCharacterEntry(TEXT_ZONE, &textRow[timerColumn], timerColumn, TIMER_TEXT_LENGTH * CHARACTERS_PER_DIGIT);

		fill = zoneDisplayListFill[TEXT_ZONE];
		displayLists[TEXT_ZONE][fill + DISPLAY_LIST_END_MARKER_OFFSET] = 0;
		zoneBackgroundFill[TEXT_ZONE] = fill;
		zoneStaticFill[TEXT_ZONE] = fill;
	}

	backgroundStale = FALSE;
	staticSpritesStale = TRUE;
}

static void waitForEndOfVisibleZones(void)
{
#ifdef MEASURE_CPU_ONLY
	// the display is off, so there's no interrupt to wait for
#else
	dl_u8 frame = atari7800_frameCounter;

	while (atari7800_frameCounter == frame)
	{
	}
#endif
}

#ifdef MEASURE_FRAME_TIME
// ticks since the timer was started
static dl_u8 measuredTicks(void)
{
	if (RIOT_TIMER_FLAGS & RIOT_TIMER_PASSED_ZERO)
	{
		return MEASURE_TIMER_START;
	}

	return MEASURE_TIMER_START - RIOT_TIMER;
}

static void restartMeasuring(void)
{
	RIOT_TIMER_START_64_CYCLES = MEASURE_TIMER_START;
}

static dl_u8 measureEntry(void)
{
	return measureLoopCount & MEASURE_HISTORY_MASK;
}

static void measureWaitStart(void)
{
	measureUpdateTicks[measureEntry()] = measuredTicks();
	restartMeasuring();
}

static void measureWaitEnd(void)
{
	dl_u8 entry = measureEntry();

	measureWaitTicks[entry] = measuredTicks();
	restartMeasuring();
	measureFramesPassed[entry] = atari7800_frameCounter - measurePreviousFrame;
	measurePreviousFrame = atari7800_frameCounter;
}

static void measureDrawEnd(void)
{
	dl_u8 entry;

	measureDrawTicks[measureEntry()] = measuredTicks();
	restartMeasuring();
	measureLoopCount++;

	// get the next pass's entry ready
	entry = measureEntry();
	measureDropsTicks[entry] = 0;
	measurePlayerTicks[entry] = 0;
	measureBallTicks[entry] = 0;
	measureBirdTicks[entry] = 0;
	measureCollisionTicks[entry] = 0;
}

// the timer counts down. The times are added up because a part can run more than once a pass,
// like the title screen's three drop updates.
static void measurePartEnd(volatile dl_u8* table, dl_u8 countBefore)
{
	dl_u8 entry = measureEntry();
	dl_u16 total;

	if (RIOT_TIMER_FLAGS & RIOT_TIMER_PASSED_ZERO)
	{
		table[entry] = MEASURE_TIMER_START;
		return;
	}

	total = table[entry] + (dl_u8)(countBefore - RIOT_TIMER);
	table[entry] = total > MEASURE_TIMER_START ? MEASURE_TIMER_START : (dl_u8)total;
}

// the linker's --wrap sends the game's calls to the __wrap_ functions
void __real_DropsManager_Update(dl_u8 gameCompletionCount);
void __real_Player_Update(const DoorInfoData* doorInfoData);
void __real_Ball_Update(void);
void __real_Bird_Update(dl_u16 currentRoomTimer);
void __real_Player_PerformCollisions(void);

void __wrap_DropsManager_Update(dl_u8 gameCompletionCount)
{
	dl_u8 countBefore = RIOT_TIMER;

	__real_DropsManager_Update(gameCompletionCount);
	measurePartEnd(measureDropsTicks, countBefore);
}

void __wrap_Player_Update(const DoorInfoData* doorInfoData)
{
	dl_u8 countBefore = RIOT_TIMER;

	__real_Player_Update(doorInfoData);
	measurePartEnd(measurePlayerTicks, countBefore);
}

void __wrap_Ball_Update(void)
{
	dl_u8 countBefore = RIOT_TIMER;

	__real_Ball_Update();
	measurePartEnd(measureBallTicks, countBefore);
}

void __wrap_Bird_Update(dl_u16 currentRoomTimer)
{
	dl_u8 countBefore = RIOT_TIMER;

	__real_Bird_Update(currentRoomTimer);
	measurePartEnd(measureBirdTicks, countBefore);
}

void __wrap_Player_PerformCollisions(void)
{
	dl_u8 countBefore = RIOT_TIMER;

	__real_Player_PerformCollisions();
	measurePartEnd(measureCollisionTicks, countBefore);
}
#endif

// text

// for the score and timer
static void drawNumberCharacters(const dl_u8* text, dl_u16 location)
{
	dl_u8* destination = &textRow[(location & TEXT_LOCATION_COLUMN_MASK) * CHARACTERS_PER_DIGIT];

	while (*text != TEXT_END)
	{
		if (*text == CHAR_SPACE)
		{
			destination[0] = BLANK_CHARACTER;
			destination[1] = BLANK_CHARACTER;
		}
		else
		{
			destination[0] = FIRST_DIGIT_CHARACTER + (*text * CHARACTERS_PER_DIGIT);
			destination[1] = destination[0] + 1;
		}

		destination += CHARACTERS_PER_DIGIT;
		text++;
	}
}

// for the title screen's scores
static void drawNumberSprites(const dl_u8* text, dl_u16 location)
{
	dl_u8 x = (location & TEXT_LOCATION_COLUMN_MASK) * TEXT_CHARACTER_WIDTH;
	dl_u8 y = (dl_u8)(location >> TEXT_LOCATION_LINE_SHIFT);

	while (*text != TEXT_END)
	{
		if (*text != CHAR_SPACE)
		{
			addSprite(x, y, SPRITE_DIGIT_COLUMN + (*text * SPRITE_DIGIT_WIDTH), SPRITE_DIGIT_WIDTH, SPRITE_DIGIT_ROWS);
		}

		x += TEXT_CHARACTER_WIDTH;
		text++;
	}
}

SCREEN_CHANGE_CODE("showBackground")
static void showBackground(const dl_u8* displayListEntries, dl_u8 characterSetPage, dl_u8 hasScoreAndTimer)
{
	backgroundDisplayLists = displayListEntries;
	backgroundCharacterSetPage = characterSetPage;
	backgroundHasScoreAndTimer = hasScoreAndTimer;
	backgroundFirstHorizontal = COLUMN_POSITION(0);
	backgroundEndHorizontal = COLUMN_POSITION(CHARACTERS_PER_ZONE);
	backgroundBorderHorizontal = NO_POSITION;
	backgroundStale = TRUE;
}

// each player has their own, for "PL1" or "PL2"
static const dl_u8* playerDisplayLists(const RoomBackground* background)
{
	if (gameData_currentPlayerData != NULL && gameData_currentPlayerData->playerNumber == PLAYER_TWO)
	{
		return background->playerTwoDisplayLists;
	}

	return background->playerOneDisplayLists;
}

SCREEN_CHANGE_CODE("chamber_draw")
void chamber_draw(dl_u8 roomNumber)
{
	const RoomBackground* background = &roomBackgrounds[roomNumber];
	PlayerData* playerData = gameData_currentPlayerData;

	collision_setTileMap(background->collisionTileMap);
	showBackground(playerDisplayLists(background), CHAMBER_CHARACTER_SET_PAGE, TRUE);

	gameData_string_roomNumber[0] = roomNumber;

	dl_memset(textRow, BLANK_CHARACTER, CHARACTERS_PER_ZONE);
	convertScoreToString(playerData->score, playerData->scoreString);
	drawNumberCharacters(playerData->scoreString, SCORE_DRAW_LOCATION);
	drawNumberCharacters(gameData_string_timer, TIMER_DRAW_LOCATION);
}

SCREEN_CHANGE_CODE("get_ready_room_draw")
void get_ready_room_draw(dl_u8 roomNumber)
{
	UNUSED(roomNumber);

	collision_setTileMap(getReadyBackground.collisionTileMap);
	showBackground(playerDisplayLists(&getReadyBackground), TITLE_CHARACTER_SET_PAGE, FALSE);
}

SCREEN_CHANGE_CODE("titleScreen_draw")
void titleScreen_draw(dl_u8 roomNumber)
{
	const RoomBackground* background = &roomBackgrounds[roomNumber];

	collision_setTileMap(background->collisionTileMap);
	showBackground(background->playerOneDisplayLists, TITLE_CHARACTER_SET_PAGE, FALSE);
}

void updateScore(void)
{
	convertScoreToString(gameData_currentPlayerData->score, gameData_currentPlayerData->scoreString);
	drawNumberCharacters(gameData_currentPlayerData->scoreString, SCORE_DRAW_LOCATION);
}

// sprites

static void drawDrops(void)
{
	const Drop* drop = dropData_drops;
	dl_u8 count = NUM_DROPS;

	while (count--)
	{
		// wiggling or falling
		if ((dl_s8)drop->wiggleTimer < 0 || drop->wiggleTimer > 1)
		{
			addSprite(drop->x, GET_HIGH_BYTE(drop->y), SPRITE_DROP_COLUMN, SPRITE_DROP_WIDTH, SPRITE_DROP_ROWS);
		}

		drop++;
	}
}

static void drawBall(void)
{
	if (ballData_enabled)
	{
		dl_u8 frame = (dl_s8)ballData_fallStateCounter < 0;

		addSprite(GET_HIGH_BYTE(ballData_x),
				  GET_HIGH_BYTE(ballData_y),
				  SPRITE_BALL_COLUMN + (frame * SPRITE_BALL_WIDTH),
				  SPRITE_BALL_WIDTH,
				  SPRITE_BALL_ROWS);
	}
}

static void drawBird(dl_u16 currentTimer)
{
	if (birdData_state && currentTimer == 0)
	{
		addSprite(GET_HIGH_BYTE(birdData_x),
				  GET_HIGH_BYTE(birdData_y),
				  SPRITE_BIRD_COLUMN + (birdData_animationFrame * SPRITE_BIRD_WIDTH),
				  SPRITE_BIRD_WIDTH,
				  SPRITE_BIRD_ROWS);
	}
}

// sprites added between beginStaticSprites and endStaticSprites stay from frame to frame
static void beginStaticSprites(void)
{
	startStaticSprites();
	staticSpritesStale = FALSE;
	staticSpritesRoomNumber = gameData_currentRoom->roomNumber;
}

static void endStaticSprites(void)
{
	keepStaticSprites();
}

static dl_u8 staticSpritesNeedRebuilding(void)
{
	return staticSpritesStale || staticSpritesRoomNumber != gameData_currentRoom->roomNumber;
}

// for screens that don't have any
static void clearStaticSprites(void)
{
	if (staticSpritesNeedRebuilding())
	{
		beginStaticSprites();
		endStaticSprites();
	}
}

// a bit for each pickup the player hasn't taken, the first in bit 0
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

static void drawPickups(const Pickup* pickup, dl_u8 visibleBits)
{
	dl_u8 loop;

	for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
	{
		if (visibleBits & 1)
		{
			addSprite(pickup->x,
					  pickup->y,
					  SPRITE_PICKUP_COLUMN + (pickup->type * SPRITE_PICKUP_WIDTH),
					  SPRITE_PICKUP_WIDTH,
					  SPRITE_PICKUP_ROWS);
		}

		visibleBits >>= 1;
		pickup++;
	}
}

// doors with this x are never drawn
#define DOOR_NOT_DRAWN_X                0xff

// the doors are drawn a little to the side of their position, as in the original
#define DOOR_RIGHT_SIDE_START           40
#define DOOR_RIGHT_SIDE_ADJUSTMENT      7
#define DOOR_LEFT_SIDE_ADJUSTMENT       4

// a bit for each door to draw, the first in bit 0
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

			addSprite(x, doorInfo->y, SPRITE_DOOR_COLUMN, SPRITE_DOOR_WIDTH, SPRITE_DOOR_ROWS);
		}

		visibleBits >>= 1;
		doorInfo++;
	}
}

// the lives icons show the player's current frame. They're the first sprites in their zones,
// so we can change just the first byte of their entries, the low byte of the graphics address.
#define LIVES_ICONS_FIRST_ZONE          (PLAYERLIVES_ICON_Y / ZONE_HEIGHT)
#define LIVES_ICONS_LAST_ZONE           ((PLAYERLIVES_ICON_Y + SPRITE_PLAYER_ICON_ROWS - 1) / ZONE_HEIGHT)
#define LIVES_ICONS_ZONE_COUNT          (LIVES_ICONS_LAST_ZONE - LIVES_ICONS_FIRST_ZONE + 1)

dl_u8 livesIconsFirstEntry[LIVES_ICONS_ZONE_COUNT]; // where their entries start in each zone
dl_u8 livesIconCount[LIVES_ICONS_ZONE_COUNT];       // how many there are
dl_u8 livesIconsSpriteNumber;                       // the frame they show

static dl_u8 livesIconGraphicsColumn(dl_u8 spriteNumber)
{
	return SPRITE_PLAYER_ICON_COLUMN + (spriteNumber * SPRITE_PLAYER_ICON_WIDTH);
}

static void addLivesIcons(const PlayerData* playerData)
{
	dl_u8 x = PLAYERLIVES_ICON_X;
	dl_u8 count = playerData->lives;
	dl_u8 graphicsColumn;
	dl_u8 zoneIndex;

	for (zoneIndex = 0; zoneIndex < LIVES_ICONS_ZONE_COUNT; zoneIndex++)
	{
		livesIconsFirstEntry[zoneIndex] = zoneDisplayListFill[LIVES_ICONS_FIRST_ZONE + zoneIndex];
	}

	livesIconsSpriteNumber = playerData->currentSpriteNumber;
	graphicsColumn = livesIconGraphicsColumn(livesIconsSpriteNumber);

	while (count--)
	{
		addSprite(x, PLAYERLIVES_ICON_Y, graphicsColumn, SPRITE_PLAYER_ICON_WIDTH, SPRITE_PLAYER_ICON_ROWS);
		x += PLAYERLIVES_ICON_SPACING;
	}

	// a full zone has fewer
	for (zoneIndex = 0; zoneIndex < LIVES_ICONS_ZONE_COUNT; zoneIndex++)
	{
		livesIconCount[zoneIndex] = (zoneDisplayListFill[LIVES_ICONS_FIRST_ZONE + zoneIndex] - livesIconsFirstEntry[zoneIndex]) / SPRITE_ENTRY_SIZE;
	}
}

static void updateLivesIcons(const PlayerData* playerData)
{
	dl_u8 graphicsColumn;
	dl_u8 zoneIndex;
	dl_u8 loop;

	if (playerData->currentSpriteNumber == livesIconsSpriteNumber)
	{
		return;
	}

	livesIconsSpriteNumber = playerData->currentSpriteNumber;
	graphicsColumn = livesIconGraphicsColumn(livesIconsSpriteNumber);

	for (zoneIndex = 0; zoneIndex < LIVES_ICONS_ZONE_COUNT; zoneIndex++)
	{
		dl_u8* entry = &displayLists[LIVES_ICONS_FIRST_ZONE + zoneIndex][livesIconsFirstEntry[zoneIndex]];

		for (loop = 0; loop < livesIconCount[zoneIndex]; loop++)
		{
			*entry = graphicsColumn;
			entry += SPRITE_ENTRY_SIZE;
		}
	}
}

static dl_u8 regenerationFrame(const PlayerData* playerData)
{
	return playerData->facingDirection ? regenerationFrameIndex : regenerationFrameIndex + REGENERATION_FRAME_COUNT;
}

// an extra icon after the lives icons
static void drawRegenerationIcon(const PlayerData* playerData)
{
	if (playerData->state == PLAYER_STATE_REGENERATION)
	{
		addSprite(PLAYERLIVES_ICON_X + (playerData->lives * PLAYERLIVES_ICON_SPACING),
				  PLAYERLIVES_ICON_Y,
				  SPRITE_PLAYER_REGENERATION_ICON_COLUMN + (regenerationFrame(playerData) * SPRITE_PLAYER_REGENERATION_ICON_WIDTH),
				  SPRITE_PLAYER_REGENERATION_ICON_WIDTH,
				  SPRITE_PLAYER_REGENERATION_ICON_ROWS);
	}
}

// the splat is drawn lower than the player, as in the original
#define SPLAT_Y_OFFSET                  7

static void drawPlayer(const PlayerData* playerData)
{
	dl_u8 x = GET_HIGH_BYTE(playerData->x);
	dl_u8 y = GET_HIGH_BYTE(playerData->y);

	switch (playerData->state)
	{
	case PLAYER_STATE_SPLAT:
		addSprite(x,
				  y + SPLAT_Y_OFFSET,
				  SPRITE_PLAYER_SPLAT_COLUMN + (playerData->splatFrameNumber * SPRITE_PLAYER_SPLAT_WIDTH),
				  SPRITE_PLAYER_SPLAT_WIDTH,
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

		addSprite(x,
				  y,
				  SPRITE_PLAYER_REGENERATION_COLUMN + (regenerationFrame(playerData) * SPRITE_PLAYER_REGENERATION_WIDTH),
				  SPRITE_PLAYER_REGENERATION_WIDTH,
				  SPRITE_PLAYER_REGENERATION_ROWS);
		break;

	default:
		addSprite(x,
				  y,
				  SPRITE_PLAYER_COLUMN + (playerData->currentSpriteNumber * SPRITE_PLAYER_WIDTH),
				  SPRITE_PLAYER_WIDTH,
				  SPRITE_PLAYER_ROWS);
	}
}

// finding these takes a multiply, so we only do it when the chamber changes
dl_u8 chamberRoomNumber = NO_ROOM;
const Pickup* chamberPickups;
const DoorInfoData* chamberDoorInfoData;

static void drawChamber(void)
{
	PlayerData* playerData = gameData_currentPlayerData;
	dl_u8 roomNumber = gameData_currentRoom->roomNumber;
	dl_u8 playerMask = playerData->playerMask;
	dl_u8 pickupBits;
	dl_u8 doorBits;
	dl_u16 currentTimer = playerData->roomTimers[playerData->currentRoom->roomNumber];

	if (roomNumber != chamberRoomNumber)
	{
		chamberRoomNumber = roomNumber;
		chamberPickups = gameData_pickups[roomNumber];
		chamberDoorInfoData = &res_roomResources[roomNumber].doorInfoData;
	}

	pickupBits = visiblePickupBits(chamberPickups, playerMask);
	doorBits = visibleDoorBits(chamberDoorInfoData, playerMask);

	if (staticSpritesNeedRebuilding() ||
		playerMask != staticSpritesPlayerMask ||
		pickupBits != staticSpritesPickupBits ||
		doorBits != staticSpritesDoorBits ||
		playerData->lives != staticSpritesLives)
	{
		beginStaticSprites();
		staticSpritesPlayerMask = playerMask;
		staticSpritesPickupBits = pickupBits;
		staticSpritesDoorBits = doorBits;
		staticSpritesLives = playerData->lives;

		// these have to be first, for updateLivesIcons
		addLivesIcons(playerData);
		drawDoors(chamberDoorInfoData, doorBits);
		drawPickups(chamberPickups, pickupBits);
		endStaticSprites();
	}
	else
	{
		updateLivesIcons(playerData);
	}

	drawPlayer(playerData);
	drawRegenerationIcon(playerData);

	// a full zone drops the last sprites added. Swap the order every frame so they flicker
	// instead of disappearing
	drawOrderToggle = !drawOrderToggle;

	if (drawOrderToggle)
	{
		drawBall();
		drawBird(currentTimer);
		drawDrops();
	}
	else
	{
		drawDrops();
		drawBird(currentTimer);
		drawBall();
	}

	drawNumberCharacters(gameData_string_timer, TIMER_DRAW_LOCATION);
}

// the cursor under "ONE PLAYER" or "TWO PLAYER"
#define CURSOR_ONE_PLAYER_X             16
#define CURSOR_TWO_PLAYER_X             64
#define CURSOR_Y                        123

static void drawTitleScreen(void)
{
	if (staticSpritesNeedRebuilding())
	{
		beginStaticSprites();
		drawNumberSprites(gameData_string_highScore, TITLESCREEN_HIGHSCORE_LOCATION);
		drawNumberSprites(gameData_playerData[PLAYER_ONE].scoreString, TITLESCREEN_PLAYERONE_SCORE_LOCATION);
		drawNumberSprites(gameData_playerData[PLAYER_TWO].scoreString, TITLESCREEN_PLAYERTWO_SCORE_LOCATION);
		endStaticSprites();
	}

	drawDrops();
	addSprite(gameData_numPlayers == 1 ? CURSOR_ONE_PLAYER_X : CURSOR_TWO_PLAYER_X,
			  CURSOR_Y,
			  SPRITE_CURSOR_COLUMN,
			  SPRITE_CURSOR_WIDTH,
			  SPRITE_CURSOR_ROWS);
}

static void drawTransition(void)
{
	clearStaticSprites();
}

static void drawGetReadyScreen(void)
{
	clearStaticSprites();
	drawDrops();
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
	drawTransition,
	drawTransition,     // wipe
	drawGetReadyScreen
};

// transitions

#define INITIAL_TRANSITION_DELAY        30
#define WIPE_STEP_COUNT                 32
#define WIPE_COLUMNS_PER_STEP           (CHARACTERS_PER_ZONE / WIPE_STEP_COUNT)

SCREEN_CHANGE_CODE("transition_init")
void transition_init(const Room* targetRoom)
{
	hideDisplayLists();

	// show the target room. the game enters it after the delay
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

SCREEN_CHANGE_CODE("wipe_transition_init")
void wipe_transition_init(const Room* targetRoom)
{
	const RoomBackground* background = &roomBackgrounds[gameData_transitionRoomNumber];

	UNUSED(targetRoom);

	hideDisplayLists();

	gameData_transitionInitialDelay = INITIAL_TRANSITION_DELAY;
	gameData_transitionCurrentLine = 0;
	gameData_transitionFrameDelay = 0;

	transitionDirection = gameData_currentPlayerData->lastDoor->xLocationInNextRoom < 50;

	// the new room is uncovered from a blank screen
	showBackground(playerDisplayLists(background), CHAMBER_CHARACTER_SET_PAGE, FALSE);
	backgroundFirstHorizontal = transitionDirection ? COLUMN_POSITION(0) : COLUMN_POSITION(CHARACTERS_PER_ZONE);
	backgroundEndHorizontal = backgroundFirstHorizontal;
}

// uncovers the new room from the side the player comes in
SCREEN_CHANGE_CODE("wipe_transition_update")
void wipe_transition_update(Room* room)
{
	dl_u8 columnsShown;

	UNUSED(room);

	if (gameData_transitionInitialDelay)
	{
		gameData_transitionInitialDelay--;
		return;
	}

	// a step every other frame
	gameData_transitionFrameDelay = !gameData_transitionFrameDelay;
	if (gameData_transitionFrameDelay)
	{
		return;
	}

	if (!gameData_transitionCurrentLine)
	{
		Sound_Play(SOUND_SCREEN_TRANSITION, FALSE);
	}

	gameData_transitionCurrentLine++;
	columnsShown = gameData_transitionCurrentLine * WIPE_COLUMNS_PER_STEP;

	if (transitionDirection)
	{
		backgroundFirstHorizontal = COLUMN_POSITION(0);
		backgroundEndHorizontal = COLUMN_POSITION(columnsShown);
		backgroundBorderHorizontal = columnsShown < CHARACTERS_PER_ZONE ? COLUMN_POSITION(columnsShown) : NO_POSITION;
	}
	else
	{
		dl_u8 firstColumn = CHARACTERS_PER_ZONE - columnsShown;

		backgroundFirstHorizontal = COLUMN_POSITION(firstColumn);
		backgroundEndHorizontal = COLUMN_POSITION(CHARACTERS_PER_ZONE);
		backgroundBorderHorizontal = firstColumn > 0 ? COLUMN_POSITION(firstColumn - 1) : NO_POSITION;
	}

	backgroundStale = TRUE;

	if (gameData_transitionCurrentLine == WIPE_STEP_COUNT)
	{
		const Room* transitionRoom = g_rooms[gameData_transitionRoomNumber];

		transitionRoom->draw(gameData_transitionRoomNumber);
		Game_EnterRoom(gameData_transitionRoomNumber);
	}
}

// controls

static void updateControls(dl_u8 controllerIndex)
{
	dl_u8 joysticks = RIOT_JOYSTICKS;
	dl_u8 leftDown;
	dl_u8 rightDown;
	dl_u8 upDown;
	dl_u8 downDown;
	dl_u8 jumpDown;
	dl_u8 startDown;

	if (!controllerIndex)
	{
		leftDown = !(joysticks & JOYSTICK_ONE_LEFT);
		rightDown = !(joysticks & JOYSTICK_ONE_RIGHT);
		upDown = !(joysticks & JOYSTICK_ONE_UP);
		downDown = !(joysticks & JOYSTICK_ONE_DOWN);
		jumpDown = !(TIA_PLAYER_ONE_BUTTON & TIA_BUTTON_PRESSED_BIT);
	}
	else
	{
		leftDown = !(joysticks & JOYSTICK_TWO_LEFT);
		rightDown = !(joysticks & JOYSTICK_TWO_RIGHT);
		upDown = !(joysticks & JOYSTICK_TWO_UP);
		downDown = !(joysticks & JOYSTICK_TWO_DOWN);
		jumpDown = !(TIA_PLAYER_TWO_BUTTON & TIA_BUTTON_PRESSED_BIT);
	}

	// the console's pause button
	startDown = !(RIOT_CONSOLE_SWITCHES & CONSOLE_SWITCH_PAUSE);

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

int main(void)
{
	dl_u8 controllerIndex = 0;

	// in 320C the palette gives a pixel pair's colour, so a palette's colours are all the same
	MARIA_BACKGROUND_COLOR = COLOR_BLACK;
	MARIA_PALETTE_0_COLOR_1 = COLOR_BLUE;
	MARIA_PALETTE_0_COLOR_2 = COLOR_BLUE;
	MARIA_PALETTE_0_COLOR_3 = COLOR_BLUE;
	MARIA_PALETTE_1_COLOR_1 = COLOR_ORANGE;
	MARIA_PALETTE_1_COLOR_2 = COLOR_ORANGE;
	MARIA_PALETTE_1_COLOR_3 = COLOR_ORANGE;
	MARIA_PALETTE_2_COLOR_1 = COLOR_WHITE;
	MARIA_PALETTE_2_COLOR_2 = COLOR_WHITE;
	MARIA_PALETTE_2_COLOR_3 = COLOR_WHITE;

	initDisplayLists();
	resetSprites();
	finishSprites();

	// start MARIA in the vertical blank, so it reads the display list list from the start
	while (!(MARIA_STATUS & MARIA_STATUS_VERTICAL_BLANK))
	{
	}
	MARIA_DISPLAY_LIST_LIST_HIGH = GET_HIGH_BYTE((dl_u16)displayListList);
	MARIA_DISPLAY_LIST_LIST_LOW = GET_LOW_BYTE((dl_u16)displayListList);
#ifdef MEASURE_CPU_ONLY
	// use with MEASURE_FRAME_TIME. MARIA takes no time from the CPU with the display off
	MARIA_CONTROL = MARIA_CONTROL_DISPLAY_OFF;
#else
	MARIA_CONTROL = MARIA_CONTROL_DISPLAY_ON;
#endif

	Game_Init();

	for (;;)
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

		// rebuild the sprites while MARIA is below the visible zones
		MEASURE_WAIT_START();
		waitForEndOfVisibleZones();
		MEASURE_WAIT_END();
		SHOW_CPU_TIME(COLOR_CPU_TIME_DRAW);
		resetSprites();

		if (backgroundStale)
		{
			buildBackground();
		}

		drawFrameFunctions[gameData_currentRoom->roomNumber]();
		finishSprites();
		MEASURE_DRAW_END();
		SHOW_CPU_TIME(COLOR_BLACK);
	}

	return 0;
}
