// Ball events: works out, for each chamber with the bouncing ball, the answers the ball's two
// terrain tests give, so that the Vectrex port can look them up instead of testing the
// background (game_vectrex/ball.c).
//
// The ball doesn't depend on the player or on random numbers: Ball_Init starts it at the same
// place and speed whenever the player enters its chamber, and from then on it moves by its own
// physics against the chamber's background, which never changes. Its fall state counter is not
// reset when it respawns, so the cycles after the first can differ from it; but the whole ball
// (all its variables) comes back to the state Ball_Init gives it after a number of updates (the
// period), and from there everything repeats. Within a period, the only things the ball learns
// from the background are when its ground test says it has landed and when its wall test says
// it has hit a wall, and those are what this tool writes down.
//
// This runs the repository's own ball.c and physics_utils.c (game_8bit), unchanged, against each
// chamber's clean background (as vectrex_exporter writes it), with the terrain test wrapped so
// that each call's answer is recorded (ball.c is compiled with
// -DtestTerrainCollision=recordedTerrainTest).
//
// Writes ball_events.h and ball_events.c:
//   BallEvents      a chamber's period (in updates) and its two lists of update numbers within
//                   the period (counted from 0, the first update after Ball_Init): those on
//                   which the ground test touches terrain, and those on which the wall test does,
//                   each list ending with BALL_EVENTS_END
//   ballEventsByRoom  each chamber's BallEvents, NULL for the chambers without the ball
//
// Usage:  ball_events <clean_backgrounds.bin> <output folder>
//
// Build (from the repository root, in WSL or with any C compiler; resources.c is the one
// vectrex_exporter writes, for the list of rooms with the ball):
//   gcc -O1 -std=gnu11 -w -Igame_8bit -I<generated folder>
//       -DtestTerrainCollision=recordedTerrainTest -c game_8bit/ball.c -o ball.o
//   gcc -O1 -std=gnu11 -w -Igame_8bit -I<generated folder>
//       -o ball_events platforms/vectrex/tools/ball_events.c ball.o game_8bit/physics_utils.c
//       <generated folder>/resources.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_types.h"
#include "base_defines.h"
#include "ball.h"
#include "physics_utils.h"

#define CLEAN_BACKGROUND_SIZE   (FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT)
#define CHAMBER_COUNT           NUM_ROOMS
#define LONGEST_PERIOD          20000   // updates; a ball that doesn't repeat by then is an error
#define MOST_EVENTS             1000    // of each kind in a period
#define BALL_EVENTS_END         0xffff  // ends each list (no update number in a period reaches it)

// ball.c's variables
extern dl_u8 ballData_enabled;
extern dl_u8 ballData_state;
extern dl_u16 ballData_x;
extern dl_u16 ballData_y;
extern dl_u16 ballData_speedx;
extern dl_u16 ballData_speedy;
extern dl_u8 ballData_fallStateCounter;
extern const dl_u16 ballGroundCollisionMasks[4];
extern const dl_u16 ballWideCollisionMasks[4];

// What game_8bit's physics_utils.c needs: the background it tests
dl_u8* gameData_cleanBackground;

// The ball's whole state: when it is the same as after Ball_Init, the ball repeats from there
typedef struct
{
    dl_u8 enabled;
    dl_u8 state;
    dl_u16 x;
    dl_u16 y;
    dl_u16 speedX;
    dl_u16 speedY;
    dl_u8 fallStateCounter;
} BallState;

// The update being recorded, and the updates on which each test touched terrain
static int currentUpdate;
static int groundEvents[MOST_EVENTS];
static int groundEventCount;
static int wallEvents[MOST_EVENTS];
static int wallEventCount;

static void fail(const char* message)
{
    fprintf(stderr, "ball_events: %s\n", message);
    exit(1);
}

static void addEvent(int* events, int* eventCount)
{
    if (*eventCount == MOST_EVENTS)
    {
        fail("too many ball events in a period");
    }
    // a test is made at most once an update, so each update is listed once at most
    events[(*eventCount)++] = currentUpdate;
}

// ball.c calls this in place of testTerrainCollision: the real test, with its answer recorded
dl_u8 recordedTerrainTest(dl_u16 x, dl_u16 y, dl_u16 yOffset, const dl_u16* objectCollisionMasks)
{
    dl_u8 result = testTerrainCollision(x, y, yOffset, objectCollisionMasks);

    if (TOUCHES_TERRAIN(result))
    {
        if (objectCollisionMasks == ballGroundCollisionMasks)
        {
            addEvent(groundEvents, &groundEventCount);
        }
        else if (objectCollisionMasks == ballWideCollisionMasks)
        {
            addEvent(wallEvents, &wallEventCount);
        }
        else
        {
            fail("the ball made a terrain test this tool doesn't know");
        }
    }
    return result;
}

static BallState ballState(void)
{
    BallState state;

    memset(&state, 0, sizeof(state));
    state.enabled = ballData_enabled;
    state.state = ballData_state;
    state.x = ballData_x;
    state.y = ballData_y;
    state.speedX = ballData_speedx;
    state.speedY = ballData_speedy;
    state.fallStateCounter = ballData_fallStateCounter;
    return state;
}

static FILE* openOutput(const char* folder, const char* name)
{
    char path[1024];
    FILE* file;

    snprintf(path, sizeof(path), "%s/%s", folder, name);
    file = fopen(path, "w");
    if (file == NULL)
    {
        fail("can't write the output");
    }
    return file;
}

static void writeList(FILE* source, int room, const char* kind, const int* events, int eventCount)
{
    int eventLoop;

    fprintf(source, "static const dl_u16 room%d_%sEvents[%d] = { ", room, kind, eventCount + 1);
    for (eventLoop = 0; eventLoop < eventCount; eventLoop++)
    {
        fprintf(source, "%d, ", events[eventLoop]);
    }
    fprintf(source, "BALL_EVENTS_END };\n");
}

int main(int argumentCount, char** arguments)
{
    static dl_u8 cleanBackgrounds[CHAMBER_COUNT][CLEAN_BACKGROUND_SIZE];
    dl_u8 hasBall[CHAMBER_COUNT];
    FILE* backgroundsFile;
    FILE* header;
    FILE* source;
    int room;

    if (argumentCount != 3)
    {
        fail("usage: ball_events <clean_backgrounds.bin> <output folder>");
    }
    backgroundsFile = fopen(arguments[1], "rb");
    // the file starts with the chambers' backgrounds, 0 to 9
    if (backgroundsFile == NULL ||
        fread(cleanBackgrounds, CLEAN_BACKGROUND_SIZE, CHAMBER_COUNT, backgroundsFile) != CHAMBER_COUNT)
    {
        fail("can't read the clean backgrounds");
    }
    fclose(backgroundsFile);

    header = openOutput(arguments[2], "ball_events.h");
    fprintf(header, "// Generated by tools/ball_events.c from the clean backgrounds. Do not edit.\n\n");
    fprintf(header, "#ifndef BALL_EVENTS_INCLUDE_H\n#define BALL_EVENTS_INCLUDE_H\n\n#include \"base_types.h\"\n\n");
    fprintf(header, "// Ends each list of update numbers\n#define BALL_EVENTS_END 0x%x\n\n", BALL_EVENTS_END);
    fprintf(header, "// A chamber's ball: after period updates (counted from Ball_Init) it is as Ball_Init left it,\n");
    fprintf(header, "// and repeats. groundEvents: the updates within the period on which its ground test touches\n");
    fprintf(header, "// terrain (it lands); wallEvents: those on which its wall test does (it goes back to the start).\n");
    fprintf(header, "typedef struct\n{\n    dl_u16 period;\n    const dl_u16* groundEvents;\n    const dl_u16* wallEvents;\n} BallEvents;\n\n");
    fprintf(header, "// for each chamber, NULL for those without the ball\n");
    fprintf(header, "extern const BallEvents* const ballEventsByRoom[%d];\n\n#endif\n", CHAMBER_COUNT);
    fclose(header);

    source = openOutput(arguments[2], "ball_events.c");
    fprintf(source, "// Generated by tools/ball_events.c from the clean backgrounds. Do not edit.\n\n#include \"ball_events.h\"\n\n");
    for (room = 0; room < CHAMBER_COUNT; room++)
    {
        BallState startState;
        BallState state;
        int period = 0;

        gameData_cleanBackground = cleanBackgrounds[room];
        Ball_Init((dl_u8)room);
        hasBall[room] = ballData_enabled;
        if (!ballData_enabled)
        {
            continue;
        }

        // run the ball until it is back in the state Ball_Init left it in
        startState = ballState();
        groundEventCount = 0;
        wallEventCount = 0;
        for (currentUpdate = 0; currentUpdate < LONGEST_PERIOD; currentUpdate++)
        {
            Ball_Update();
            state = ballState();
            if (memcmp(&state, &startState, sizeof(state)) == 0)
            {
                period = currentUpdate + 1;
                break;
            }
        }
        if (period == 0)
        {
            fail("a ball doesn't repeat");
        }

        writeList(source, room, "ground", groundEvents, groundEventCount);
        writeList(source, room, "wall", wallEvents, wallEventCount);
        fprintf(source, "static const BallEvents room%d_ballEvents = { %d, room%d_groundEvents, room%d_wallEvents };\n\n",
                room, period, room, room);
        printf("ball events: chamber %d, period %d updates, %d landings, %d wall hits\n",
               room, period, groundEventCount, wallEventCount);
    }

    fprintf(source, "const BallEvents* const ballEventsByRoom[%d] =\n{\n", CHAMBER_COUNT);
    for (room = 0; room < CHAMBER_COUNT; room++)
    {
        if (hasBall[room])
        {
            fprintf(source, "    &room%d_ballEvents,\n", room);
        }
        else
        {
            fprintf(source, "    NULL,\n");
        }
    }
    fprintf(source, "};\n");
    fclose(source);
    return 0;
}
