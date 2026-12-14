// Makes game_8bit's terrain tile set (terrain_tiles.c and terrain_tiles.h) from the Downland rom.
//
// The tile map ports (ColecoVision, SG-1000, MSX, Game Gear, Master System and NES) show each
// screen as a 32 x 24 map of 8 x 8 tiles, made by their DLExporter. With
// CLEAN_BACKGROUND_FROM_TILES defined, game_8bit reads terrain from the room's map instead of a
// 6 KB clean background, so it needs each tile's clean background bytes: 8 rows of a byte.
//
// This cuts the screens into tiles the way DLExporter does, so the tile numbers match the ports'
// maps, and keeps each tile's clean background bytes. It fails if a tile ever covers two
// different sets of bytes.
//
// Usage:  terrain_tiles_exporter <downland.rom> <game_8bit folder>
//
// Build (from the repository root, in WSL or with any C compiler):
//   gcc -O1 -std=gnu11 -w -Igame -o terrain_tiles_exporter game_8bit/tools/terrain_tiles/terrain_tiles_exporter.c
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
#define DISPLAY_IMAGE_SIZE          (FRAMEBUFFER_WIDTH * FRAMEBUFFER_HEIGHT)
#define TILE_WIDTH                  8
#define TILE_HEIGHT                 8
#define TILE_PIXEL_COUNT            (TILE_WIDTH * TILE_HEIGHT)
#define TILE_MAP_WIDTH              (FRAMEBUFFER_WIDTH / TILE_WIDTH)
#define TILE_MAP_HEIGHT             (FRAMEBUFFER_HEIGHT / TILE_HEIGHT)
#define MAXIMUM_TILE_COUNT          256         // the maps hold a byte a tile
#define BYTES_PER_ROW_LINE          16

// DLExporter's display colours, for its CrtColor_Blue
#define BLACK                       0x0
#define BLUE                        0x1
#define ORANGE                      0x2
#define WHITE                       0x3

static dl_u8 tileImages[MAXIMUM_TILE_COUNT][TILE_PIXEL_COUNT];
static dl_u8 terrainTiles[MAXIMUM_TILE_COUNT][TILE_HEIGHT];
static int tileCount;

static void fail(const char* message)
{
    fprintf(stderr, "terrain_tiles_exporter: %s\n", message);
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

// DLExporter's convert1bppImageTo8bppCrtEffectImage: a pixel a byte, as the ports' tiles are made.
// Each 2-bit pixel becomes two pixels of its colour, then pixels whose bits touch the next
// pixel's turn white, as the CRT shows them.
static void makeDisplayImage(const dl_u8* background, dl_u8* image)
{
    int y;
    int x;

    for (y = 0; y < FRAMEBUFFER_HEIGHT; y++)
    {
        dl_u8* imageRow = image + y * FRAMEBUFFER_WIDTH;

        for (x = 0; x < FRAMEBUFFER_WIDTH; x += 2)
        {
            int byteIndex = (y * FRAMEBUFFER_PITCH) + (x / 8);
            int bitOffset = 7 - (x % 8);
            dl_u8 firstBit = (background[byteIndex] >> bitOffset) & 1;
            dl_u8 secondBit = (background[byteIndex] >> (bitOffset - 1)) & 1;
            dl_u8 colour = BLACK;

            if (firstBit == 0 && secondBit == 1)
            {
                colour = BLUE;
            }
            else if (firstBit == 1 && secondBit == 0)
            {
                colour = ORANGE;
            }
            else if (firstBit == 1 && secondBit == 1)
            {
                colour = WHITE;
            }

            imageRow[x] = colour;
            imageRow[x + 1] = colour;
        }

        for (x = 0; x < FRAMEBUFFER_WIDTH; x += 2)
        {
            dl_u8 leftPixel = imageRow[x];
            dl_u8 rightPixel = imageRow[x + 1];

            if (rightPixel == BLUE && x < FRAMEBUFFER_WIDTH - 2)
            {
                dl_u8 nextPixel = imageRow[x + 2];
                if (nextPixel == ORANGE || nextPixel == WHITE)
                {
                    rightPixel = WHITE;
                    leftPixel = BLACK;
                }
            }
            else if (leftPixel == ORANGE && x >= 2)
            {
                dl_u8 previousPixel = imageRow[x - 1];
                if (previousPixel == BLUE || previousPixel == WHITE)
                {
                    leftPixel = WHITE;
                    rightPixel = BLACK;
                }
            }

            imageRow[x] = leftPixel;
            imageRow[x + 1] = rightPixel;
        }
    }
}

// DLExporter's appendTileToTileSet: a tile's number is where it first appears
static int findOrAddTile(const dl_u8* tileImage)
{
    int tileLoop;

    for (tileLoop = 0; tileLoop < tileCount; tileLoop++)
    {
        if (memcmp(tileImages[tileLoop], tileImage, TILE_PIXEL_COUNT) == 0)
        {
            return tileLoop;
        }
    }

    if (tileCount == MAXIMUM_TILE_COUNT)
    {
        fail("more tiles than a byte can number");
    }
    memcpy(tileImages[tileCount], tileImage, TILE_PIXEL_COUNT);
    tileCount++;
    return tileCount - 1;
}

// DLExporter's buildTileMap, keeping each tile's clean background bytes
static void addScreen(const dl_u8* background)
{
    static dl_u8 image[DISPLAY_IMAGE_SIZE];
    static int tileSeen[MAXIMUM_TILE_COUNT];
    dl_u8 tileImage[TILE_PIXEL_COUNT];
    int tileRow;
    int tileColumn;
    int rowLoop;
    int tile;

    makeDisplayImage(background, image);

    for (tileRow = 0; tileRow < TILE_MAP_HEIGHT; tileRow++)
    {
        for (tileColumn = 0; tileColumn < TILE_MAP_WIDTH; tileColumn++)
        {
            for (rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
            {
                memcpy(tileImage + rowLoop * TILE_WIDTH,
                       image + (tileRow * TILE_HEIGHT + rowLoop) * FRAMEBUFFER_WIDTH + tileColumn * TILE_WIDTH,
                       TILE_WIDTH);
            }

            tile = findOrAddTile(tileImage);

            for (rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
            {
                dl_u8 value = background[(tileRow * TILE_HEIGHT + rowLoop) * FRAMEBUFFER_PITCH + tileColumn];

                if (!tileSeen[tile])
                {
                    terrainTiles[tile][rowLoop] = value;
                }
                else if (terrainTiles[tile][rowLoop] != value)
                {
                    fail("a tile covers two different sets of clean background bytes");
                }
            }
            tileSeen[tile] = 1;
        }
    }
}

static void writeHeader(const char* folder)
{
    FILE* header = openOutput(folder, "terrain_tiles.h");

    fprintf(header, "// Generated by tools/terrain_tiles/terrain_tiles_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(header, "#ifndef TERRAIN_TILES_INCLUDE_H\n#define TERRAIN_TILES_INCLUDE_H\n\n#include \"base_types.h\"\n\n");
    fprintf(header, "// the terrain tile set, stored row by row instead of tile by tile:\n");
    fprintf(header, "// terrainTileRows[row][tile] is that row of the tile.\n");
    fprintf(header, "#define TERRAIN_TILE_HEIGHT %d\n", TILE_HEIGHT);
    fprintf(header, "#define TERRAIN_TILE_ROW_LENGTH %d // a byte for each tile\n", tileCount);
    fprintf(header, "extern const dl_u8 terrainTileRows[TERRAIN_TILE_HEIGHT][TERRAIN_TILE_ROW_LENGTH];\n\n#endif\n");
    fclose(header);
}

static void writeSource(const char* folder)
{
    FILE* source = openOutput(folder, "terrain_tiles.c");
    int tileLoop;
    int rowLoop;

    fprintf(source, "// Generated by tools/terrain_tiles/terrain_tiles_exporter.c from the Downland rom. Do not edit.\n\n");
    fprintf(source, "#include \"base_defines.h\"\n#include \"terrain_tiles.h\"\n\n#ifdef CLEAN_BACKGROUND_FROM_TILES\n\n");
    fprintf(source, "const dl_u8 terrainTileRows[TERRAIN_TILE_HEIGHT][TERRAIN_TILE_ROW_LENGTH] =\n{\n");
    for (rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
    {
        fprintf(source, "    // row %d\n    {", rowLoop);
        for (tileLoop = 0; tileLoop < tileCount; tileLoop++)
        {
            if (tileLoop % BYTES_PER_ROW_LINE == 0)
            {
                fprintf(source, "\n        ");
            }
            fprintf(source, "0x%02x, ", terrainTiles[tileLoop][rowLoop]);
        }
        fprintf(source, "\n    },\n");
    }
    fprintf(source, "};\n\n#endif\n");
    fclose(source);
}

int main(int argumentCount, char** arguments)
{
    static dl_u8 rom[DOWNLAND_ROM_SIZE];
    static dl_u8 background[CLEAN_BACKGROUND_SIZE];
    Resources resources;
    FILE* romFile;
    int screenLoop;

    if (argumentCount != 3)
    {
        fail("usage: terrain_tiles_exporter <downland.rom> <game_8bit folder>");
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

    // the chambers and the title screen, in DLExporter's order. The title screen's map has no
    // text, as the ports draw it separately; with the drop fall table nothing reads it there.
    for (screenLoop = 0; screenLoop < NUM_ROOMS_PLUS_TITLESCREN; screenLoop++)
    {
        memset(background, 0, CLEAN_BACKGROUND_SIZE);
        drawBackground(&resources.roomResources[screenLoop].backgroundDrawData, &resources, background);
        addScreen(background);
    }

    writeHeader(arguments[2]);
    writeSource(arguments[2]);
    return 0;
}
