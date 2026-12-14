// Makes game_8bit's drop fall table (drop_falls.c and drop_falls.h) from the Downland rom.
//
// How far a drop falls depends only on the screen and the point it spawns at, so the table holds,
// for each screen and each of its spawn areas, how many updates a drop from each point falls
// before the update it lands on. With DROP_FALL_TABLE defined, drops_manager.c counts those
// down instead of testing the clean background on every update.
//
// The title and get ready screens' text is part of their clean backgrounds, so drops land on it,
// and the table covers that too.
//
// Usage:  drop_falls_exporter <downland.rom> <game_8bit folder>
//
// Build (from the repository root, in WSL or with any C compiler):
//   gcc -O1 -std=gnu11 -w -Igame -o drop_falls_exporter game_8bit/tools/drop_falls/drop_falls_exporter.c
//       game/resource_loader_buffer.c game/draw_utils.c game/dl_rand.c game/checksum_utils.c

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "base_types.h"
#include "base_defines.h"
#include "resource_types.h"
#include "resource_loader_buffer.h"
#include "draw_utils.h"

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

#define CLEAN_BACKGROUND_SIZE       (FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT)
#define SCREEN_COUNT                (GET_READY_ROOM_INDEX + 1)  // indexed by room number
#define GET_READY_TEXT_LOCATION     0x0b66

// A drop's life, as drops_manager.c runs it (initDrop, wiggleDrop and the falling part of
// DropsManager_Update): it spawns at a point, moves a pixel to the left if a rope is under it,
// wiggles, then falls two rows an update, testing the background 6 and 7 rows below it (through
// the collision mask for its x) before each move, until it touches terrain. Ropes don't stop it.
#define DROP_WIGGLE_START_TIME      0xa8
#define DROP_WIGGLE_UP_SPEED        0xff80
#define DROP_WIGGLE_DOWN_SPEED      0x80
#define DROP_FALL_SPEED             0x200
#define DROP_SPAWN_POINT_SPACING    8
#define DROP_ROPE_TEST_X            4
#define DROP_ROPE_TEST_Y            6
#define DROP_LANDING_TEST_OFFSET    (FRAMEBUFFER_PITCH * 6)
#define DROP_FALL_UPDATES_LIMIT     255         // a fall must fit in a byte
#define EVEN_X_MASK                 0xfe
#define PIXEL_LOW_BITS              0x55        // 01010101b, the low bit of each 2-bit pixel
#define PIXEL_HIGH_BITS             0xaa        // 10101010b, the high bit of each 2-bit pixel

static const dl_u8 dropCollisionMasks[4] = { 0xf0, 0x3c, 0x0f, 0x03 };
static const dl_u8 dropPixelMasks[4] = { 0xc0, 0x30, 0x0c, 0x03 };

static const char* screenNames[SCREEN_COUNT] =
{
    "chamber0", "chamber1", "chamber2", "chamber3", "chamber4",
    "chamber5", "chamber6", "chamber7", "chamber8", "chamber9",
    "titleScreen", NULL, NULL, "getReadyScreen",
};

static void fail(const char* message)
{
    fprintf(stderr, "drop_falls_exporter: %s\n", message);
    exit(1);
}

static FILE* openOutput(const char* folder, const char* fileName)
{
    char path[1024];
    FILE* file;

    snprintf(path, sizeof(path), "%s/%s", folder, fileName);
    file = fopen(path, "w");
    if (file == NULL)
    {
        fail("can't write an output file");
    }
    return file;
}

// the clean background the game collides with on a screen, text included
static void drawCleanBackground(const Resources* resources, int screen, dl_u8* background)
{
    memset(background, 0, CLEAN_BACKGROUND_SIZE);

    if (screen == GET_READY_ROOM_INDEX)
    {
        // the title screen's background with the get ready text
        drawBackground(&resources->roomResources[TITLESCREEN_ROOM_INDEX].backgroundDrawData, resources, background);
        drawText(resources->text_getReadyPlayerOne, resources->characterFont, background, GET_READY_TEXT_LOCATION);
        return;
    }

    drawBackground(&resources->roomResources[screen].backgroundDrawData, resources, background);
    if (screen == TITLESCREEN_ROOM_INDEX)
    {
        drawText(resources->text_downland, resources->characterFont, background, 0x03c9);
        drawText(resources->text_writtenBy, resources->characterFont, background, 0x050a);
        drawText(resources->text_michaelAichlmayer, resources->characterFont, background, 0x0647);
        drawText(resources->text_copyright1983, resources->characterFont, background, 0x0789);
        drawText(resources->text_spectralAssociates, resources->characterFont, background, 0x08c6);
        drawText(resources->text_licensedTo, resources->characterFont, background, 0x0a0a);
        drawText(resources->text_tandyCorporation, resources->characterFont, background, 0x0b47);
        drawText(resources->text_allRightsReserved, resources->characterFont, background, 0x0c86);
        drawText(resources->text_onePlayer, resources->characterFont, background, 0x0f05);
        drawText(resources->text_twoPlayer, resources->characterFont, background, 0x0f11);
        drawText(resources->text_highScore, resources->characterFont, background, 0x118b);
        drawText(resources->text_playerOne, resources->characterFont, background, 0x1406);
        drawText(resources->text_playerTwo, resources->characterFont, background, 0x1546);
    }
}

static dl_u8 readBackground(const dl_u8* background, int location)
{
    if (location < 0 || location >= CLEAN_BACKGROUND_SIZE)
    {
        fail("a drop reads outside the clean background");
    }
    return background[location];
}

// terrain is pixel value 01. Rope pixels hold other values.
static int touchesTerrain(dl_u8 pixelData)
{
    dl_u8 pixelBitsSwapped = (dl_u8)(((pixelData & PIXEL_LOW_BITS) << 1) | ((pixelData & PIXEL_HIGH_BITS) >> 1));

    return ((pixelBitsSwapped ^ pixelData) & pixelData & PIXEL_LOW_BITS) != 0;
}

static dl_u16 wiggleSpeed(dl_u8 wiggleTimer)
{
    return (wiggleTimer & 2) ? DROP_WIGGLE_DOWN_SPEED : DROP_WIGGLE_UP_SPEED;
}

// the number of updates a drop from a spawn point falls before the update it lands on
static int dropFallUpdates(const dl_u8* background, const DropSpawnArea* area, int point, int evenX)
{
    dl_u8 dropX = (dl_u8)((dl_u8)(point * DROP_SPAWN_POINT_SPACING) + area->x);
    dl_u16 y = (dl_u16)(area->y << 8);
    dl_u8 wiggleTimer = DROP_WIGGLE_START_TIME;
    dl_u8 pixelMask;
    dl_u8 collisionMask;
    int fallUpdates;
    int location;

    if (evenX)
    {
        dropX &= EVEN_X_MASK;
    }

    pixelMask = dropPixelMasks[dropX & 3];
    if ((readBackground(background, GET_FRAMEBUFFER_LOCATION(dropX + DROP_ROPE_TEST_X, (y >> 8) + DROP_ROPE_TEST_Y)) & pixelMask) == pixelMask)
    {
        dropX--;
    }
    collisionMask = dropCollisionMasks[dropX & 3];

    // wiggling, from the update that spawns it until the timer turns positive
    do
    {
        wiggleTimer--;
        y = (dl_u16)(y + wiggleSpeed(wiggleTimer));
    }
    while ((dl_s8)wiggleTimer < 0);

    for (fallUpdates = 0; fallUpdates <= DROP_FALL_UPDATES_LIMIT; fallUpdates++)
    {
        location = GET_FRAMEBUFFER_LOCATION(dropX, y >> 8) + DROP_LANDING_TEST_OFFSET;

        if (touchesTerrain(readBackground(background, location) & collisionMask) ||
            touchesTerrain(readBackground(background, location + FRAMEBUFFER_PITCH) & collisionMask))
        {
            return fallUpdates;
        }
        y = (dl_u16)(y + DROP_FALL_SPEED);
    }

    fail("a drop never lands");
    return 0;
}

static void writeHeader(const char* folder)
{
    FILE* header = openOutput(folder, "drop_falls.h");

    fprintf(header, "// Generated by tools/drop_falls/drop_falls_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(header, "#ifndef DROP_FALLS_INCLUDE_H\n#define DROP_FALLS_INCLUDE_H\n\n#include \"base_types.h\"\n\n");
    fprintf(header, "// For each screen, by room number (chambers 0 to 9, the title screen, the get ready screen),\n");
    fprintf(header, "// each of its spawn areas: how many updates a drop from each spawn point falls before the\n");
    fprintf(header, "// update it lands on. First for the points with their x as it is, then with x made even\n");
    fprintf(header, "// (after three completions). The transition rooms have no drops.\n");
    fprintf(header, "#define DROP_FALLS_SCREEN_COUNT %d\n", SCREEN_COUNT);
    fprintf(header, "extern const dl_u8* const* const dropFallTables[DROP_FALLS_SCREEN_COUNT];\n\n#endif\n");
    fclose(header);
}

static void writeSource(const Resources* resources, const char* folder)
{
    FILE* source = openOutput(folder, "drop_falls.c");
    dl_u8 background[CLEAN_BACKGROUND_SIZE];
    int screenLoop;
    int areaLoop;
    int evenLoop;
    int pointLoop;

    fprintf(source, "// Generated by tools/drop_falls/drop_falls_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(source, "#include \"base_defines.h\"\n#include \"drop_falls.h\"\n\n#ifdef DROP_FALL_TABLE\n\n");

    for (screenLoop = 0; screenLoop < SCREEN_COUNT; screenLoop++)
    {
        const char* name = screenNames[screenLoop];
        // the get ready screen's drops spawn where the title screen's do
        int spawnScreen = screenLoop == GET_READY_ROOM_INDEX ? TITLESCREEN_ROOM_INDEX : screenLoop;
        const DropSpawnPositions* spawns;

        if (name == NULL)
        {
            continue;
        }

        spawns = &resources->roomResources[spawnScreen].dropSpawnPositions;
        drawCleanBackground(resources, screenLoop, background);

        for (areaLoop = 0; areaLoop < spawns->spawnAreasCount; areaLoop++)
        {
            const DropSpawnArea* area = &spawns->dropSpawnAreas[areaLoop];
            int pointCount = area->dropSpawnPointsCount + 1; // inclusive in the original

            fprintf(source, "static const dl_u8 %s_area%d[%d] = { ", name, areaLoop, pointCount * 2);
            for (evenLoop = 0; evenLoop < 2; evenLoop++)
            {
                for (pointLoop = 0; pointLoop < pointCount; pointLoop++)
                {
                    fprintf(source, "%d, ", dropFallUpdates(background, area, pointLoop, evenLoop));
                }
            }
            fprintf(source, "};\n");
        }

        fprintf(source, "static const dl_u8* const %s_areas[%d] = { ", name, spawns->spawnAreasCount);
        for (areaLoop = 0; areaLoop < spawns->spawnAreasCount; areaLoop++)
        {
            fprintf(source, "%s_area%d, ", name, areaLoop);
        }
        fprintf(source, "};\n\n");
    }

    fprintf(source, "const dl_u8* const* const dropFallTables[DROP_FALLS_SCREEN_COUNT] =\n{\n");
    for (screenLoop = 0; screenLoop < SCREEN_COUNT; screenLoop++)
    {
        if (screenNames[screenLoop] == NULL)
        {
            fprintf(source, "    NULL,\n");
        }
        else
        {
            fprintf(source, "    %s_areas,\n", screenNames[screenLoop]);
        }
    }
    fprintf(source, "};\n\n#endif\n");
    fclose(source);
}

int main(int argumentCount, char** arguments)
{
    static dl_u8 rom[DOWNLAND_ROM_SIZE];
    Resources resources;
    FILE* romFile;

    if (argumentCount != 3)
    {
        fail("usage: drop_falls_exporter <downland.rom> <game_8bit folder>");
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
