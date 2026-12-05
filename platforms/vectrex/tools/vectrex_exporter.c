// Vectrex exporter: reads the Downland rom with the game core's resource loader (game/) and
// writes the data the Vectrex port builds from:
//
//   resources.c, resources.h  the tables game_8bit reads (res_...): strings, pickup positions,
//                             key doors, drop spawn areas, door positions. The same tables, in
//                             the same layout, as the Master System exporter writes; the rooms'
//                             background draw data is not used (the Vectrex draws the rooms
//                             from vector lists), so it is NULL.
//   clean_backgrounds.bin     the clean background of each screen (what the game's terrain
//                             collisions read): chambers 0 to 9, the title screen (with its
//                             text, which the drops land on) and the get ready screen, 6144
//                             bytes each, as the game draws them. tools/make_vectrex_data.py
//                             turns them into the tiled collision maps.
//   drop_falls.c, drop_falls.h  for each screen and each drop spawn point, how many updates a
//                             drop falls before it lands (see writeDropFalls).
//   player_sprites.bin        the player's sprite frames as the rom has them: 16 rows of 2 bytes
//                             (a bit a pixel, the high bit on the left) for each of the 10 frames
//                             (0 to 3 running right, 4 and 5 climbing, 6 to 9 running left).
//                             tools/make_vectrex_data.py traces their outlines.
//
// Usage:  vectrex_exporter <downland.rom> <output folder>
//
// Build (from the repository root, in WSL or with any C compiler):
//   gcc -O1 -std=gnu11 -w -Igame -o vectrex_exporter platforms/vectrex/tools/vectrex_exporter.c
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

#define TEXT_END                        0xff
#define KEY_DOOR_INDEX_COUNT            20
#define DOOR_ACTIVATION_OFFSET_COUNT    16
#define BALL_ROOM_LIST_SIZE             10
#define CLEAN_BACKGROUND_SIZE           (FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT)
#define CLEAN_BACKGROUND_COUNT          (NUM_ROOMS_PLUS_TITLESCREN + 1)
#define GET_READY_TEXT_LOCATION         0x0b66
#define GET_READY_SCREEN                (CLEAN_BACKGROUND_COUNT - 1)

static const char* roomNames[NUM_ROOMS_PLUS_TITLESCREN] =
{
    "chamber0", "chamber1", "chamber2", "chamber3", "chamber4",
    "chamber5", "chamber6", "chamber7", "chamber8", "chamber9",
    "titleScreen",
};

typedef struct
{
    const char* name;
    const dl_u8* text;
} NamedString;

static void fail(const char* message)
{
    fprintf(stderr, "vectrex_exporter: %s\n", message);
    exit(1);
}

static FILE* openOutput(const char* folder, const char* fileName, const char* mode)
{
    char path[1024];
    FILE* file;

    snprintf(path, sizeof(path), "%s/%s", folder, fileName);
    file = fopen(path, mode);
    if (file == NULL)
    {
        fail("can't write an output file");
    }
    return file;
}

static int stringLength(const dl_u8* text)
{
    int length = 0;

    while (text[length] != TEXT_END)
    {
        length++;
    }
    return length + 1;
}

static void writeByteList(FILE* file, const dl_u8* values, int count)
{
    for (int loop = 0; loop < count; loop++)
    {
        fprintf(file, "%d, ", values[loop]);
    }
}

static void writeResources(const Resources* resources, const char* folder)
{
    const NamedString strings[] =
    {
        { "downland", resources->text_downland },
        { "writtenBy", resources->text_writtenBy },
        { "michaelAichlmayer", resources->text_michaelAichlmayer },
        { "copyright1983", resources->text_copyright1983 },
        { "spectralAssociates", resources->text_spectralAssociates },
        { "licensedTo", resources->text_licensedTo },
        { "tandyCorporation", resources->text_tandyCorporation },
        { "allRightsReserved", resources->text_allRightsReserved },
        { "onePlayer", resources->text_onePlayer },
        { "twoPlayer", resources->text_twoPlayer },
        { "highScore", resources->text_highScore },
        { "playerOne", resources->text_playerOne },
        { "playerTwo", resources->text_playerTwo },
        { "pl1", resources->text_pl1 },
        { "pl2", resources->text_pl2 },
        { "getReadyPlayerOne", resources->text_getReadyPlayerOne },
        { "getReadyPlayerTwo", resources->text_getReadyPlayerTwo },
        { "chamber", resources->text_chamber },
    };
    const int stringCount = (int)(sizeof(strings) / sizeof(strings[0]));
    FILE* header = openOutput(folder, "resources.h", "w");
    FILE* source = openOutput(folder, "resources.c", "w");
    int ballRoomCount = 0;

    fprintf(header, "// Generated by tools/vectrex_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(header, "#ifndef RESOURCES_HEADER_INCLUDE_H\n#define RESOURCES_HEADER_INCLUDE_H\n\n");
    fprintf(header, "#include \"base_types.h\"\n#include \"resource_types.h\"\n\n");

    fprintf(source, "// Generated by tools/vectrex_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(source, "#include \"base_types.h\"\n#include \"resource_types.h\"\n\n");

    // the strings, in the game's character codes, ending with $FF
    for (int loop = 0; loop < stringCount; loop++)
    {
        int length = stringLength(strings[loop].text);

        fprintf(header, "extern const dl_u8 res_string_%s[%d];\n", strings[loop].name, length);
        fprintf(source, "const dl_u8 res_string_%s[%d] = { ", strings[loop].name, length);
        writeByteList(source, strings[loop].text, length);
        fprintf(source, "};\n");
    }

    // pickup positions (y, x), five per room
    fprintf(header, "\nextern const PickupPosition res_roomPickupPositions[%d];\n", NUM_ROOMS * NUM_PICKUPS_PER_ROOM);
    fprintf(source, "\nconst PickupPosition res_roomPickupPositions[%d] =\n{\n", NUM_ROOMS * NUM_PICKUPS_PER_ROOM);
    for (int loop = 0; loop < NUM_ROOMS * NUM_PICKUPS_PER_ROOM; loop++)
    {
        fprintf(source, "    { %d, %d },\n", resources->roomPickupPositions[loop].y, resources->roomPickupPositions[loop].x);
    }
    fprintf(source, "};\n");

    fprintf(header, "extern const dl_u8 res_keyPickUpDoorIndexes[%d];\n", KEY_DOOR_INDEX_COUNT);
    fprintf(source, "\nconst dl_u8 res_keyPickUpDoorIndexes[%d] = { ", KEY_DOOR_INDEX_COUNT);
    writeByteList(source, resources->keyPickUpDoorIndexes, KEY_DOOR_INDEX_COUNT);
    fprintf(source, "};\n");

    fprintf(header, "extern const dl_u8 res_keyPickUpDoorIndexesHardMode[%d];\n", KEY_DOOR_INDEX_COUNT);
    fprintf(source, "const dl_u8 res_keyPickUpDoorIndexesHardMode[%d] = { ", KEY_DOOR_INDEX_COUNT);
    writeByteList(source, resources->keyPickUpDoorIndexesHardMode, KEY_DOOR_INDEX_COUNT);
    fprintf(source, "};\n");

    fprintf(header, "extern const dl_u8 res_offsetsToDoorsAlreadyActivated[%d];\n", DOOR_ACTIVATION_OFFSET_COUNT);
    fprintf(source, "const dl_u8 res_offsetsToDoorsAlreadyActivated[%d] = { ", DOOR_ACTIVATION_OFFSET_COUNT);
    writeByteList(source, resources->offsetsToDoorsAlreadyActivated, DOOR_ACTIVATION_OFFSET_COUNT);
    fprintf(source, "};\n");

    // the rooms with the bouncing ball, ending with $FF
    fprintf(header, "extern const dl_u8 res_roomsWithBouncingBall[%d];\n", BALL_ROOM_LIST_SIZE);
    fprintf(source, "const dl_u8 res_roomsWithBouncingBall[%d] = { ", BALL_ROOM_LIST_SIZE);
    while (resources->roomsWithBouncingBall[ballRoomCount] != TEXT_END)
    {
        fprintf(source, "%d, ", resources->roomsWithBouncingBall[ballRoomCount]);
        ballRoomCount++;
    }
    fprintf(source, "0xff };\n\n");

    // drop spawn areas (count, y, x) and doors, per room
    for (int roomLoop = 0; roomLoop < NUM_ROOMS_PLUS_TITLESCREN; roomLoop++)
    {
        const DropSpawnPositions* spawns = &resources->roomResources[roomLoop].dropSpawnPositions;

        fprintf(source, "static const DropSpawnArea %s_dropSpawnAreas[%d] =\n{\n", roomNames[roomLoop], spawns->spawnAreasCount);
        for (int loop = 0; loop < spawns->spawnAreasCount; loop++)
        {
            const DropSpawnArea* area = &spawns->dropSpawnAreas[loop];
            fprintf(source, "    { %d, %d, %d },\n", area->dropSpawnPointsCount, area->y, area->x);
        }
        fprintf(source, "};\n\n");
    }

    for (int roomLoop = 0; roomLoop < NUM_ROOMS; roomLoop++)
    {
        const DoorInfoData* doors = &resources->roomResources[roomLoop].doorInfoData;

        fprintf(source, "static const DoorInfo %s_doors[%d] =\n{\n", roomNames[roomLoop], doors->drawInfosCount);
        for (int loop = 0; loop < doors->drawInfosCount; loop++)
        {
            const DoorInfo* door = &doors->doorInfos[loop];
            fprintf(source, "    { %d, %d, %d, %d, %d, %d },\n", door->y, door->x, door->yLocationInNextRoom,
                    door->xLocationInNextRoom, door->nextRoomNumber, door->globalDoorIndex);
        }
        fprintf(source, "};\n\n");
    }

    fprintf(header, "\nextern const RoomResources res_roomResources[NUM_ROOMS_PLUS_TITLESCREN];\n\n#endif\n");
    fprintf(source, "const RoomResources res_roomResources[NUM_ROOMS_PLUS_TITLESCREN] =\n{\n");
    for (int roomLoop = 0; roomLoop < NUM_ROOMS_PLUS_TITLESCREN; roomLoop++)
    {
        fprintf(source, "    { NULL, { %d, %s_dropSpawnAreas }, ", resources->roomResources[roomLoop].dropSpawnPositions.spawnAreasCount,
                roomNames[roomLoop]);
        if (roomLoop < NUM_ROOMS)
        {
            fprintf(source, "{ %d, %s_doors } },\n", resources->roomResources[roomLoop].doorInfoData.drawInfosCount, roomNames[roomLoop]);
        }
        else
        {
            fprintf(source, "{ 0, NULL } },\n");
        }
    }
    fprintf(source, "};\n");

    fclose(header);
    fclose(source);
}

// Draws a screen's clean background: chambers 0 to 9, the title screen, then the get ready screen
static void drawCleanBackground(const Resources* resources, int screen, dl_u8* background)
{
    if (screen == GET_READY_SCREEN)
    {
        // the title screen's background with its text
        drawBackground(&resources->roomResources[TITLESCREEN_ROOM_INDEX].backgroundDrawData, resources, background);
        drawText(resources->text_getReadyPlayerOne, resources->characterFont, background, GET_READY_TEXT_LOCATION);
        return;
    }

    drawBackground(&resources->roomResources[screen].backgroundDrawData, resources, background);
    if (screen == TITLESCREEN_ROOM_INDEX)
    {
        // the title screen's text is part of its clean background: the drops land on it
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

static void writeCleanBackgrounds(const Resources* resources, const char* folder)
{
    FILE* file = openOutput(folder, "clean_backgrounds.bin", "wb");
    dl_u8 background[CLEAN_BACKGROUND_SIZE];

    for (int screenLoop = 0; screenLoop < CLEAN_BACKGROUND_COUNT; screenLoop++)
    {
        drawCleanBackground(resources, screenLoop, background);
        fwrite(background, 1, CLEAN_BACKGROUND_SIZE, file);
    }

    fclose(file);
}

// A drop's life, as game_8bit's drops_manager.c runs it (initDrop, wiggleDrop and the falling
// part of DropsManager_Update): it spawns at a point, moves a pixel to the left if a rope is under
// it, wiggles, then falls two rows an update, testing the background 6 and 7 rows below it
// (through the collision mask for its x) before each move, until it touches terrain. Ropes don't
// stop it.
#define DROP_WIGGLE_START_TIME      0xa8
#define DROP_WIGGLE_UP_SPEED        0xff80
#define DROP_WIGGLE_DOWN_SPEED      0x80
#define DROP_FALL_SPEED             0x200
#define DROP_SPAWN_POINT_SPACING    8
#define DROP_ROPE_TEST_X            4
#define DROP_ROPE_TEST_Y            6
#define DROP_LANDING_TEST_OFFSET    0xc0        // 6 rows down
#define DROP_FALL_UPDATES_LIMIT     255         // a fall must fit in a byte
#define PIXEL_LOW_BITS              0x55        // 01010101b, the low bit of each 2-bit pixel
#define PIXEL_HIGH_BITS             0xaa        // 10101010b, the high bit of each 2-bit pixel

static const dl_u8 dropCollisionMasks[4] = { 0xf0, 0x3c, 0x0f, 0x03 };
static const dl_u8 dropPixelMasks[4] = { 0xc0, 0x30, 0x0c, 0x03 };

static dl_u8 readBackground(const dl_u8* background, int location)
{
    if (location < 0 || location >= CLEAN_BACKGROUND_SIZE)
    {
        fail("a drop reads outside the clean background");
    }
    return background[location];
}

// Whether the pixels hold terrain (pixel value 01), as TerrainCollisionTest in the disassembly
// tests it. Rope pixels hold other values.
static int touchesTerrain(dl_u8 pixelData)
{
    dl_u8 pixelBitsSwapped = (dl_u8)(((pixelData & PIXEL_LOW_BITS) << 1) | ((pixelData & PIXEL_HIGH_BITS) >> 1));

    return ((pixelBitsSwapped ^ pixelData) & pixelData & PIXEL_LOW_BITS) != 0;
}

static dl_u16 wiggleSpeed(dl_u8 wiggleTimer)
{
    return (wiggleTimer & 2) == 0 ? DROP_WIGGLE_UP_SPEED : DROP_WIGGLE_DOWN_SPEED;
}

// The number of updates a drop from a spawn point falls before the update on which it lands
static int dropFallUpdates(const dl_u8* background, const DropSpawnArea* area, int point, int evenX)
{
    dl_u8 dropX = (dl_u8)((dl_u8)(point * DROP_SPAWN_POINT_SPACING) + area->x);
    dl_u16 y = (dl_u16)(area->y << 8);
    dl_u8 wiggleTimer = DROP_WIGGLE_START_TIME;
    dl_u8 pixelMask;
    dl_u8 collisionMask;

    if (evenX)
    {
        dropX &= 0xfe;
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

    for (int fallUpdates = 0; fallUpdates <= DROP_FALL_UPDATES_LIMIT; fallUpdates++)
    {
        int location = GET_FRAMEBUFFER_LOCATION(dropX, y >> 8) + DROP_LANDING_TEST_OFFSET;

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

// For each screen (chambers 0 to 9, the title screen and the get ready screen, which uses the
// title screen's spawn points), each of its spawn areas, a byte for each spawn point: how many
// updates a drop from it falls before it lands. Each area's bytes are for its points with their
// x as it is, then again with x made even (as the game does once completed three times).
static void writeDropFalls(const Resources* resources, const char* folder)
{
    FILE* header = openOutput(folder, "drop_falls.h", "w");
    FILE* source = openOutput(folder, "drop_falls.c", "w");
    dl_u8 background[CLEAN_BACKGROUND_SIZE];

    fprintf(header, "// Generated by tools/vectrex_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(header, "#ifndef DROP_FALLS_INCLUDE_H\n#define DROP_FALLS_INCLUDE_H\n\n#include \"base_types.h\"\n\n");
    fprintf(header, "// For each screen (chambers 0 to 9, the title screen, the get ready screen), each spawn area:\n");
    fprintf(header, "// how many updates a drop from each of its spawn points falls before the update it lands on,\n");
    fprintf(header, "// for the points with their x as it is, then with x made even (after three completions).\n");
    fprintf(header, "#define DROP_FALL_SCREEN_COUNT %d\n", CLEAN_BACKGROUND_COUNT);
    fprintf(header, "extern const dl_u8* const* const dropFallTables[DROP_FALL_SCREEN_COUNT];\n\n#endif\n");
    fclose(header);

    fprintf(source, "// Generated by tools/vectrex_exporter.c from the Downland rom. Do not edit.\n\n#include \"drop_falls.h\"\n\n");
    for (int screenLoop = 0; screenLoop < CLEAN_BACKGROUND_COUNT; screenLoop++)
    {
        int spawnScreen = screenLoop == GET_READY_SCREEN ? TITLESCREEN_ROOM_INDEX : screenLoop;
        const DropSpawnPositions* spawns = &resources->roomResources[spawnScreen].dropSpawnPositions;

        drawCleanBackground(resources, screenLoop, background);
        for (int areaLoop = 0; areaLoop < spawns->spawnAreasCount; areaLoop++)
        {
            const DropSpawnArea* area = &spawns->dropSpawnAreas[areaLoop];
            int pointCount = area->dropSpawnPointsCount + 1;   // inclusive in the original

            fprintf(source, "static const dl_u8 screen%d_area%d[%d] = { ", screenLoop, areaLoop, pointCount * 2);
            for (int evenLoop = 0; evenLoop < 2; evenLoop++)
            {
                for (int pointLoop = 0; pointLoop < pointCount; pointLoop++)
                {
                    fprintf(source, "%d, ", dropFallUpdates(background, area, pointLoop, evenLoop));
                }
            }
            fprintf(source, "};\n");
        }
        fprintf(source, "static const dl_u8* const screen%d_areas[%d] = { ", screenLoop, spawns->spawnAreasCount);
        for (int areaLoop = 0; areaLoop < spawns->spawnAreasCount; areaLoop++)
        {
            fprintf(source, "screen%d_area%d, ", screenLoop, areaLoop);
        }
        fprintf(source, "};\n\n");
    }
    fprintf(source, "const dl_u8* const* const dropFallTables[DROP_FALL_SCREEN_COUNT] =\n{\n");
    for (int screenLoop = 0; screenLoop < CLEAN_BACKGROUND_COUNT; screenLoop++)
    {
        fprintf(source, "    screen%d_areas,\n", screenLoop);
    }
    fprintf(source, "};\n");
    fclose(source);
}

static void writePlayerSprites(const Resources* resources, const char* folder)
{
    FILE* file = openOutput(folder, "player_sprites.bin", "wb");

    fwrite(resources->sprites_player, 1, PLAYER_SPRITE_BYTES_PER_ROW * PLAYER_SPRITE_ROWS * PLAYER_SPRITE_COUNT, file);
    fclose(file);
}

int main(int argumentCount, char** arguments)
{
    static dl_u8 rom[DOWNLAND_ROM_SIZE];
    Resources resources;
    FILE* romFile;

    if (argumentCount != 3)
    {
        fail("usage: vectrex_exporter <downland.rom> <output folder>");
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

    writeResources(&resources, arguments[2]);
    writeCleanBackgrounds(&resources, arguments[2]);
    writeDropFalls(&resources, arguments[2]);
    writePlayerSprites(&resources, arguments[2]);
    return 0;
}
