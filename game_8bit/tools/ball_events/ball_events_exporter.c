// Makes game_8bit's ball event table (ball_events.c and ball_events.h) from the Downland rom.
//
// The ball doesn't depend on the player or on random numbers. Ball_Init starts it at the same
// place and speed whenever the player enters its chamber. From then on it moves by its own
// physics against the chamber's background, which never changes. After a number of updates
// (the period) the whole ball is back in the state Ball_Init gave it, and everything repeats.
// Within a period, the only things the ball learns from the background are when its ground
// test says it has landed and when its wall test says it has hit a wall. This tool writes
// those down, and game_8bit's ball.c looks them up instead of testing the background.
//
// It runs the full game's ball (game/ball.c and game/physics_utils.c) against each chamber's
// clean background. ball.c is compiled on its own with its terrain test renamed, so that each
// of its tests goes through recordedTerrainTest, which writes the answer down.
//
// Usage:  ball_events_exporter <downland.rom> <game_8bit folder>
//
// Build (from the repository root, with MSYS2's mingw64 gcc or any C compiler):
//   gcc -O1 -std=gnu11 -w -Igame -DDISABLE_INTERNAL_DRAWING -DtestTerrainCollision=recordedTerrainTest
//       -c game/ball.c -o ball.o
//   gcc -O1 -std=gnu11 -w -Igame -o ball_events_exporter game_8bit/tools/ball_events/ball_events_exporter.c
//       ball.o game/physics_utils.c game/resource_loader_buffer.c game/draw_utils.c game/dl_rand.c
//       game/checksum_utils.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_types.h"
#include "base_defines.h"
#include "resource_types.h"
#include "resource_loader_buffer.h"
#include "draw_utils.h"
#include "ball.h"
#include "physics_utils.h"

#define CLEAN_BACKGROUND_SIZE   (FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT)
#define LONGEST_PERIOD          20000   // updates. A ball that doesn't repeat by then is an error.
#define MOST_EVENTS             1000    // of each kind in a period
#define BALL_EVENTS_END         0xffff  // ends each list. No update number in a period reaches it.

// ball.c's two sensors
extern dl_u16 ballGroundCollisionMasks[4];
extern dl_u16 ballWideCollisionMasks[4];

// What the game core needs from a platform
void* dl_alloc(dl_u32 size)
{
    return malloc(size);
}

void dl_memset(void* source, dl_u8 value, dl_u16 count)
{
    memset(source, value, count);
}

void dl_memcpy(void* destination, const void* source, dl_u16 count)
{
    memcpy(destination, source, count);
}

// The ball's whole state. When it's the same as after Ball_Init, the ball repeats from there.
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

// the update being recorded, and the updates on which each test touched terrain
static int currentUpdate;
static int groundEvents[MOST_EVENTS];
static int groundEventCount;
static int wallEvents[MOST_EVENTS];
static int wallEventCount;

static void fail(const char* message)
{
    fprintf(stderr, "ball_events_exporter: %s\n", message);
    exit(1);
}

static void addEvent(int* events, int* eventCount)
{
    if (*eventCount == MOST_EVENTS)
    {
        fail("too many ball events in a period");
    }

    // each test is made at most once an update, so each update is listed once at most
    events[*eventCount] = currentUpdate;
    (*eventCount)++;
}

// ball.c calls this in place of testTerrainCollision: the real test, with its answer written down
dl_u8 recordedTerrainTest(dl_u16 x,
                          dl_u16 y,
                          dl_u16 yOffset,
                          const dl_u16* objectCollisionMasks,
                          const dl_u8* cleanBackground)
{
    dl_u8 result = testTerrainCollision(x, y, yOffset, objectCollisionMasks, cleanBackground);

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

static BallState ballState(const BallData* ballData)
{
    BallState state;

    memset(&state, 0, sizeof(state));
    state.enabled = ballData->enabled;
    state.state = ballData->state;
    state.x = ballData->x;
    state.y = ballData->y;
    state.speedX = ballData->speedx;
    state.speedY = ballData->speedy;
    state.fallStateCounter = ballData->fallStateCounter;
    return state;
}

static FILE* openOutput(const char* folder, const char* fileName)
{
    char path[1024];
    FILE* file;

    snprintf(path, sizeof(path), "%s/%s", folder, fileName);
    file = fopen(path, "wb");
    if (file == NULL)
    {
        fail("can't write an output file");
    }
    return file;
}

static void writeHeader(const char* folder)
{
    FILE* header = openOutput(folder, "ball_events.h");

    fprintf(header, "// Generated by tools/ball_events/ball_events_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(header, "#ifndef BALL_EVENTS_INCLUDE_H\n#define BALL_EVENTS_INCLUDE_H\n\n#include \"base_types.h\"\n\n");
    fprintf(header, "// ends each list of update numbers\n#define BALL_EVENTS_END 0x%x\n\n", BALL_EVENTS_END);
    fprintf(header, "// A chamber's ball. After period updates (counted from Ball_Init) it's as Ball_Init left it,\n");
    fprintf(header, "// and it repeats. groundEvents: the updates within the period on which its ground test touches\n");
    fprintf(header, "// terrain (it lands). wallEvents: those on which its wall test does (it goes back to the start).\n");
    fprintf(header, "typedef struct\n{\n    dl_u16 period;\n    const dl_u16* groundEvents;\n    const dl_u16* wallEvents;\n} BallEvents;\n\n");
    fprintf(header, "// for each chamber, NULL for those without the ball\n");
    fprintf(header, "extern const BallEvents* const ballEventsByRoom[%d];\n\n#endif\n", NUM_ROOMS);
    fclose(header);
}

static void writeList(FILE* source, int room, const char* kind, const int* events, int eventCount)
{
    int loop;

    fprintf(source, "static const dl_u16 room%d_%sEvents[%d] = { ", room, kind, eventCount + 1);
    for (loop = 0; loop < eventCount; loop++)
    {
        fprintf(source, "%d, ", events[loop]);
    }
    fprintf(source, "BALL_EVENTS_END };\n");
}

static void writeSource(const Resources* resources, const char* folder)
{
    FILE* source = openOutput(folder, "ball_events.c");
    static dl_u8 cleanBackground[CLEAN_BACKGROUND_SIZE];
    dl_u8 hasBall[NUM_ROOMS];
    BallData ballData;
    BallState startState;
    BallState state;
    int period;
    int room;

    fprintf(source, "// Generated by tools/ball_events/ball_events_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(source, "#include \"ball_events.h\"\n\n");

    for (room = 0; room < NUM_ROOMS; room++)
    {
        memset(&ballData, 0, sizeof(ballData));
        Ball_Init(&ballData, (dl_u8)room, resources);
        hasBall[room] = ballData.enabled;
        if (!ballData.enabled)
        {
            continue;
        }

        memset(cleanBackground, 0, CLEAN_BACKGROUND_SIZE);
        drawBackground(&resources->roomResources[room].backgroundDrawData, resources, cleanBackground);

        // run the ball until it's back in the state Ball_Init left it in
        startState = ballState(&ballData);
        groundEventCount = 0;
        wallEventCount = 0;
        period = 0;
        for (currentUpdate = 0; currentUpdate < LONGEST_PERIOD; currentUpdate++)
        {
            Ball_Update(&ballData, NULL, cleanBackground);
            state = ballState(&ballData);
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
        printf("chamber %d: period %d updates, %d landings, %d wall hits\n",
               room, period, groundEventCount, wallEventCount);
    }

    fprintf(source, "const BallEvents* const ballEventsByRoom[%d] =\n{\n", NUM_ROOMS);
    for (room = 0; room < NUM_ROOMS; room++)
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
}

int main(int argumentCount, char** arguments)
{
    static dl_u8 rom[DOWNLAND_ROM_SIZE];
    Resources resources;
    FILE* romFile;

    if (argumentCount != 3)
    {
        fail("usage: ball_events_exporter <downland.rom> <game_8bit folder>");
    }

    romFile = fopen(arguments[1], "rb");
    if (romFile == NULL || fread(rom, 1, DOWNLAND_ROM_SIZE, romFile) != DOWNLAND_ROM_SIZE)
    {
        fail("can't read the Downland rom");
    }
    fclose(romFile);

    if (!ResourceLoaderBuffer_Init(rom, DOWNLAND_ROM_SIZE, &resources))
    {
        fail("the rom is not the Downland V1.1 rom");
    }

    writeHeader(arguments[2]);
    writeSource(&resources, arguments[2]);
    return 0;
}
