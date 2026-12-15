#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <cstddef> // for std::byte
#include <stdexcept>
#include <string>
#include <format>
#include <array>
#include <string_view>
#include <bitset>


#ifdef _WIN64
#define PATH_SEPARATOR "\\"
#else
#define PATH_SEPARATOR "/"
#endif

std::string g_destinationPath = "generated" PATH_SEPARATOR;

// the Sega ports keep their tile maps and sprites in sub folders
#define TILE_MAPS_FOLDER_NAME "tile_maps"
#define SPRITES_FOLDER_NAME "sprites"

std::string g_tileMapsPath = g_destinationPath;
std::string g_spritesPath = g_destinationPath + SPRITES_FOLDER_NAME + PATH_SEPARATOR;

// which machine's graphics to write
enum ExportTarget
{
    ExportTarget_Tms9918,      // default: 1bpp tiles and sprites (MSX, ColecoVision, SG-1000, TI-99, NABU)
    ExportTarget_MasterSystem, // -sms: 4bpp sprites
    ExportTarget_GameGear,     // -gg: 4bpp sprites, plus the small UI font
    ExportTarget_Nes           // -nes: one CHR file, title screen text in the title screen tile map
};

ExportTarget g_exportTarget = ExportTarget_Tms9918;

bool isSegaTarget()
{
    return g_exportTarget == ExportTarget_MasterSystem || g_exportTarget == ExportTarget_GameGear;
}

// only the TMS9918 ports have a strings.c, the others keep the strings in resources.c
bool stringsInResources()
{
    return g_exportTarget != ExportTarget_Tms9918;
}

// the NES has the title screen text in its title screen tile map, so it doesn't need those strings
bool titleScreenTextInTileMap()
{
    return g_exportTarget == ExportTarget_Nes;
}

// -background-draw-commands: also write each room's CoCo drawing commands and the shapes
// they use, for the ports that draw the clean background into RAM (TI-99, NABU)
bool g_writeBackgroundDrawCommands = false;

extern "C"
{
#include "base_types.h"
#include "base_defines.h"
#include "resource_types.h"
#include "background_types.h"
#include "resource_loader_buffer.h"
#include "draw_utils.h"
#include "drops_manager.h"
#include "rooms/chambers.h"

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
   
}

#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define TILE_SIZE (TILE_WIDTH * TILE_HEIGHT)
#define EXPORT_TILE_SIZE 8

using Tile = std::array<dl_u8, TILE_SIZE>;
using TileSet = std::vector<Tile>;

#define TILE_MAP_WIDTH (FRAMEBUFFER_WIDTH / 8)
#define TILE_MAP_HEIGHT (FRAMEBUFFER_HEIGHT / 8)
#define TILE_MAP_SIZE (TILE_MAP_WIDTH * TILE_MAP_HEIGHT)

std::string WriteByteAsHex(dl_u8 value)
{
    std::stringstream tempStringStream;

    tempStringStream << "0x";
    tempStringStream.width(2);
    tempStringStream.fill('0');
    tempStringStream << std::hex << (dl_u16)value;

    return tempStringStream.str();
}

std::vector<dl_u8> load_binary_file(const std::string& path)
{
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error("Failed to open file: " + path);

    std::streamsize size = file.tellg();
    file.seekg(0, std::ios::beg);

    std::vector<dl_u8> buffer(size);
    if (!file.read(reinterpret_cast<char*>(buffer.data()), size))
        throw std::runtime_error("Failed to read file: " + path);

    return buffer;
}


enum CrtColor
{
    CrtColor_Blue,
    CrtColor_Orange
};


void convert1bppImageTo8bppCrtEffectImage(const dl_u8* originalImage,
                                          dl_u8* destinationImage,
                                          dl_u16 width,
                                          dl_u16 height,
                                          enum CrtColor crtColor) 
{
    const dl_u8 bytesPerRow = width / 8;

    // Color definitions
    const dl_u8 BLACK  = 0x00; // 00 black
    const dl_u8 BLUE   = crtColor == CrtColor_Blue ? 0x1 : 0x2; // 01 blue
    const dl_u8 ORANGE = crtColor == CrtColor_Blue ? 0x2 : 0x1; // 10 orange
    const dl_u8 WHITE  = 0x3; // 11 white

    for (int y = 0; y < height; ++y) 
    {
        // every pair of bits generates a color for the two corresponding
        // pixels of the destination texture, so:
        // source bits:        00 01 10 11
        // final pixel colors: black, black, blue, blue, orange, orange, white, white.
        dl_u32 yOffset = y * width;

        for (int x = 0; x < width; x += 2) 
        {
            int byteIndex = (y * bytesPerRow) + (x / 8);
            int bitOffset = 7 - (x % 8);

            // Read two adjacent bits
            dl_u8 bit1 = (originalImage[byteIndex] >> bitOffset) & 1;
            dl_u8 bit2 = (originalImage[byteIndex] >> (bitOffset - 1)) & 1;

            // Determine base color
            dl_u8 color = BLACK;
            if (bit1 == 0 && bit2 == 1) color = BLUE;
            else if (bit1 == 1 && bit2 == 0) color = ORANGE;
            else if (bit1 == 1 && bit2 == 1) color = WHITE;

            // Apply base color
            destinationImage[yOffset + x]     = color;
            destinationImage[yOffset + x + 1] = color;
        }

        // Apply a quick and dirty crt artifact effect
        // pixels whose original bits are adjacent are converted to white
        // source colors: black, black, blue, blue, orange, orange, white, white.
        // source bits:  00 01 10 11
        // seen as:      00 00 01 01 10 10 11 11 // forth and fifth pairs have adjacent bits. 
        //                                          Turn both corresponding pixels to white.
        //                                          Also turn off the other pixel in the pair to
        //                                          black.
        // final final:  black, black, black, white, white, black, white, white
        for (int x = 0; x < width; x += 2) 
        {
            dl_u8 leftPixel = destinationImage[yOffset + x];
            dl_u8 rightPixel = destinationImage[yOffset + x + 1];

            if (rightPixel == BLUE && x < width - 2)
            {
                dl_u8 pixel3 = destinationImage[yOffset + x + 2];
                if (pixel3 == ORANGE || pixel3 == WHITE)
                {
                    rightPixel = WHITE;
                    leftPixel = BLACK;
                }
            }
            else if (leftPixel == ORANGE && x >= 2)
            {
                dl_u8 pixel0 = destinationImage[yOffset + x - 1];
                if (pixel0 == BLUE || pixel0 == WHITE)
                {
                    leftPixel = WHITE;
                    rightPixel = BLACK;
                }
            }

            destinationImage[yOffset + x] = leftPixel;
            destinationImage[yOffset + x + 1] = rightPixel;
        }
    }
}


using TileMap = std::vector<dl_u16>;

void extractTile(const dl_u8* background, dl_u8 startX, dl_u8 startY, Tile& tile)
{
    for (dl_u16 loopy = 0; loopy < TILE_HEIGHT; loopy++)
    {
        for (dl_u16 loopx = 0; loopx < TILE_WIDTH; loopx++)
        {
            tile[loopx + (loopy * TILE_WIDTH)] = background[(loopx + startX) + ((loopy + startY) * FRAMEBUFFER_WIDTH)];
        }
    }
}

dl_u16 appendTileToTileSet(const Tile& tile, TileSet& tileSet)
{
    // if the tile already exists, just return the existing index
    dl_u16 tileSetIndex = 0;
    bool found = false;
    for (auto& tileSetTile : tileSet)
    {
        if (tileSetTile == tile)
        {
            found = true;
            break;
        }

        tileSetIndex++;
    }

    if (!found)
    {
        tileSetIndex = static_cast<dl_u16>(tileSet.size());
        tileSet.push_back(tile);
    }

    return tileSetIndex;
}

void buildTileMap(const dl_u8* background, TileMap& tileMap, TileSet& tileSet)
{
    for (int tileMapY = 0; tileMapY < TILE_MAP_HEIGHT; tileMapY++)
    {
        for (int tileMapX = 0; tileMapX < TILE_MAP_WIDTH; tileMapX++)
        {
            dl_u8 startX = tileMapX * TILE_WIDTH;
            dl_u8 startY = tileMapY * TILE_HEIGHT;

            Tile tile;
            extractTile(background, startX, startY, tile);

            dl_u16 tileIndex = appendTileToTileSet(tile, tileSet);

            tileMap.push_back(tileIndex);
        }
    }
}


std::string roomNames[] = 
{
"chamber0",
"chamber1",
"chamber2",
"chamber3",
"chamber4",
"chamber5",
"chamber6",
"chamber7",
"chamber8",
"chamber9",
"titleScreen",
"none",
"none",
"getReadyScreen"
};

void saveTileMapSource(const std::vector<TileMap>& tileMaps)
{
    dl_u8 counter = 0;
    for (auto& tileMap : tileMaps)
    {
        std::ostringstream oss;

        oss << "#include \"base_types.h\"\n";
        oss << "\n";

        oss << "const dl_u8 " << roomNames[counter] << "_tileMap[32 * 24] = \n";
        oss << "{\n";

        for (int loopy = 0; loopy < TILE_MAP_HEIGHT; loopy++)
        {
            oss << "    ";

            for (int loopx = 0; loopx < TILE_MAP_WIDTH; loopx++)
            {
                dl_u16 tileIndex = tileMap[loopx + (loopy * TILE_MAP_WIDTH)];

                if (tileIndex < 10)
                    oss << " ";

                if (tileIndex > 255)
                {
                    throw std::runtime_error("tile index over 255");
                }

                oss << tileIndex << ", ";
            }

            oss << "\n";
        }

        oss << "};\n";
        oss << "\n";

        std::ofstream outFile(g_tileMapsPath + roomNames[counter] + "_tileMap.c");
        outFile << oss.str();

        counter++;
    }


}

void saveCharacterFont1bpp(const dl_u8* characterFont)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

	int tileIndex = 0;
	int totalTiles = 0;
	oss << "unsigned char const characterFont1bpp[" << CHARACTER_FONT_COUNT * EXPORT_TILE_SIZE << "] = // " << CHARACTER_FONT_COUNT << " tiles x " << EXPORT_TILE_SIZE << " bytes" << "\n";
	oss << "{\n";

    for (int characterLoop = 0; characterLoop < CHARACTER_FONT_COUNT; characterLoop++)
    {
        oss << "    ";

        for (int loopy = 0; loopy < CHARACTER_FONT_HEIGHT; loopy++)
        {
            oss << WriteByteAsHex(characterFont[loopy]) << ", ";
        }

        oss << "0x0, ";

        oss << "\n";

        characterFont += CHARACTER_FONT_HEIGHT; // move to next character
    }

	oss << "};\n\n";

    std::ofstream outFile(g_destinationPath + "characterFont1bpp.c");
    outFile << oss.str();
}

// this function is broken and barely works.
void saveSprite1bpp(const dl_u8* sprite, 
                  dl_u8 width, 
                  dl_u8 height, 
                  dl_u8 numFrames, 
                  const std::string& name)
{
    dl_u8 spriteFrameSizeInBytes = (width / 8) * height;

    dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    dl_u8 destinationHeight = ((height + 7) / 8) * 8;

    dl_u8 tileWidth = (destinationWidth / 8);
    dl_u8 tileHeight = (destinationHeight / 8);

    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    dl_u16 numTiles = tileWidth * tileHeight * numFrames;

	int tileIndex = 0;
	int totalTiles = 0;
	oss << "unsigned char const " << name << "[" << numTiles * EXPORT_TILE_SIZE << "] = // " << numTiles << " tiles x " << EXPORT_TILE_SIZE << " bytes" << "\n";
	oss << "{\n";

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        oss << "    // frame: " << frameLoop << "\n";

        dl_u8 remainingHeight = height;

        for (int tiley = 0; tiley < tileHeight; tiley++)
        {
            dl_u8 heightToUse = remainingHeight >= TILE_HEIGHT ? TILE_HEIGHT : remainingHeight;

            for (int tilex = 0; tilex < tileWidth; tilex++)
            {
                const dl_u8* spriteRunner = sprite + ((frameLoop * spriteFrameSizeInBytes) + ((tilex * TILE_WIDTH) + ((tiley * TILE_HEIGHT) * tileWidth)));

                dl_u8* destinationSprite = new dl_u8[8];
                memset(destinationSprite, 0, sizeof(destinationSprite));

                for (int row = 0; row < heightToUse; row++)
                {
                    destinationSprite[row] = *spriteRunner;
                    spriteRunner += tileWidth;
                }

                for (int row = 0; row < TILE_HEIGHT; row++)
                {
                    oss << "    " << WriteByteAsHex(destinationSprite[row]) << ", // " <<  std::bitset<8>(destinationSprite[row]) << "\n";
                }       

                oss << "\n";
            }

            remainingHeight -= TILE_HEIGHT;
        }

        oss << "\n";
    }

	oss << "};\n\n";

    std::ofstream outFile(g_destinationPath + name + ".c");
    outFile << oss.str();
}


void saveDrop(const dl_u8* dropSprite, 
              const std::string& name)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

	int tileIndex = 0;
	int totalTiles = 0;
	oss << "unsigned char const drop1bpp[" << EXPORT_TILE_SIZE << "] = // " << "1 tile x " << EXPORT_TILE_SIZE << " bytes" << "\n";
	oss << "{\n";

    for (int loopy = 0; loopy < DROP_SPRITE_ROWS; loopy++)
    {
        oss << "    " << WriteByteAsHex(dropSprite[loopy * 2]) << ", \n";
    }

    oss << "    0x00, \n";
    oss << "    0x00, \n";

	oss << "};\n\n";

    std::ofstream outFile(g_destinationPath + name + ".c");
    outFile << oss.str();
}

void saveCursor1bpp()
{
    dl_u8 cursor1bpp[8];
    memset(cursor1bpp, 0, sizeof(cursor1bpp));
    cursor1bpp[0] = 0xff;

    saveSprite1bpp(cursor1bpp, 8, 8, 1, "cursor1bpp");
}

// 4bpp sprites and fonts for the Master System and Game Gear (-sms, -gg).
// Each 8 x 8 tile is 8 rows of 4 bit planes.

#define BIT_PLANE_COUNT 4
#define BYTES_PER_PLANAR_TILE (TILE_HEIGHT * BIT_PLANE_COUNT)
#define DESTINATION_FONT_HEIGHT 8
#define NUM_REGEN_FRAMES 4

// sprite colour 0 is see-through, colour 4 is solid black
#define SPRITE_COLOR_SOLID_BLACK 4

void WriteToFourBytes(char value, char shift, dl_u8 bytes[4])
{
    bytes[0] |= ((value & 0x01) >> 0) << shift;
    bytes[1] |= ((value & 0x02) >> 1) << shift;
    bytes[2] |= ((value & 0x04) >> 2) << shift;
    bytes[3] |= ((value & 0x08) >> 3) << shift;
}

void ConvertToPlanar(int row, const dl_u8* tileData, dl_u8 bytes[4])
{
    dl_u8 rowData[8];

    for (int loop = 0; loop < TILE_WIDTH; loop++)
    {
        dl_u8 value = tileData[loop + (row * TILE_WIDTH)];

        rowData[loop] = value;
    }

    for (int loop = 0; loop < 8; loop++)
    {
        WriteToFourBytes(rowData[loop], 7 - loop, bytes);
    }
}

void OutputTilePlanar(std::ostringstream& oss, const dl_u8* tileData)
{
    for (int row = 0; row < TILE_HEIGHT; row++)
    {
        dl_u8 bytes[4];
        memset(bytes, 0, sizeof(bytes));
        ConvertToPlanar(row, tileData, bytes);

        oss << "    ";

        for (int loop = 0; loop < 4; loop++)
        {
            oss << WriteByteAsHex(bytes[loop]) <<", ";
        }

        oss << "\n";
    }
}

void saveSpritePlanar(const dl_u8* spriteData, dl_u8 tileWidth, dl_u8 tileHeight, const char* name)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    dl_u16 numTiles = tileWidth * tileHeight;

	oss << "unsigned char const " << name << "[" << numTiles * BYTES_PER_PLANAR_TILE << "] = // " << numTiles << " tiles x " << BYTES_PER_PLANAR_TILE << " bytes" << "\n";
	oss << "{\n";

	int spriteCount = 0;

    for (int tileY = 0; tileY < tileHeight; tileY++)
    {
        for (int tileX = 0; tileX < tileWidth; tileX++)
        {
		    oss << "    // tile: " << spriteCount << "\n";
		    spriteCount++;

            dl_u8 tileData[TILE_WIDTH * TILE_HEIGHT];

            for (int loopy = 0; loopy < TILE_HEIGHT; loopy++)
            {
                for (int loopx = 0; loopx < TILE_WIDTH; loopx++)
                {
                    tileData[loopx + (loopy * TILE_WIDTH)] = spriteData[((tileX * TILE_WIDTH) + loopx) + (((tileY * TILE_HEIGHT) + loopy) * (tileWidth * TILE_WIDTH))];
                }
            }

            OutputTilePlanar(oss, tileData);

            oss << "\n";
        }
    }

	oss << "};\n\n";

    std::ofstream outFile(g_spritesPath + name + ".c");
    outFile << oss.str();
}

// expands the chosen font characters to one byte per pixel and saves them as 4bpp tiles.
// blankColor is the colour of the pixels that are off.
void saveCharacters4bpp(const dl_u8* characterFont,
                        const dl_u8* charactersToExport,
                        dl_u8 characterCount,
                        dl_u8 blankColor,
                        const char* name)
{
    dl_u16 fontBufferSize = CHARACTER_FONT_WIDTH * DESTINATION_FONT_HEIGHT * characterCount;
    dl_u8* destinationFont = new dl_u8[fontBufferSize];
    memset(destinationFont, 0, fontBufferSize);

    dl_u8* destinationFontRunner = destinationFont;

    for (int characterLoop = 0; characterLoop < characterCount; characterLoop++)
    {
        const dl_u8* characterToExport = characterFont + (charactersToExport[characterLoop] * CHARACTER_FONT_HEIGHT);

        for (int loopy = 0; loopy < CHARACTER_FONT_HEIGHT; loopy++)
        {
            dl_u8 characterRow = characterToExport[loopy];

            for (int loopx = 0; loopx < CHARACTER_FONT_WIDTH; loopx++)
            {
                dl_u8 value = characterRow & 1;
                characterRow >>= 1; // next bit
                destinationFontRunner[((CHARACTER_FONT_WIDTH - 1) - loopx) + (loopy * CHARACTER_FONT_WIDTH)] = value ? value : blankColor;
            }
        }

        destinationFontRunner += CHARACTER_FONT_WIDTH * DESTINATION_FONT_HEIGHT; // destination height
    }

    saveSpritePlanar(destinationFont, 1, characterCount, name);

    delete [] destinationFont;
}

void saveCharacterFont4bpp(const dl_u8* characterFont)
{
    dl_u8 allCharacters[CHARACTER_FONT_COUNT];

    for (int loop = 0; loop < CHARACTER_FONT_COUNT; loop++)
    {
        allCharacters[loop] = loop;
    }

    saveCharacters4bpp(characterFont, allCharacters, CHARACTER_FONT_COUNT, 0, "characterFont4bpp");
}

// Game Gear only: the digits and one more character, with solid black behind them
void saveUICharacterFont4bpp(const dl_u8* characterFont)
{
    const dl_u8 characterCount = 11;
    const dl_u8 charactersToExport[characterCount] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 33 };

    saveCharacters4bpp(characterFont, charactersToExport, characterCount, SPRITE_COLOR_SOLID_BLACK, "characterUIFont4bpp");
}

void saveCursor4bpp()
{
    dl_u8 cursor8bpp[8 * 8];
    memset(cursor8bpp, 0, 8*8);
    memset(cursor8bpp, 3, 8);

    saveSpritePlanar(cursor8bpp, 1, 1, "cursor4bpp");
}

dl_u8* saveRegenSprite4bpp(const dl_u8* playerSprite)
{
    const int numFrames = NUM_REGEN_FRAMES;
    const int width = 16;
    const int height = 16;

    dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    dl_u8 destinationHeight = ((height + 7) / 8) * 8;
    dl_u16 destinationFrameSize = destinationWidth * destinationHeight;

    dl_u16 bufferSize = destinationWidth * destinationHeight * (numFrames * 2);
    dl_u8* sprite8bpp = new dl_u8[bufferSize];
    memset(sprite8bpp, 0, bufferSize);
    dl_u8* sprite8bppRunner = sprite8bpp;

    dl_u16 regenBufferSize = (width / 8) * height;
    dl_u8* regenBuffer = new dl_u8[regenBufferSize];

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        memset(regenBuffer, 0, regenBufferSize);

        drawSprite_16PixelsWide_static_IntoSpriteBuffer(playerSprite,
                                                        height,
                                                        regenBuffer);

        convert1bppImageTo8bppCrtEffectImage(regenBuffer,
                                             sprite8bppRunner,
                                             width,
                                             height,
                                             CrtColor::CrtColor_Blue);

        // move to next frame
        sprite8bppRunner += destinationFrameSize;
    }

    // left side standing
    playerSprite += ((width / 8) * height) * 6; // PLAYER_SPRITE_LEFT_STAND

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        memset(regenBuffer, 0, regenBufferSize);

        drawSprite_16PixelsWide_static_IntoSpriteBuffer(playerSprite,
                                                        height,
                                                        regenBuffer);

        convert1bppImageTo8bppCrtEffectImage(regenBuffer,
                                             sprite8bppRunner,
                                             width,
                                             height,
                                             CrtColor::CrtColor_Blue);

        // move to next frame
        sprite8bppRunner += destinationFrameSize;
    }

    saveSpritePlanar(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames * 2, "playerRegen4bpp");

    delete [] regenBuffer;

    return sprite8bpp;
}

// Master System only: the top of the regen frames, for the lives icons
void saveRegenLivesSprite4bpp(dl_u8* regenSprite)
{
    const int numFrames = NUM_REGEN_FRAMES;
    const int regenWidth = 16;
    const int regenHeight = 16;
    const int iconImageHeight = 8;

    const int regenSpriteFrameSize = regenWidth * regenHeight;
    const int regenIconFrameSize = regenWidth * iconImageHeight;

    dl_u8* regenIconBuffer = new dl_u8[regenIconFrameSize * numFrames];
    memset(regenIconBuffer, 0, regenIconFrameSize * numFrames);
    dl_u8* regenIconBufferRunner = regenIconBuffer;

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        memcpy(regenIconBufferRunner, regenSprite, regenIconFrameSize);

        regenSprite += regenSpriteFrameSize;
        regenIconBufferRunner += regenIconFrameSize;
    }

    saveSpritePlanar(regenIconBuffer, regenWidth / 8, (iconImageHeight / 8) * numFrames, "playerLivesRegen4bpp");

    delete [] regenIconBuffer;
}

void saveSplatSprite4bpp(const dl_u8* splatSprite)
{
    const int numFrames = 2; // original + modified
    const int width = 24;
    const int height = 9;

    dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    dl_u8 destinationHeight = ((height + 7) / 8) * 8;
    dl_u16 destinationFrameSize = destinationWidth * destinationHeight;

    dl_u16 bufferSize = destinationWidth * destinationHeight * numFrames;
    dl_u8* sprite8bpp = new dl_u8[bufferSize];
    memset(sprite8bpp, 0, bufferSize);

    convert1bppImageTo8bppCrtEffectImage(splatSprite,
                                         sprite8bpp,
                                         width,
                                         height,
                                         CrtColor::CrtColor_Blue);

    dl_u8* secondFrame = sprite8bpp + destinationFrameSize;

    // write it again but on the next frame
    convert1bppImageTo8bppCrtEffectImage(splatSprite,
                                         secondFrame,
                                         width,
                                         height,
                                         CrtColor::CrtColor_Blue);

    // clear the top five rows
    memset(secondFrame, 0, 24 * 5);

    saveSpritePlanar(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames, "playerSplat4bpp");

    delete [] sprite8bpp;
}

// clipHeight keeps only the top rows of each frame (the lives icons use the top of the player).
// solidBlack turns the black pixels into solid black instead of see-through.
void saveSprite4bpp(const dl_u8* sprite,
                    dl_u8 width,
                    dl_u8 height,
                    dl_u8 clipHeight,
                    dl_u8 numFrames,
                    bool solidBlack,
                    const std::string& name)
{
    dl_u8 spriteFrameSizeInBytes = (width / 8) * height;

    dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    dl_u8 destinationHeight = ((clipHeight + 7) / 8) * 8;
    dl_u16 destinationFrameSize = destinationWidth * destinationHeight;

    dl_u16 bufferSize = destinationWidth * destinationHeight * numFrames;
    dl_u8* sprite8bpp = new dl_u8[bufferSize];
    memset(sprite8bpp, 0, bufferSize);
    dl_u8* sprite8bppRunner = sprite8bpp;

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        convert1bppImageTo8bppCrtEffectImage(sprite,
                                             sprite8bppRunner,
                                             width,
                                             clipHeight,
                                             CrtColor::CrtColor_Blue);

        // move to next frame
        sprite += spriteFrameSizeInBytes;
        sprite8bppRunner += destinationFrameSize;
    }

    if (solidBlack)
    {
        for (int loop = 0; loop < bufferSize; loop++)
        {
            if (!sprite8bpp[loop])
            {
                sprite8bpp[loop] = SPRITE_COLOR_SOLID_BLACK;
            }
        }
    }

    saveSpritePlanar(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames, name.c_str());

    delete [] sprite8bpp;
}

void saveSprites4bpp(const Resources& resources)
{
    bool isGameGear = g_exportTarget == ExportTarget_GameGear;

    saveCharacterFont4bpp(resources.characterFont);

    if (isGameGear)
    {
        saveUICharacterFont4bpp(resources.characterFont);
    }

    saveSprite4bpp(resources.sprites_drops, DROP_SPRITE_WIDTH, DROP_SPRITE_ROWS, DROP_SPRITE_ROWS, DROP_SPRITE_COUNT, false, "drop4bpp");
    saveSprite4bpp(resources.sprites_player, PLAYER_SPRITE_WIDTH, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_COUNT, false, "player4bpp");
    saveSprite4bpp(resources.sprites_bouncyBall, BALL_SPRITE_WIDTH, BALL_SPRITE_ROWS, BALL_SPRITE_ROWS, BALL_SPRITE_COUNT, false, "ball4bpp");
    saveSprite4bpp(resources.sprites_bird, BIRD_SPRITE_WIDTH, BIRD_SPRITE_ROWS, BIRD_SPRITE_ROWS, BIRD_SPRITE_COUNT, false, "bird4bpp");
    saveSprite4bpp(resources.sprite_key, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, "key4bpp");
    saveSprite4bpp(resources.sprite_diamond, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, "diamond4bpp");
    saveSprite4bpp(resources.sprite_moneyBag, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, "moneyBag4bpp");
    saveSprite4bpp(resources.sprite_door, DOOR_SPRITE_WIDTH, DOOR_SPRITE_ROWS, DOOR_SPRITE_ROWS, 1, false, "door4bpp");

    saveCursor4bpp();

    dl_u8* regenSprite = saveRegenSprite4bpp(resources.sprites_player);

    if (!isGameGear)
    {
        saveRegenLivesSprite4bpp(regenSprite);
    }

    delete [] regenSprite;

    saveSplatSprite4bpp(resources.sprite_playerSplat);

    // the Game Gear's lives icons get solid black
    saveSprite4bpp(resources.sprites_player,
                   PLAYER_SPRITE_WIDTH,
                   PLAYER_SPRITE_ROWS,
                   PLAYERICON_NUM_SPRITE_ROWS,
                   PLAYER_SPRITE_COUNT,
                   isGameGear,
                   "playerLives4bpp");
}

// The NES CHR file (-nes): 256 sprite tiles, then 256 background tiles.
// Each 8 x 8 tile is 8 rows of low bits, then 8 rows of high bits.

#define CHR_BYTES_PER_TILE 16
#define CHR_TILES_PER_HALF 256
#define CHR_HALF_SIZE (CHR_TILES_PER_HALF * CHR_BYTES_PER_TILE)
#define CHR_FILE_SIZE (CHR_HALF_SIZE * 2)

dl_u8* writePlanarTile(const dl_u8* source, int sourceWidth, dl_u8* chrBufferRunner)
{
    // low bits, then high bits
    for (int bit = 0; bit < 2; bit++)
    {
        const dl_u8* tileRunner = source;

        for (int row = 0; row < TILE_HEIGHT; row++)
        {
            dl_u8 rowBits = 0;

            for (int column = 0; column < TILE_WIDTH; column++)
            {
                rowBits |= ((tileRunner[column] >> bit) & 1) << (7 - column);
            }

            *chrBufferRunner = rowBits;
            chrBufferRunner++;

            tileRunner += sourceWidth;
        }
    }

    return chrBufferRunner;
}

dl_u8* writeEmptyTileToChr(dl_u8* chrBufferRunner)
{
    memset(chrBufferRunner, 0, CHR_BYTES_PER_TILE);

    return chrBufferRunner + CHR_BYTES_PER_TILE;
}

// writes one frame of an 8bpp sprite, a column of tiles at a time (the NES uses 8 x 16 sprites).
// writeEmptyBottomTile fills out the 8 x 16 sprites that are only one tile tall.
dl_u8* writeSpriteFrameToChr(const dl_u8* frame8bpp,
                             dl_u8 frameWidth,
                             dl_u8 frameHeight,
                             bool writeEmptyBottomTile,
                             dl_u8* chrBufferRunner)
{
    dl_u8 tileColumns = frameWidth / TILE_WIDTH;
    dl_u8 tileRows = frameHeight / TILE_HEIGHT;

    for (int tileX = 0; tileX < tileColumns; tileX++)
    {
        for (int tileY = 0; tileY < tileRows; tileY++)
        {
            const dl_u8* tileStart = frame8bpp + ((tileX * TILE_WIDTH) + ((tileY * TILE_HEIGHT) * frameWidth));

            chrBufferRunner = writePlanarTile(tileStart, frameWidth, chrBufferRunner);

            if (writeEmptyBottomTile)
            {
                chrBufferRunner = writeEmptyTileToChr(chrBufferRunner);
            }
        }
    }

    return chrBufferRunner;
}

// clipHeight keeps only the top rows of each frame (the lives icons use the top of the player)
dl_u8* saveSpriteToChr(const dl_u8* sprite,
                       dl_u8 width,
                       dl_u8 height,
                       dl_u8 clipHeight,
                       dl_u8 numFrames,
                       bool writeEmptyBottomTile,
                       dl_u8* chrBufferRunner)
{
    dl_u8 spriteFrameSizeInBytes = (width / 8) * height;

    dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    dl_u8 destinationHeight = ((clipHeight + 7) / 8) * 8;
    dl_u16 destinationFrameSize = destinationWidth * destinationHeight;

    dl_u8* frame8bpp = new dl_u8[destinationFrameSize];

    for (int frameLoop = 0; frameLoop < numFrames; frameLoop++)
    {
        memset(frame8bpp, 0, destinationFrameSize);

        convert1bppImageTo8bppCrtEffectImage(sprite,
                                             frame8bpp,
                                             width,
                                             clipHeight,
                                             CrtColor::CrtColor_Blue);

        chrBufferRunner = writeSpriteFrameToChr(frame8bpp, destinationWidth, destinationHeight, writeEmptyBottomTile, chrBufferRunner);

        // move to next frame
        sprite += spriteFrameSizeInBytes;
    }

    delete [] frame8bpp;

    return chrBufferRunner;
}

dl_u8* saveCursorToChr(dl_u8* chrBufferRunner)
{
    // colour 3 along the top row
    chrBufferRunner = writeEmptyTileToChr(chrBufferRunner);
    chrBufferRunner[-CHR_BYTES_PER_TILE] = 0xff;               // low bits
    chrBufferRunner[-CHR_BYTES_PER_TILE + TILE_HEIGHT] = 0xff; // high bits

    // bottom tile
    return writeEmptyTileToChr(chrBufferRunner);
}

// the regen animation: four frames facing right, then four facing left.
// Writes them to the CHR and returns the 8bpp frames for the lives icons.
dl_u8* saveRegenSpriteToChr(const dl_u8* playerSprite, dl_u8** chrBufferRunner)
{
    const int width = 16;
    const int height = 16;
    const int frameSize = width * height;
    const int facingCount = 2;

    dl_u8* sprite8bpp = new dl_u8[frameSize * NUM_REGEN_FRAMES * facingCount];
    memset(sprite8bpp, 0, frameSize * NUM_REGEN_FRAMES * facingCount);
    dl_u8* sprite8bppRunner = sprite8bpp;

    dl_u16 regenBufferSize = (width / 8) * height;
    dl_u8* regenBuffer = new dl_u8[regenBufferSize];

    for (int facingLoop = 0; facingLoop < facingCount; facingLoop++)
    {
        for (int frameLoop = 0; frameLoop < NUM_REGEN_FRAMES; frameLoop++)
        {
            memset(regenBuffer, 0, regenBufferSize);

            drawSprite_16PixelsWide_static_IntoSpriteBuffer(playerSprite,
                                                            height,
                                                            regenBuffer);

            convert1bppImageTo8bppCrtEffectImage(regenBuffer,
                                                 sprite8bppRunner,
                                                 width,
                                                 height,
                                                 CrtColor::CrtColor_Blue);

            *chrBufferRunner = writeSpriteFrameToChr(sprite8bppRunner, width, height, false, *chrBufferRunner);

            sprite8bppRunner += frameSize;
        }

        // left side standing
        playerSprite += ((width / 8) * height) * 6; // PLAYER_SPRITE_LEFT_STAND
    }

    delete [] regenBuffer;

    return sprite8bpp;
}

// the top half of each regen frame, for the lives icons
dl_u8* saveRegenLivesSpriteToChr(const dl_u8* regenSprite, dl_u8* chrBufferRunner)
{
    const int regenWidth = 16;
    const int regenFrameSize = regenWidth * 16;
    const int frameCount = NUM_REGEN_FRAMES * 2; // both facings

    for (int frameLoop = 0; frameLoop < frameCount; frameLoop++)
    {
        chrBufferRunner = writePlanarTile(regenSprite, regenWidth, chrBufferRunner);
        chrBufferRunner = writeEmptyTileToChr(chrBufferRunner);
        chrBufferRunner = writePlanarTile(regenSprite + TILE_WIDTH, regenWidth, chrBufferRunner);
        chrBufferRunner = writeEmptyTileToChr(chrBufferRunner);

        regenSprite += regenFrameSize;
    }

    return chrBufferRunner;
}

dl_u8* saveSplatSpriteToChr(const dl_u8* splatSprite, dl_u8* chrBufferRunner)
{
    const int width = 24;
    const int height = 9;

    const dl_u8 destinationWidth = ((width + 7) / 8) * 8;
    const dl_u8 destinationHeight = ((height + 7) / 8) * 8;
    const dl_u16 destinationFrameSize = destinationWidth * destinationHeight;

    dl_u8* frame8bpp = new dl_u8[destinationFrameSize];
    memset(frame8bpp, 0, destinationFrameSize);

    convert1bppImageTo8bppCrtEffectImage(splatSprite,
                                         frame8bpp,
                                         width,
                                         height,
                                         CrtColor::CrtColor_Blue);

    chrBufferRunner = writeSpriteFrameToChr(frame8bpp, destinationWidth, destinationHeight, false, chrBufferRunner);

    // the second frame is the same with the top five rows cleared
    memset(frame8bpp, 0, width * 5);

    chrBufferRunner = writeSpriteFrameToChr(frame8bpp, destinationWidth, destinationHeight, false, chrBufferRunner);

    delete [] frame8bpp;

    return chrBufferRunner;
}

// the font rows go in the low bits, the rest stays 0
dl_u8* saveCharacterFontToChr(const dl_u8* characterFont, dl_u8* chrBufferRunner)
{
    for (int characterLoop = 0; characterLoop < CHARACTER_FONT_COUNT; characterLoop++)
    {
        chrBufferRunner = writeEmptyTileToChr(chrBufferRunner);

        memcpy(chrBufferRunner - CHR_BYTES_PER_TILE, characterFont, CHARACTER_FONT_HEIGHT);

        characterFont += CHARACTER_FONT_HEIGHT; // move to next character
    }

    return chrBufferRunner;
}

void checkChrHalfSize(const dl_u8* halfStart, const dl_u8* chrBufferRunner)
{
    if (chrBufferRunner - halfStart > CHR_HALF_SIZE)
    {
        throw std::runtime_error("more than 256 tiles in one half of the CHR file");
    }
}

void saveChr(const Resources& resources, const TileSet& tileSet)
{
    std::vector<dl_u8> chrBuffer(CHR_FILE_SIZE, 0);

    // sprite tiles
    dl_u8* spriteTiles = chrBuffer.data();
    dl_u8* chrBufferRunner = spriteTiles;

    chrBufferRunner = saveSpriteToChr(resources.sprites_drops, DROP_SPRITE_WIDTH, DROP_SPRITE_ROWS, DROP_SPRITE_ROWS, DROP_SPRITE_COUNT, false, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprites_player, PLAYER_SPRITE_WIDTH, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_COUNT, false, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprites_bouncyBall, BALL_SPRITE_WIDTH, BALL_SPRITE_ROWS, BALL_SPRITE_ROWS, BALL_SPRITE_COUNT, true, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprites_bird, BIRD_SPRITE_WIDTH, BIRD_SPRITE_ROWS, BIRD_SPRITE_ROWS, BIRD_SPRITE_COUNT, true, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprite_key, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprite_diamond, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprite_moneyBag, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, PICKUPS_NUM_SPRITE_ROWS, 1, false, chrBufferRunner);
    chrBufferRunner = saveSpriteToChr(resources.sprite_door, DOOR_SPRITE_WIDTH, DOOR_SPRITE_ROWS, DOOR_SPRITE_ROWS, 1, false, chrBufferRunner);
    chrBufferRunner = saveCursorToChr(chrBufferRunner);

    dl_u8* regenSprite = saveRegenSpriteToChr(resources.sprites_player, &chrBufferRunner);
    chrBufferRunner = saveRegenLivesSpriteToChr(regenSprite, chrBufferRunner);
    delete [] regenSprite;

    chrBufferRunner = saveSplatSpriteToChr(resources.sprite_playerSplat, chrBufferRunner);

    // lives icons
    chrBufferRunner = saveSpriteToChr(resources.sprites_player, PLAYER_SPRITE_WIDTH, PLAYER_SPRITE_ROWS, PLAYERICON_NUM_SPRITE_ROWS, PLAYER_SPRITE_COUNT, true, chrBufferRunner);

    checkChrHalfSize(spriteTiles, chrBufferRunner);

    // background tiles: the terrain, then the font
    dl_u8* backgroundTiles = chrBuffer.data() + CHR_HALF_SIZE;
    chrBufferRunner = backgroundTiles;

    for (const auto& tile : tileSet)
    {
        chrBufferRunner = writePlanarTile(tile.data(), TILE_WIDTH, chrBufferRunner);
    }

    chrBufferRunner = saveCharacterFontToChr(resources.characterFont, chrBufferRunner);

    checkChrHalfSize(backgroundTiles, chrBufferRunner);

    std::ofstream outFile(g_destinationPath + "downlandTileset.chr", std::ios::binary);
    outFile.write(reinterpret_cast<const char*>(chrBuffer.data()), chrBuffer.size());
}

void drawTileText(const dl_u8* text, TileMap& tileMap, dl_u16 firstFontTile, dl_u16 cocoScreenOffset)
{
    // the CoCo screen is 32 bytes wide, so 256 bytes per row of tiles
    dl_u16 tileX = cocoScreenOffset & 31;
    dl_u16 tileY = cocoScreenOffset >> 8;

    while (*text != 0xff)
    {
        tileMap[tileX + (tileY * TILE_MAP_WIDTH)] = *text + firstFontTile;
        tileX++;
        text++;
    }
}

// the font tiles come right after the terrain tiles in the CHR file
void drawTitleScreenText(const Resources& resources, TileMap& tileMap, dl_u16 firstFontTile)
{
    // the offsets are the CoCo's screen locations, minus the screen's start at 0x0400
    drawTileText(resources.text_downland, tileMap, firstFontTile, 0x03c9);
    drawTileText(resources.text_writtenBy, tileMap, firstFontTile, 0x050a);
    drawTileText(resources.text_michaelAichlmayer, tileMap, firstFontTile, 0x0647);
    drawTileText(resources.text_copyright1983, tileMap, firstFontTile, 0x0789);
    drawTileText(resources.text_spectralAssociates, tileMap, firstFontTile, 0x08c6);
    drawTileText(resources.text_licensedTo, tileMap, firstFontTile, 0x0a0a);
    drawTileText(resources.text_tandyCorporation, tileMap, firstFontTile, 0x0b47);
    drawTileText(resources.text_allRightsReserved, tileMap, firstFontTile, 0x0c86);
    drawTileText(resources.text_onePlayer, tileMap, firstFontTile, 0x0f05);
    drawTileText(resources.text_twoPlayer, tileMap, firstFontTile, 0x0f11);
    drawTileText(resources.text_highScore, tileMap, firstFontTile, 0x118b);
    drawTileText(resources.text_playerOne, tileMap, firstFontTile, 0x1406);
    drawTileText(resources.text_playerTwo, tileMap, firstFontTile, 0x1546);
}

void saveBackgroundDrawData(const BackgroundDrawData* backgroundDrawData, dl_u8 backgroundIndex)
{
    std::ostringstream oss;

    std::string backgroundDrawDataName = roomNames[backgroundIndex];
    backgroundDrawDataName += "_backgroundDrawData";
    std::string backgroundDrawDataCommandsName = backgroundDrawDataName + "Commands";
    
    oss << "#include \"base_types.h\"\n";
    oss << "#include \"background_types.h\"\n";
    oss << "\n";

    const BackgroundDrawCommand* backgroundDrawCommandRunner = backgroundDrawData->backgroundDrawCommands;
    oss << "const BackgroundDrawCommand " << backgroundDrawDataCommandsName << "[" << (dl_u16)backgroundDrawData->drawCommandCount << "] = \n";
    oss << "{\n";

    for (int loop = 0; loop < backgroundDrawData->drawCommandCount; loop++)
    {
        oss << "    { " << (dl_u16)backgroundDrawCommandRunner->shapeCode << ", " << (dl_u16)backgroundDrawCommandRunner->drawCount << " },\n";
        backgroundDrawCommandRunner++;
    }

    oss << "};\n";
    oss << "\n";
    oss << "\n";

    oss << "const BackgroundDrawData " << backgroundDrawDataName << " = \n";
    oss << "{\n";
    oss << "    " << (dl_u16)backgroundDrawData->drawCommandCount << ",\n";
    oss << "    " << backgroundDrawDataCommandsName << ",\n";
    oss << "};\n";
      
    std::ofstream outFile(g_destinationPath + backgroundDrawDataName + ".c");
    outFile << oss.str();  
}

void saveBackgroundShape(std::ostringstream& oss, const ShapeDrawData& shapeDrawData, const char* shapeDrawDataName)
{
    const ShapeSegment* shapeSegmentRunner = shapeDrawData.segments;

    oss << "const ShapeSegment " << shapeDrawDataName << "Segments[" << (dl_u16)shapeDrawData.segmentCount << "] = \n";
    oss << "{\n";

    for (int loop = 0; loop < shapeDrawData.segmentCount; loop++)
    {
        oss << "    { ";
        oss << (dl_u16)shapeSegmentRunner->subpixelIncrement;
        oss << ", ";
        oss << (dl_u16)shapeSegmentRunner->pixelCount;
        oss << ", ";
        oss << (dl_u16)shapeSegmentRunner->orientation;
        oss << " },\n";

        shapeSegmentRunner++;
    }

    oss << "};\n";
    oss << "\n";

    oss << "const ShapeDrawData " << shapeDrawDataName << " = \n";
    oss << "{\n";
    oss << "    " << (dl_u16)shapeDrawData.segmentCount << ",\n";
    oss << "    " << shapeDrawDataName << "Segments,\n";
    oss << "};\n";
    oss << "\n";
}

void saveBackgroundShapes(std::ostringstream& oss, const Resources& resources)
{
    saveBackgroundShape(oss, resources.shapeDrawData_00_Stalactite, "res_shapeDrawData_00_Stalactite");
    saveBackgroundShape(oss, resources.shapeDrawData_01_WallGoingDown, "res_shapeDrawData_01_WallGoingDown");
    saveBackgroundShape(oss, resources.shapeDrawData_07_WallPieceGoingUp, "res_shapeDrawData_07_WallPieceGoingUp");
    saveBackgroundShape(oss, resources.shapeDrawData_02_LeftHandCornerPiece, "res_shapeDrawData_02_LeftHandCornerPiece");
    saveBackgroundShape(oss, resources.shapeDrawData_08_CornerPieceGoingDownLeft, "res_shapeDrawData_08_CornerPieceGoingDownLeft");
    saveBackgroundShape(oss, resources.shapeDrawData_03_TopRightHandCornerPiece, "res_shapeDrawData_03_TopRightHandCornerPiece");
    saveBackgroundShape(oss, resources.shapeDrawData_04_TopRightHandCornerPiece2, "res_shapeDrawData_04_TopRightHandCornerPiece2");
    saveBackgroundShape(oss, resources.shapeDrawData_05_BottomRightSideOfFloatingPlatforms, "res_shapeDrawData_05_BottomRightSideOfFloatingPlatforms");
    saveBackgroundShape(oss, resources.shapeDrawData_14_HorizontalRopeStartGoingRight, "res_shapeDrawData_14_HorizontalRopeStartGoingRight");
    saveBackgroundShape(oss, resources.shapeDrawData_15_HorizontalRopeEndGoingRight, "res_shapeDrawData_15_HorizontalRopeEndGoingRight");
    saveBackgroundShape(oss, resources.shapeDrawData_17_BlankAreaGoingRight, "res_shapeDrawData_17_BlankAreaGoingRight");
    saveBackgroundShape(oss, resources.shapeDrawData_18_BlankAreaGoingLeft, "res_shapeDrawData_18_BlankAreaGoingLeft");
    saveBackgroundShape(oss, resources.shapeDrawData_19_BlankAreaGoingDownRight, "res_shapeDrawData_19_BlankAreaGoingDownRight");
    saveBackgroundShape(oss, resources.shapeDrawData_0b_ShortLineGoingUp, "res_shapeDrawData_0b_ShortLineGoingUp");
    saveBackgroundShape(oss, resources.shapeDrawData_0c_VeryShortRope, "res_shapeDrawData_0c_VeryShortRope");
    saveBackgroundShape(oss, resources.shapeDrawData_0d_ShortRope, "res_shapeDrawData_0d_ShortRope");
    saveBackgroundShape(oss, resources.shapeDrawData_0e_MidLengthRope, "res_shapeDrawData_0e_MidLengthRope");
    saveBackgroundShape(oss, resources.shapeDrawData_0f_LongRope, "res_shapeDrawData_0f_LongRope");
    saveBackgroundShape(oss, resources.shapeDrawData_10_VeryLongRope, "res_shapeDrawData_10_VeryLongRope");
    saveBackgroundShape(oss, resources.shapeDrawData_11_SuperLongRope, "res_shapeDrawData_11_SuperLongRope");
    saveBackgroundShape(oss, resources.shapeDrawData_12_ExcessivelyLongRope, "res_shapeDrawData_12_ExcessivelyLongRope");
    saveBackgroundShape(oss, resources.shapeDrawData_13_RediculouslyLongRope, "res_shapeDrawData_13_RediculouslyLongRope");
    saveBackgroundShape(oss, resources.shapeDrawData_PreRope_Maybe, "res_shapeDrawData_PreRope_Maybe");
    saveBackgroundShape(oss, resources.shapeDrawData_PostRope_Maybe, "res_shapeDrawData_PostRope_Maybe");


    oss << "const BackgroundShapeDrawData res_backgroundShapeDrawData =\n";
    oss << "{\n";
    oss << "    &res_shapeDrawData_00_Stalactite,\n";
    oss << "    &res_shapeDrawData_01_WallGoingDown,\n";
    oss << "    &res_shapeDrawData_07_WallPieceGoingUp,\n";
    oss << "    &res_shapeDrawData_02_LeftHandCornerPiece,\n";
    oss << "    &res_shapeDrawData_08_CornerPieceGoingDownLeft,\n";
    oss << "    &res_shapeDrawData_03_TopRightHandCornerPiece,\n";
    oss << "    &res_shapeDrawData_04_TopRightHandCornerPiece2,\n";
    oss << "    &res_shapeDrawData_05_BottomRightSideOfFloatingPlatforms,\n";
    oss << "    &res_shapeDrawData_14_HorizontalRopeStartGoingRight,\n";
    oss << "    &res_shapeDrawData_15_HorizontalRopeEndGoingRight,\n";
    oss << "    &res_shapeDrawData_17_BlankAreaGoingRight,\n";
    oss << "    &res_shapeDrawData_18_BlankAreaGoingLeft,\n";
    oss << "    &res_shapeDrawData_19_BlankAreaGoingDownRight,\n";
    oss << "    &res_shapeDrawData_0b_ShortLineGoingUp,\n";
    oss << "    &res_shapeDrawData_0c_VeryShortRope,\n";
    oss << "    &res_shapeDrawData_0d_ShortRope,\n";
    oss << "    &res_shapeDrawData_0e_MidLengthRope,\n";
    oss << "    &res_shapeDrawData_0f_LongRope,\n";
    oss << "    &res_shapeDrawData_10_VeryLongRope,\n";
    oss << "    &res_shapeDrawData_11_SuperLongRope,\n";
    oss << "    &res_shapeDrawData_12_ExcessivelyLongRope,\n";
    oss << "    &res_shapeDrawData_13_RediculouslyLongRope,\n";
    oss << "    &res_shapeDrawData_PreRope_Maybe,\n";
    oss << "    &res_shapeDrawData_PostRope_Maybe,\n";
    oss << "};\n";
    oss << "\n";


}

void saveString(const dl_u8* string, const char* name, std::ostringstream& oss)
{
    const dl_u8* stringRunner = string;
    while (*stringRunner != 0xff)
    {
        stringRunner++;
    }

    int length = (int)(stringRunner - string + 1);

    oss << "const dl_u8 res_string_" << name << "[" << std::dec << (dl_u16)length << "] = { ";
    
    while (1) 
    {
        oss  << "0x" << std::hex << std::uppercase << std::setw(2) << std::setfill('0') << (dl_u16)*string;

        if (*string == 0xff)
        {
            break;
        }

        oss << ", ";

        string++;
    }

    oss << " };\n";
}

// byte 1     byte 2     byte 3     byte 4    : 32 bits
// 1111 1111  1111 1111  1111 1111  1111 1111  
// col0 col1  col2 col3  col4 col5  col6 col7
// bit0 bit1  bit2 bit3  bit4 bit5  bit6 bit7
// 01234567 // tile row

void OutputTile1bpp(std::ostringstream& oss, const dl_u8* tileData)
{
    oss << "    ";

    dl_u32* tileDataRunner = (dl_u32*)tileData;

    for (int row = 0; row < TILE_HEIGHT; row++)
    {
        dl_u8 destPixel = 0;

        for (int column = 0; column < TILE_WIDTH; column++)
        {
            destPixel |= (tileData[column + (row * TILE_WIDTH)] ? 1 : 0) << (7 - column);
        }

        oss << WriteByteAsHex(destPixel) << ", ";

        tileDataRunner++;
    }

    oss << "\n";
}

void saveTileSet(std::vector<Tile>& tileSet)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

	std::string outputTileDataName = "tileSet1bpp";

	int tileIndex = 0;
	int totalTiles = 0;
	oss << "unsigned char const " << outputTileDataName << "[" << tileSet.size() * EXPORT_TILE_SIZE << "] = // " << tileSet.size() << " tiles x " << EXPORT_TILE_SIZE << " bytes" << "\n";
	oss << "{\n";

	int tileCount = 0;

	for (const auto& tile : tileSet)
	{
		oss << "    // tile: " << tileCount << "\n";
		tileCount++;

		OutputTile1bpp(oss, tile.data());
        oss << "\n";
	}

	oss << "};\n\n";

    std::ofstream outFile(g_destinationPath + outputTileDataName + ".c");
    outFile << oss.str();
}


void writeStringDeclarations(std::ostringstream& oss)
{
    if (!titleScreenTextInTileMap())
    {
        oss << "extern const dl_u8 res_string_downland[14];\n";
        oss << "extern const dl_u8 res_string_writtenBy[12];\n";
        oss << "extern const dl_u8 res_string_michaelAichlmayer[18];\n";
        oss << "extern const dl_u8 res_string_copyright1983[15];\n";
        oss << "extern const dl_u8 res_string_spectralAssociates[20];\n";
        oss << "extern const dl_u8 res_string_licensedTo[13];\n";
        oss << "extern const dl_u8 res_string_tandyCorporation[18] ;\n";
        oss << "extern const dl_u8 res_string_allRightsReserved[20];\n";
        oss << "extern const dl_u8 res_string_onePlayer[11];\n";
        oss << "extern const dl_u8 res_string_twoPlayer[11];\n";
        oss << "extern const dl_u8 res_string_highScore[11];\n";
        oss << "extern const dl_u8 res_string_playerOne[11];\n";
        oss << "extern const dl_u8 res_string_playerTwo[11];\n";
    }

    oss << "extern const dl_u8 res_string_pl1[4];\n";
    oss << "extern const dl_u8 res_string_pl2[4];\n";
    oss << "extern const dl_u8 res_string_getReadyPlayerOne[21];\n";
    oss << "extern const dl_u8 res_string_getReadyPlayerTwo[21];\n";
    oss << "extern const dl_u8 res_string_chamber[8];\n";
    oss << "\n";
}

void writeStrings(const Resources& resources, std::ostringstream& oss)
{
    if (!titleScreenTextInTileMap())
    {
        saveString(resources.text_downland, "downland", oss);
        saveString(resources.text_writtenBy, "writtenBy", oss);
        saveString(resources.text_michaelAichlmayer, "michaelAichlmayer", oss);
        saveString(resources.text_copyright1983, "copyright1983", oss);
        saveString(resources.text_spectralAssociates, "spectralAssociates", oss);
        saveString(resources.text_licensedTo, "licensedTo", oss);
        saveString(resources.text_tandyCorporation, "tandyCorporation", oss);
        saveString(resources.text_allRightsReserved, "allRightsReserved", oss);
        saveString(resources.text_onePlayer, "onePlayer", oss);
        saveString(resources.text_twoPlayer, "twoPlayer", oss);
        saveString(resources.text_highScore, "highScore", oss);
        saveString(resources.text_playerOne, "playerOne", oss);
        saveString(resources.text_playerTwo, "playerTwo", oss);
    }

    saveString(resources.text_pl1, "pl1", oss);
    saveString(resources.text_pl2, "pl2", oss);
    saveString(resources.text_getReadyPlayerOne, "getReadyPlayerOne", oss);
    saveString(resources.text_getReadyPlayerTwo, "getReadyPlayerTwo", oss);
    saveString(resources.text_chamber, "chamber", oss);
    oss << "\n";
    oss << "\n";
}

void saveStringsHeader()
{
    std::ostringstream oss;

    oss << "#ifndef STRINGS_HEADER_INCLUDE_H\n";
    oss << "#define STRINGS_HEADER_INCLUDE_H\n";
    oss << "\n";

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    writeStringDeclarations(oss);

    oss << "\n";
    oss << "#endif\n";

    std::ofstream outFile(g_destinationPath + "strings.h");
    outFile << oss.str();
}

void saveStringsSource(const Resources& resources)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    writeStrings(resources, oss);

    std::ofstream outFile(g_destinationPath + "strings.c");
    outFile << oss.str();
}

void saveResourcesHeader(Resources& resources)
{
    std::ostringstream oss;

    oss << "#ifndef RESOURCES_HEADER_INCLUDE_H\n";
    oss << "#define RESOURCES_HEADER_INCLUDE_H\n";
    oss << "\n";

    oss << "#include \"base_types.h\"\n";
    oss << "#include \"resource_types.h\"\n";
    if (g_writeBackgroundDrawCommands)
    {
        oss << "#include \"background_types.h\"\n";
    }
    oss << "\n";

    if (stringsInResources())
    {
        writeStringDeclarations(oss);
    }

    oss << "extern const PickupPosition res_roomPickupPositions[50];\n";
    oss << "extern const dl_u8 res_keyPickUpDoorIndexes[20];\n";
    oss << "extern const dl_u8 res_keyPickUpDoorIndexesHardMode[20];\n";
    oss << "extern const dl_u8 res_offsetsToDoorsAlreadyActivated[16];\n";
    oss << "extern const dl_u8 res_roomsWithBouncingBall[10];\n";

    oss << "\n";
    oss << "extern const RoomResources res_roomResources[NUM_ROOMS_PLUS_TITLESCREN];\n";

    if (g_writeBackgroundDrawCommands)
    {
        oss << "\n";
        oss << "extern const BackgroundShapeDrawData res_backgroundShapeDrawData;\n";
        oss << "extern const BackgroundDrawData* res_backgroundDrawData[NUM_ROOMS_PLUS_TITLESCREN];\n";
    }

    oss << "\n";
    oss << "#endif\n";

    std::ofstream outFile(g_destinationPath + "resources.h");
    outFile << oss.str();
}

void saveResourcesSource(Resources& resources)
{
    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "#include \"resource_types.h\"\n";
    if (g_writeBackgroundDrawCommands)
    {
        oss << "#include \"background_types.h\"\n";
    }
    oss << "\n";

    if (stringsInResources())
    {
        writeStrings(resources, oss);
    }

    // pick up positions
    oss << "// pick up positions (x: 0 - 127, y: 0 - 191)\n";
    const PickupPosition* roomPickupPositions = resources.roomPickupPositions;
    oss << "const PickupPosition res_roomPickupPositions[" << std::dec << NUM_ROOMS * NUM_PICKUPS_PER_ROOM << "] = \n";
    oss << "{\n";
    for (int loop = 0; loop < NUM_ROOMS * NUM_PICKUPS_PER_ROOM; loop++)
    {
        oss << "    { ";
        oss << (dl_u16)roomPickupPositions->y << ", ";
        oss << (dl_u16)roomPickupPositions->x;
        oss << " },\n";

        roomPickupPositions++;
    }
    oss << "};\n";
    oss << "\n";

    // pick up door indexes
    oss << "// pick up door indexes\n";
    const dl_u8* keyPickUpDoorIndexes = resources.keyPickUpDoorIndexes;
    oss << "const dl_u8 res_keyPickUpDoorIndexes[20] = { ";

    for (int loop = 0; loop < 20; loop++)
    {
        oss << (dl_u16)*keyPickUpDoorIndexes << ", ";
        keyPickUpDoorIndexes++;
    }
    oss << "};\n";
    oss << "\n";

    // pick up door indexes
    oss << "// pick up door indexes (hard mode)\n";
    keyPickUpDoorIndexes = resources.keyPickUpDoorIndexesHardMode;
    oss << "const dl_u8 res_keyPickUpDoorIndexesHardMode[20] = { ";

    for (int loop = 0; loop < 20; loop++)
    {
        oss << (dl_u16)*keyPickUpDoorIndexes << ", ";
        keyPickUpDoorIndexes++;
    }
    oss << "};\n";
    oss << "\n";

    // offests to doors alread activated
    oss << "// offests to doors alread activated\n";
    const dl_u8* offsetsToDoorsAlreadyActivated = resources.offsetsToDoorsAlreadyActivated;
    oss << "const dl_u8 res_offsetsToDoorsAlreadyActivated[16] = { ";

    for (int loop = 0; loop < 16; loop++)
    {
        oss << (dl_u16)*offsetsToDoorsAlreadyActivated << ", ";
        offsetsToDoorsAlreadyActivated++;
    }
    oss << "};\n";
    oss << "\n";

    // rooms with the bouncing ball
    oss << "// rooms with the bouncing ball\n";
    const dl_u8* roomsWithBouncingBall = resources.roomsWithBouncingBall;
    oss << "const dl_u8 res_roomsWithBouncingBall[10] = { ";

    while (*roomsWithBouncingBall != 0xff)
    {
        oss << (dl_u16)*roomsWithBouncingBall << ", ";
        roomsWithBouncingBall++;
    }
    oss << "0xff };\n";
    oss << "\n";

    if (g_writeBackgroundDrawCommands)
    {
        for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
        {
            oss << "extern const BackgroundDrawData " << roomNames[loop] << "_backgroundDrawData;\n";
        }
        oss << "\n";

        oss << "const BackgroundDrawData* res_backgroundDrawData[" << NUM_ROOMS_PLUS_TITLESCREN << "] =\n";
        oss << "{\n";
        for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
        {
            oss << "    &" << roomNames[loop] << "_backgroundDrawData,\n";
        }
        oss << "};\n";
        oss << "\n";
    }

    for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
    {
        oss << "extern const dl_u8 " << roomNames[loop] << "_tileMap[32 * 24];\n";
    }
    oss << "\n";

    if (g_writeBackgroundDrawCommands)
    {
        oss << "extern const BackgroundDrawData getReadyScreen_backgroundDrawData;\n";
        oss << "\n";
    }

    for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
    {
        std::string dropSpawnPositionsName = roomNames[loop];
        dropSpawnPositionsName += "_dropSpawnPositions";

        const DropSpawnPositions& dropSpawnPositions = resources.roomResources[loop].dropSpawnPositions;

        oss << "const DropSpawnArea " << dropSpawnPositionsName << "_array[" << (dl_u16)dropSpawnPositions.spawnAreasCount << "] = \n";  
        oss << "{\n";
        for (int innerLoop = 0; innerLoop < dropSpawnPositions.spawnAreasCount; innerLoop++)
        {
            oss << "    { ";
            oss << (dl_u16)dropSpawnPositions.dropSpawnAreas[innerLoop].dropSpawnPointsCount << ", ";
            oss << (dl_u16)dropSpawnPositions.dropSpawnAreas[innerLoop].y << ", ";
            oss << (dl_u16)dropSpawnPositions.dropSpawnAreas[innerLoop].x;
            oss << " }, \n";
        }
        oss << "};\n";
        oss << "\n";
    }

    for (int loop = 0; loop < NUM_ROOMS; loop++)
    {
        const DoorInfoData& doorInfoData = resources.roomResources[loop].doorInfoData;

        oss << "const DoorInfo doorInfo" << (dl_u16)loop << "_array[" << (dl_u16)doorInfoData.drawInfosCount << "] = \n";
        oss << "{ \n";
        for (int innerLoop = 0; innerLoop < doorInfoData.drawInfosCount; innerLoop++)
        {
            const DoorInfo& doorInfo = doorInfoData.doorInfos[innerLoop];

            oss << "    { ";
            oss << (dl_u16)doorInfo.y << ", ";
            oss << (dl_u16)doorInfo.x << ", ";
            oss << (dl_u16)doorInfo.yLocationInNextRoom << ", ";
            oss << (dl_u16)doorInfo.xLocationInNextRoom << ", ";
            oss << (dl_u16)doorInfo.nextRoomNumber << ", ";
            oss << (dl_u16)doorInfo.globalDoorIndex << " },\n";
        }
        oss << "};\n";
        oss << "\n";
    }

    oss << "const RoomResources res_roomResources[NUM_ROOMS_PLUS_TITLESCREN] = \n";
    oss << "{\n";

    for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
    {
        oss << "    { ";

        oss << roomNames[loop] << "_tileMap, ";

        std::string dropSpawnPositionsName = roomNames[loop];
        dropSpawnPositionsName += "_dropSpawnPositions_array";
        const DropSpawnPositions& dropSpawnPositions = resources.roomResources[loop].dropSpawnPositions;

        oss << "{ " 
            << (dl_u16)dropSpawnPositions.spawnAreasCount
            << ", "
            << dropSpawnPositionsName
            << " }, ";

        if (loop < NUM_ROOMS)
        {
            const DoorInfoData& doorInfoData = resources.roomResources[loop].doorInfoData;

            oss << "{ " 
                << (dl_u16)doorInfoData.drawInfosCount
                << ", "
                << "doorInfo" << (dl_u16)loop << "_array"
                << " } },\n";
        }
        else
        {
            oss << "{ 0, NULL } },\n";
        }
    }


    oss << "};\n";
    oss << "\n";


    if (g_writeBackgroundDrawCommands)
    {
        saveBackgroundShapes(oss, resources);
    }

    std::ofstream outFile(g_destinationPath + "resources.c");
    outFile << oss.str();
}

void createFolder(std::string& folder)
{
    if (!std::filesystem::exists(folder)) 
    {
        // create the generated folder
        std::filesystem::create_directories(folder); 
    }
    else
    {
        // clear everything in the folder
        for (const auto& entry : std::filesystem::directory_iterator(folder)) 
        {
            std::filesystem::remove_all(entry);
        }
    }
}

// Run from a port's folder: reads downland.rom there and writes everything into generated\,
// which it clears first.
//
//   DLExporter [-background-draw-commands] [-sms | -gg | -nes]
int main(int argumentCount, char* arguments[])
{
    for (int loop = 1; loop < argumentCount; loop++)
    {
        std::string argument = arguments[loop];

        if (argument == "-background-draw-commands")
        {
            g_writeBackgroundDrawCommands = true;
        }
        else if (argument == "-sms")
        {
            g_exportTarget = ExportTarget_MasterSystem;
        }
        else if (argument == "-gg")
        {
            g_exportTarget = ExportTarget_GameGear;
        }
        else if (argument == "-nes")
        {
            g_exportTarget = ExportTarget_Nes;
        }
        else
        {
            std::cout << "unknown option: " << argument << "\n";
            std::cout << "usage: DLExporter [-background-draw-commands] [-sms | -gg | -nes]\n";
            return 1;
        }
    }

    Resources resources;

    createFolder(g_destinationPath);

    if (isSegaTarget())
    {
        g_tileMapsPath = g_destinationPath + TILE_MAPS_FOLDER_NAME + PATH_SEPARATOR;

        createFolder(g_tileMapsPath);
        createFolder(g_spritesPath);
    }

    std::cout << "**** DLExporter START\n";

    auto downlandRom = load_binary_file("downland.rom");

    ResourceLoaderBuffer_Init(downlandRom.data(), DOWNLAND_ROM_SIZE, &resources);

    dl_u8 background[FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT];
    dl_u8 background8bpp[FRAMEBUFFER_WIDTH * FRAMEBUFFER_HEIGHT];

    std::vector<Tile> tileSet;
    std::vector<TileMap> tileMaps;

    for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
    {
        drawBackground(&resources.roomResources[loop].backgroundDrawData,
                       &resources,
                       background);

        convert1bppImageTo8bppCrtEffectImage(background,
                                             background8bpp,
                                             FRAMEBUFFER_WIDTH,
                                             FRAMEBUFFER_HEIGHT,
                                             CrtColor_Blue);

        TileMap tileMap;

        buildTileMap(background8bpp, tileMap, tileSet);

        tileMaps.push_back(tileMap);

        if (g_writeBackgroundDrawCommands)
        {
            saveBackgroundDrawData(&resources.roomResources[loop].backgroundDrawData, loop);
        }
    }

    if (g_writeBackgroundDrawCommands)
    {
        // the get ready screen uses the title screen's background
        saveBackgroundDrawData(&resources.roomResources[TITLESCREEN_ROOM_INDEX].backgroundDrawData, GET_READY_ROOM_INDEX);
    }

    if (isSegaTarget())
    {
        // the terrain tiles are built at startup, so no tile set here
        saveSprites4bpp(resources);
    }
    else if (g_exportTarget == ExportTarget_Nes)
    {
        drawTitleScreenText(resources, tileMaps[TITLESCREEN_ROOM_INDEX], static_cast<dl_u16>(tileSet.size()));

        saveChr(resources, tileSet);
    }
    else
    {
        saveCharacterFont1bpp(resources.characterFont);

        saveDrop(resources.sprites_drops, "drop1bpp");
        saveCursor1bpp();

        saveTileSet(tileSet);

        saveStringsHeader();
        saveStringsSource(resources);
    }

    saveTileMapSource(tileMaps);

    saveResourcesHeader(resources);
    saveResourcesSource(resources);

    std::cout << "**** DLExporter END\n";

    return 0;
}
