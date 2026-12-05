// Downland for the Vectrex: the frame loop, the controls, and what game_8bit needs from the
// platform.
//
// The game runs at 30 frames a second: the BIOS's frame timer is set to 50000 cycles of the
// 1.5MHz CPU, and each frame runs two ticks of the game (which was written for the Color
// Computer's 60Hz), then draws the room, the objects and the text.

#include "base_types.h"
#include "base_defines.h"
#include "game.h"
#include "game_data.h"
#include "joystick_data.h"
#include "dl_sound.h"
#include "dl_platform.h"
#include "string_utils.h"
#include "rooms/rooms.h"

#include "collision.h"
#include "drawing.h"
#include "sound.h"
#include "vectrex_bios.h"

#define SOLID_LINE_PATTERN          0xff

#define FRAME_CYCLES                50000
#define GAME_TICKS_PER_FRAME        2

// Joy_Digital reads the axes the mux settings name: joystick 1's x and y, not joystick 2's
#define JOY_MUX_1_X_AXIS            1
#define JOY_MUX_1_Y_AXIS            3
#define JOY_MUX_NOT_READ            0

// any of joystick 1's four buttons jumps (and starts the game on the title screen)
#define JOYSTICK_1_BUTTONS          0x0f

// how long a room transition waits (in game ticks) before the room appears
#define TRANSITION_DELAY            30

void dl_memset(void* source, dl_u8 value, dl_u16 count)
{
    dl_u8* destination = (dl_u8*)source;

    while (count--)
    {
        *destination++ = value;
    }
}

void updateScore(void)
{
    convertScoreToString(gameData_currentPlayerData->score, gameData_currentPlayerData->scoreString);
}

// The rooms' draw functions: the Vectrex draws every frame (drawing.c), so they only make the
// room's collision map the current one
void chamber_draw(dl_u8 roomNumber)
{
    collision_setScreen(roomNumber);
}

void titleScreen_draw(dl_u8 roomNumber)
{
    dl_u8 loop;

    UNUSED(roomNumber);
    collision_setScreen(TITLESCREEN_ROOM_INDEX);

    // the title screen's scores, turned into text once here rather than every frame
    for (loop = 0; loop < NUM_PLAYERS; loop++)
    {
        if (gameData_playerData[loop].score > gameData_highScore)
        {
            gameData_highScore = gameData_playerData[loop].score;
        }
        convertScoreToString(gameData_playerData[loop].score, gameData_playerData[loop].scoreString);
    }
    convertScoreToString(gameData_highScore, gameData_string_highScore);
}

void get_ready_room_draw(dl_u8 roomNumber)
{
    UNUSED(roomNumber);
    collision_setScreen(GET_READY_ROOM_INDEX);
}

// The transitions: a blank screen for a moment, then the room (the effects are still to come)
void transition_init(const Room* targetRoom)
{
    targetRoom->draw(gameData_transitionRoomNumber);
    gameData_transitionInitialDelay = TRANSITION_DELAY;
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

// The wipe transition, timed as the original's: a blank screen for TRANSITION_DELAY ticks, then a
// step every other tick, which reveals a line of each of the screen's strips (two lines every
// fourth step: 32 lines in 24 steps), with the screen wipe's sound from the first step. The
// drawing shows the room appearing as the lines are revealed (drawing.c).
#define WIPE_LINES                  32
#define WIPE_DOUBLE_STEP_EVERY      4

void wipe_transition_init(const Room* targetRoom)
{
    UNUSED(targetRoom);
    gameData_transitionInitialDelay = TRANSITION_DELAY;
    gameData_transitionCurrentLine = 0;
    gameData_transitionFrameDelay = 0;
}

void wipe_transition_update(Room* room)
{
    UNUSED(room);

    if (gameData_transitionInitialDelay)
    {
        gameData_transitionInitialDelay--;
        return;
    }

    // a step every other tick
    gameData_transitionFrameDelay ^= 1;
    if (gameData_transitionFrameDelay)
    {
        return;
    }

    if (gameData_transitionCurrentLine == 0)
    {
        Sound_Play(SOUND_SCREEN_TRANSITION, FALSE);
    }
    gameData_transitionCurrentLine = (dl_u8)(gameData_transitionCurrentLine +
                                             (gameData_transitionCurrentLine % WIPE_DOUBLE_STEP_EVERY == 0 ? 2 : 1));

    if (gameData_transitionCurrentLine == WIPE_LINES)
    {
        g_rooms[gameData_transitionRoomNumber]->draw(gameData_transitionRoomNumber);
        Game_EnterRoom(gameData_transitionRoomNumber);
    }
}

static void readControls(void)
{
    dl_u8 wasLeftDown = joystickState_leftDown;
    dl_u8 wasRightDown = joystickState_rightDown;
    dl_u8 wasUpDown = joystickState_upDown;
    dl_u8 wasDownDown = joystickState_downDown;
    dl_u8 wasJumpDown = joystickState_jumpDown;

    dl_u8 buttons = readButtonsHeld();

    bios_readJoystick();

    joystickState_leftDown = VEC_JOY_1_X < 0;
    joystickState_rightDown = VEC_JOY_1_X > 0;
    joystickState_upDown = VEC_JOY_1_Y > 0;
    joystickState_downDown = VEC_JOY_1_Y < 0;
    joystickState_jumpDown = (buttons & JOYSTICK_1_BUTTONS) != 0;

    joystickState_leftPressed = joystickState_leftDown && !wasLeftDown;
    joystickState_rightPressed = joystickState_rightDown && !wasRightDown;
    joystickState_upPressed = joystickState_upDown && !wasUpDown;
    joystickState_downPressed = joystickState_downDown && !wasDownDown;
    joystickState_jumpPressed = joystickState_jumpDown && !wasJumpDown;
}

// a press counts once: in the first of the frame's game ticks
static void clearPresses(void)
{
    joystickState_leftPressed = FALSE;
    joystickState_rightPressed = FALSE;
    joystickState_upPressed = FALSE;
    joystickState_downPressed = FALSE;
    joystickState_jumpPressed = FALSE;
}

int main(void)
{
    dl_u8 tickLoop;

    // Wait_Recal restarts the frame timer from here: low byte first
    VEC_REFRESH_LOW = (dl_u8)(FRAME_CYCLES & 0xff);
    VEC_REFRESH_HIGH = (dl_u8)(FRAME_CYCLES >> 8);

    VEC_JOY_MUX_1_X = JOY_MUX_1_X_AXIS;
    VEC_JOY_MUX_1_Y = JOY_MUX_1_Y_AXIS;
    VEC_JOY_MUX_2_X = JOY_MUX_NOT_READ;
    VEC_JOY_MUX_2_Y = JOY_MUX_NOT_READ;

    // the shapes drawn with Draw_VL_mode (those with moves: the key) in solid lines, like the
    // others; the BIOS leaves the pattern at $CC, which draws them dashed
    VEC_LINE_PATTERN = SOLID_LINE_PATTERN;

    // the BIOS's power-on tune may have left the sound chip playing
    sound_init();

    Game_Init();

    while (1)
    {
        bios_waitRecal();
        readControls();

        for (tickLoop = 0; tickLoop < GAME_TICKS_PER_FRAME; tickLoop++)
        {
            Game_Update();
            clearPresses();
            // the sound's first update of the frame comes after the first tick, so that an effect
            // the tick starts begins at once; the second is 25000 cycles later (sound.h)
            if (tickLoop == 0)
            {
                sound_firstUpdate();
            }
        }

        drawing_drawFrame();
        // the sound's second update, if the drawing ended before it was due
        sound_finishFrame();
    }

    return 0;
}
