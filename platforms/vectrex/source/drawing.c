// Drawing the frame on the Vectrex: the room as vectors (from the scaled vector lists the
// build makes from the rom), the objects, and the text in the port's own vector font.
//
// The picture is the Color Computer's 256 x 192 screen centered on the Vectrex's: a pixel is
// one unit across, a row one unit high, at the full scale ($7F). The game keeps x positions in
// half resolution (0 to 127), so an object at x is at 2x - 128.
//
// The objects are small vector shapes (tools/make_vectrex_data.py, OBJECT_SHAPES): a drop is
// a V pointing down, the ball a flat diamond, the bird a thick V, the key a diamond with a toothed
// shaft, the diamond a cut gem, the money bag a round sack, a door rounded at the top. The
// player is the outline of its sprite's silhouette, a shape for each of its frames; its splat is
// a placeholder for now.

#include "drawing.h"

#include "base_defines.h"
#include "game_data.h"
#include "ball.h"
#include "bird.h"
#include "drops_manager.h"
#include "player.h"
#include "resources.h"
#include "object_shapes.h"
#include "room_vectors.h"
#include "text_font.h"
#include "sound.h"
#include "vectrex_bios.h"

#define FULL_SCALE                  0x7f
#define ROOM_INTENSITY              0x5f
#define OBJECT_INTENSITY            0x7f
#define TEXT_INTENSITY              0x4f

#define SCREEN_CENTER_X             128
#define SCREEN_CENTER_Y             96

#define CHAIN_HEADER_BYTES          3
#define RUN_HEADER_BYTES            2
#define LINE_BYTES                  2

#define GAME_TEXT_END               0xff


// where the original draws the score and the timer: row 184, x 24 and 176
#define NUMBERS_ROW                 184
#define SCORE_X                     24
#define TIMER_X                     176

// the timer is shown, except for SCORE_SHOWN_FRAMES frames (3 seconds) after the score changes
// (when something is picked up), when the score is shown instead
#define SCORE_SHOWN_FRAMES          90

// Where the original draws the title screen's text (from its screen addresses: a row of 32
// bytes, 8 pixels a byte): row, then x. Drawing all of it every frame is slow (about 750 cycles
// a character), so the title screen shows some of it all the time (the title and the number of
// players) and the rest in turns, a page every TITLE_PAGE_FRAMES frames: the authors, the
// publishers, the scores.
#define TITLE_TEXT_COUNT            13
#define TITLE_PAGE_COUNT            3
#define TITLE_PAGE_FRAMES           45
#define TITLE_TEXT_ALWAYS           0xff
#define TITLE_PAGE_SCORES           2
static const dl_u8 titleTextPages[TITLE_TEXT_COUNT] =
{
    TITLE_TEXT_ALWAYS, 0, 0, 0, 1, 1, 1, 1, TITLE_TEXT_ALWAYS, TITLE_TEXT_ALWAYS, 2, 2, 2,
};
static const dl_u8 titleTextPlaces[TITLE_TEXT_COUNT][2] =
{
    { 30, 72 }, { 40, 80 }, { 50, 56 }, { 60, 72 }, { 70, 48 }, { 80, 80 }, { 90, 56 }, { 100, 48 },
    { 120, 40 }, { 120, 136 }, { 140, 88 }, { 160, 48 }, { 170, 48 },
};
#define HIGH_SCORE_ROW              150
#define HIGH_SCORE_X                96
#define PLAYER_ONE_SCORE_ROW        160
#define PLAYER_TWO_SCORE_ROW        170
#define PLAYER_SCORE_X              144
#define GET_READY_ROW               91
#define GET_READY_X                 48

// the cursor under the number of players: a line 8 pixels long, at row 123, x 32 or 128
#define CURSOR_ROW                  123
#define CURSOR_ONE_PLAYER_X         32
#define CURSOR_TWO_PLAYERS_X        128
static const dl_s8 cursorPath[] = { 0, 16, 0, 50 };     // a line at TEXT_FONT_SCALE, 8 pixels

// the shapes of the pickups, by type (PICKUP_TYPE_DIAMOND, _MONEYBAG, _KEY)
static const ObjectShape* const pickupShapes[3] = { &diamondShape, &moneyBagShape, &keyShape };

// where the original draws a door, from the door's x (see the Master System port)
#define DOOR_X_MIDDLE               80
#define DOOR_X_RIGHT_OFFSET         14
#define DOOR_X_LEFT_OFFSET          (-8)
#define DOOR_NOT_DRAWN              0xff

static dl_u8 scoreShownFrames;
static dl_u8 titlePage;
static dl_u8 titlePageFrames;
static dl_u16 lastScore;            // the low 16 bits are enough to see it change

// Draws a room's vector list, or the part of it before end: each chain from the center of the
// screen, moved to at the full scale, then each of its runs at its own scale
static void drawRoomVectors(const dl_s8* chain, const dl_s8* end)
{
    while (chain != end)
    {
        dl_u8 runCount = (dl_u8)chain[0];
        const dl_s8* run = chain + CHAIN_HEADER_BYTES;

        // between chains, where the beam is off and goes back to the center next
        sound_secondUpdateIfDue();
        bios_reset0Ref();
        bios_setScale(FULL_SCALE);
        bios_moveTo(chain[1], chain[2]);

        while (runCount--)
        {
            dl_u8 lineCount = (dl_u8)run[0] + 1;

            bios_drawVLcs(run);
            run += RUN_HEADER_BYTES + lineCount * LINE_BYTES;
        }

        chain = run;
    }
}

// Draws an object's shape for a sprite with its top left corner at (x, y) on the Color
// Computer's screen. Not inlined: it is called from many places, and copies of it would fill the
// cartridge.
static __attribute__((noinline)) void drawShape(const ObjectShape* shape, dl_u8 x, dl_u8 y)
{
    sound_secondUpdateIfDue();
    bios_reset0Ref();
    bios_setScale(FULL_SCALE);
    bios_moveTo((dl_s8)(SCREEN_CENTER_Y - (dl_u8)(y + shape->startY)), (dl_s8)((dl_u8)(x + shape->startX) - SCREEN_CENTER_X));
    if (shape->linesOnly)
    {
        bios_drawVLcs(shape->path);
    }
    else
    {
        bios_setScale((dl_u8)shape->path[0]);
        bios_drawVLmode(shape->path + 1);
    }
}

// The lives left, over the head of the regenerating player whose sprite's top left is at (x, y):
// one digit (there are never more than a few), centred over the 16 pixel wide sprite, a little
// above its top
#define PLAYER_SPRITE_WIDTH         16
#define TEXT_GLYPH_WIDTH            5
#define LIVES_GAP_ROWS              2

static void drawText(const dl_u8* gameText, dl_u8 x, dl_u8 row);

static void drawLivesOverHead(dl_u8 lives, dl_u8 x, dl_u8 y)
{
    dl_u8 livesText[2];
    dl_u8 rowsAbove = TEXT_GLYPH_HEIGHT + LIVES_GAP_ROWS;

    if (y < rowsAbove)
    {
        return;
    }
    livesText[0] = lives;
    livesText[1] = GAME_TEXT_END;
    drawText(livesText, (dl_u8)(x + (PLAYER_SPRITE_WIDTH - TEXT_GLYPH_WIDTH) / 2), (dl_u8)(y - rowsAbove));
}

static void drawPlayer(const PlayerData* playerData)
{
    dl_u8 x = (dl_u8)(GET_HIGH_BYTE(playerData->x) << 1);
    dl_u8 y = GET_HIGH_BYTE(playerData->y);

    // the splat: the splash, then (splatFrameNumber 1) what is left of it once the original
    // erases the player's top rows
    if (playerData->state == PLAYER_STATE_SPLAT)
    {
        drawShape(playerData->splatFrameNumber ? &splatFlatShape : &splatShape, x, y);
    }
    else if (playerData->state == PLAYER_STATE_REGENERATION)
    {
        // the original's static while the player regenerates: a random zigzag across the standing
        // player, a different one each frame (the animation counter goes up each tick)
        dl_u8 variant = (dl_u8)((playerData->globalAnimationCounter >> 1) & (PLAYER_STATIC_VARIANTS - 1));

        if (!playerData->facingDirection)
        {
            variant = (dl_u8)(variant + PLAYER_STATIC_VARIANTS);
        }
        drawShape(playerStaticShapes[variant], x, y);
        drawLivesOverHead(playerData->lives, x, y);
    }
    else
    {
        drawShape(playerShapes[playerData->currentSpriteNumber], x, y);
    }
}

static void drawDrops(void)
{
    const Drop* drop = dropData_drops;
    dl_u8 loop;

    for (loop = 0; loop < NUM_DROPS; loop++)
    {
        // wiggling (negative) or falling (more than 1)
        if ((dl_s8)drop->wiggleTimer < 0 || drop->wiggleTimer > 1)
        {
            drawShape(&dropShape, (dl_u8)(drop->x << 1), GET_HIGH_BYTE(drop->y));
        }
        drop++;
    }
}

static void drawPickups(dl_u8 roomNumber, dl_u8 playerMask)
{
    const Pickup* pickup = &gameData_pickups[roomNumber][0];
    dl_u8 loop;

    for (loop = 0; loop < NUM_PICKUPS_PER_ROOM; loop++)
    {
        if (pickup->state & playerMask)
        {
            drawShape(pickupShapes[pickup->type], (dl_u8)(pickup->x << 1), pickup->y);
        }
        pickup++;
    }
}

static void drawDoors(dl_u8 roomNumber, dl_u8 playerMask)
{
    const DoorInfoData* doorInfoData = &res_roomResources[roomNumber].doorInfoData;
    const DoorInfo* door = doorInfoData->doorInfos;
    dl_u8 loop;

    for (loop = 0; loop < doorInfoData->drawInfosCount; loop++)
    {
        if ((gameData_doorStateData[door->globalDoorIndex] & playerMask) && door->x != DOOR_NOT_DRAWN)
        {
            dl_u8 x = (dl_u8)(door->x << 1);

            x = (dl_u8)(x + (x > DOOR_X_MIDDLE ? DOOR_X_RIGHT_OFFSET : DOOR_X_LEFT_OFFSET));
            drawShape(&doorShape, x, door->y);
        }
        door++;
    }
}

// Puts the beam at the top left of a character cell at (x, row) on the Color Computer's screen,
// from the center, and sets the font's scale.
static void anchorText(dl_u8 x, dl_u8 row)
{
    bios_reset0Ref();
    bios_setScale(FULL_SCALE);
    bios_moveTo((dl_s8)(SCREEN_CENTER_Y - (row + TEXT_GLYPH_HEIGHT)), (dl_s8)(x - SCREEN_CENTER_X));
    bios_setScale(TEXT_FONT_SCALE);
}

// Draws text in the game's character codes (with the generated font, text_font.h), with the top
// left of its first character at (x, row) on the Color Computer's screen. The beam drifts a
// little while it is away from the center, so drawing a line of text from one character to the
// next would make it slope; instead each character starts from the center, moved out to its own
// cell. (Going back to the center only every few characters still leaves a gap between the
// groups, where a character's own width at the font's scale doesn't quite match its cell.)
static void drawText(const dl_u8* gameText, dl_u8 x, dl_u8 row)
{
    while (*gameText != GAME_TEXT_END)
    {
        dl_u8 character = *gameText++;
        const TextGlyph* glyph = character < TEXT_GLYPH_COUNT ? &textGlyphs[character] : NULL;

        // spaces and characters the font doesn't have are left blank
        if (glyph != NULL && glyph->path != NULL)
        {
            sound_secondUpdateIfDue();
            anchorText(x, row);
            if (glyph->startY != 0 || glyph->startX != 0)
            {
                bios_moveTo(glyph->startY, glyph->startX);
            }
            if (glyph->linesOnly)
            {
                bios_drawVLcs(glyph->path);
            }
            else
            {
                bios_drawVLmode(glyph->path);
            }
        }

        x = (dl_u8)(x + TEXT_GLYPH_PIXEL_ADVANCE);
    }
}

// The largest step a move between two characters of chained text can take: a character's end to
// the next one's start, at most a cell and a glyph's width apart
#define CHAINED_MOVE_LIMIT          127

// Draws text like drawText, but faster, for the score and the timer during play: the beam goes
// back to the center only for the first character, then moves from where each character's path
// ends straight to the next one's start, at the font's scale. The beam drifts a little while it
// is away from the center, which slopes long text (drawText avoids that for the title screen's),
// but over a few digits no slope shows, even in VIDE. As the moves between characters are at the
// font's scale too, an emulator that draws that scale shorter than the real Vectrex does (VIDE)
// shows the digits closer together, like a smaller font. A gap wider than one move can
// take starts from the center again.
static void drawChainedText(const dl_u8* gameText, dl_u8 x, dl_u8 row)
{
    const TextGlyph* previousGlyph = NULL;
    dl_s16 stepsSinceEnd = 0;   // from where the last drawn path ended to the current cell

    // (not between the characters: the beam is away from the center there)
    sound_secondUpdateIfDue();

    while (*gameText != GAME_TEXT_END)
    {
        dl_u8 character = *gameText++;
        const TextGlyph* glyph = character < TEXT_GLYPH_COUNT ? &textGlyphs[character] : NULL;

        // spaces and characters the font doesn't have are left blank
        if (glyph != NULL && glyph->path != NULL)
        {
            dl_s16 moveX = (dl_s16)(stepsSinceEnd + glyph->startX);

            if (previousGlyph == NULL || moveX > CHAINED_MOVE_LIMIT)
            {
                anchorText(x, row);
                if (glyph->startY != 0 || glyph->startX != 0)
                {
                    bios_moveTo(glyph->startY, glyph->startX);
                }
            }
            else
            {
                bios_setScale(TEXT_FONT_SCALE);
                bios_moveTo((dl_s8)(glyph->startY - previousGlyph->endY), (dl_s8)moveX);
            }

            if (glyph->linesOnly)
            {
                bios_drawVLcs(glyph->path);
            }
            else
            {
                bios_drawVLmode(glyph->path);
            }

            previousGlyph = glyph;
            stepsSinceEnd = (dl_s16)-glyph->endX;
        }

        x = (dl_u8)(x + TEXT_GLYPH_PIXEL_ADVANCE);
        stepsSinceEnd = (dl_s16)(stepsSinceEnd + TEXT_GLYPH_ADVANCE);
    }
}

static void drawChamber(dl_u8 roomNumber)
{
    const PlayerData* playerData = gameData_currentPlayerData;
    dl_u8 playerMask = playerData->playerMask;
    dl_u16 currentTimer = playerData->roomTimers[roomNumber];

    bios_setIntensity(ROOM_INTENSITY);
    drawRoomVectors(roomVectorLists[roomNumber], roomVectorListEnds[roomNumber]);

    bios_setIntensity(OBJECT_INTENSITY);
    drawPlayer(playerData);
    drawDoors(roomNumber, playerMask);
    drawPickups(roomNumber, playerMask);
    drawDrops();

    // the ball is squished while it waits on the ground after landing (its fall state counter
    // is negative then), as the original picks its sprite
    if (ballData_enabled)
    {
        const ObjectShape* ballShapeNow = (dl_s8)ballData_fallStateCounter < 0 ? &ballSquishedShape : &ballShape;

        drawShape(ballShapeNow, (dl_u8)(GET_HIGH_BYTE(ballData_x) << 1), GET_HIGH_BYTE(ballData_y));
    }

    // the bird comes out when the room's timer has run out
    if (birdData_state && currentTimer == 0)
    {
        drawShape(&birdShape, (dl_u8)(GET_HIGH_BYTE(birdData_x) << 1), GET_HIGH_BYTE(birdData_y));
    }

    // the room's timer, or the score for a while after it changes
    if ((dl_u16)playerData->score != lastScore)
    {
        lastScore = (dl_u16)playerData->score;
        scoreShownFrames = SCORE_SHOWN_FRAMES;
    }
    if (scoreShownFrames)
    {
        scoreShownFrames--;
        drawChainedText(playerData->scoreString, SCORE_X, NUMBERS_ROW);
    }
    else
    {
        drawChainedText(gameData_string_timer, TIMER_X, NUMBERS_ROW);
    }
}

static void drawTitleScreen(void)
{
    static const dl_u8* const titleTexts[TITLE_TEXT_COUNT] =
    {
        res_string_downland, res_string_writtenBy, res_string_michaelAichlmayer, res_string_copyright1983,
        res_string_spectralAssociates, res_string_licensedTo, res_string_tandyCorporation,
        res_string_allRightsReserved, res_string_onePlayer, res_string_twoPlayer, res_string_highScore,
        res_string_playerOne, res_string_playerTwo,
    };
    dl_u8 loop;

    bios_setIntensity(ROOM_INTENSITY);
    drawRoomVectors(roomVectorLists[TITLESCREEN_ROOM_INDEX], roomVectorListEnds[TITLESCREEN_ROOM_INDEX]);

    bios_setIntensity(OBJECT_INTENSITY);
    drawDrops();

    if (++titlePageFrames == TITLE_PAGE_FRAMES)
    {
        titlePageFrames = 0;
        titlePage = (dl_u8)(titlePage + 1 == TITLE_PAGE_COUNT ? 0 : titlePage + 1);
    }

    bios_setIntensity(TEXT_INTENSITY);
    for (loop = 0; loop < TITLE_TEXT_COUNT; loop++)
    {
        if (titleTextPages[loop] == TITLE_TEXT_ALWAYS || titleTextPages[loop] == titlePage)
        {
            drawText(titleTexts[loop], titleTextPlaces[loop][1], titleTextPlaces[loop][0]);
        }
    }
    if (titlePage == TITLE_PAGE_SCORES)
    {
        drawText(gameData_string_highScore, HIGH_SCORE_X, HIGH_SCORE_ROW);
        drawText(gameData_playerData[PLAYER_ONE].scoreString, PLAYER_SCORE_X, PLAYER_ONE_SCORE_ROW);
        drawText(gameData_playerData[PLAYER_TWO].scoreString, PLAYER_SCORE_X, PLAYER_TWO_SCORE_ROW);
    }

    // the cursor under the number of players
    bios_reset0Ref();
    bios_setScale(FULL_SCALE);
    bios_moveTo((dl_s8)(SCREEN_CENTER_Y - CURSOR_ROW),
                (dl_s8)((gameData_numPlayers == 1 ? CURSOR_ONE_PLAYER_X : CURSOR_TWO_PLAYERS_X) - SCREEN_CENTER_X));
    bios_drawVLcs(cursorPath);
}

static void drawGetReadyScreen(void)
{
    bios_setIntensity(ROOM_INTENSITY);
    drawRoomVectors(roomVectorLists[TITLESCREEN_ROOM_INDEX], roomVectorListEnds[TITLESCREEN_ROOM_INDEX]);

    bios_setIntensity(OBJECT_INTENSITY);
    drawDrops();

    bios_setIntensity(TEXT_INTENSITY);
    drawText(gameData_currentPlayerData->playerNumber == PLAYER_ONE ? res_string_getReadyPlayerOne : res_string_getReadyPlayerTwo,
             GET_READY_X, GET_READY_ROW);
}

// The wipe transition: the room appears chain by chain in the original wipe's steps, which reveal
// its 32 lines of strips (gameData_transitionCurrentLine of them so far, main.c): as many chains,
// in the order the original draws the room, as lines are revealed of the 32
#define WIPE_LINES                  32
#define WIPE_LINES_SHIFT            5

static void drawWipeTransition(void)
{
    dl_u8 roomNumber = gameData_transitionRoomNumber;
    const dl_s8* end;
    dl_u8 chainsShown;

    // (only a chamber is ever wiped to: the title and get ready screens come after the plain
    // transition)
    if (roomNumber >= NUM_ROOMS || gameData_transitionCurrentLine == 0)
    {
        return;
    }
    chainsShown = (dl_u8)(((dl_u16)roomVectorChainCounts[roomNumber] * gameData_transitionCurrentLine + WIPE_LINES - 1)
                          >> WIPE_LINES_SHIFT);

    // where the shown chains end: each is a run, after its header
    end = roomVectorLists[roomNumber];
    while (chainsShown--)
    {
        end += CHAIN_HEADER_BYTES + RUN_HEADER_BYTES + ((dl_u8)end[CHAIN_HEADER_BYTES] + 1) * LINE_BYTES;
    }

    bios_setIntensity(ROOM_INTENSITY);
    drawRoomVectors(roomVectorLists[roomNumber], end);
}

void drawing_drawFrame(void)
{
    dl_u8 roomNumber = gameData_currentRoom->roomNumber;

    if (roomNumber < NUM_ROOMS)
    {
        drawChamber(roomNumber);
    }
    else if (roomNumber == TITLESCREEN_ROOM_INDEX)
    {
        drawTitleScreen();
    }
    else if (roomNumber == GET_READY_ROOM_INDEX)
    {
        drawGetReadyScreen();
    }
    else if (roomNumber == WIPE_TRANSITION_ROOM_INDEX)
    {
        drawWipeTransition();
    }
    // the other transition (to the get ready screen, and after it) shows a blank screen
}
