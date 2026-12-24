#ifndef DLEXPORTER_INCLUDE_H
#define DLEXPORTER_INCLUDE_H

// What DLExporter's files share: the game core's types, where the output goes, which machine it's
// for, the tiles, and the functions one file calls in another. DLExporter.cpp has the common code
// and main; each export_*.cpp file has one machine's graphics.

#include <iostream>
#include <fstream>
#include <filesystem>
#include <vector>
#include <map>
#include <algorithm>
#include <cstddef> // for std::byte
#include <stdexcept>
#include <string>
#include <format>
#include <array>
#include <string_view>
#include <bitset>
#include <sstream>
#include <iomanip>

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
}

#ifdef _WIN64
#define PATH_SEPARATOR "\\"
#else
#define PATH_SEPARATOR "/"
#endif

// the Sega ports keep their tile maps and sprites in sub folders
#define TILE_MAPS_FOLDER_NAME "tile_maps"
#define SPRITES_FOLDER_NAME "sprites"
#define TEMP_FOLDER_NAME "temp" // files the port's own tools turn into game files

extern std::string g_destinationPath;
extern std::string g_tileMapsPath;
extern std::string g_spritesPath;
extern std::string g_tempPath;

// which machine's graphics to write
enum ExportTarget
{
    ExportTarget_None,         // no machine given: DLExporter prints its help
    ExportTarget_Tms9918,      // -tms9918: 1bpp tiles and sprites (MSX, ColecoVision, SG-1000, TI-99, NABU)
    ExportTarget_MasterSystem, // -sms: 4bpp sprites
    ExportTarget_GameGear,     // -gg: 4bpp sprites, plus the small UI font
    ExportTarget_Nes,          // -nes: one CHR file, title screen text in the title screen tile map
    ExportTarget_Atari8bit,    // -atari8bit: the rom's sprites as they are (sprites.bin), no tiles
    ExportTarget_Atari7800,    // -atari7800: the same sprites, plus whole screens and the terrain tiles
    ExportTarget_SordM5,       // -sordm5: the 7800's sprites and screens, plus the title screen without its text
    ExportTarget_Vectrex,      // -vectrex: the 7800's sprites and screens, which tools\make_vectrex_data.py turns into vectors
    ExportTarget_Cdi           // -cdi: the Sega sprites, one byte a pixel, and no tiles
};

extern ExportTarget g_exportTarget;

// -background-draw-commands: also write each room's CoCo drawing commands and the shapes
// they use, for the ports that draw the clean background into RAM (TI-99, NABU, Atari 8-bit)
extern bool g_writeBackgroundDrawCommands;

bool isSegaTarget();
bool writes8bppSprites();
bool stringsInResources();
bool titleScreenTextInTileMap();
bool writesTileMaps();
bool writesTerrainTiles();
bool writesToolInputs();

#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define TILE_SIZE (TILE_WIDTH * TILE_HEIGHT)
#define EXPORT_TILE_SIZE 8

using Tile = std::array<dl_u8, TILE_SIZE>;
using TileSet = std::vector<Tile>;
using TileMap = std::vector<dl_u16>;
using TerrainTile = std::array<dl_u8, TILE_HEIGHT>; // the clean background byte under each row of a tile

#define TILE_MAP_WIDTH (FRAMEBUFFER_WIDTH / 8)
#define TILE_MAP_HEIGHT (FRAMEBUFFER_HEIGHT / 8)
#define TILE_MAP_SIZE (TILE_MAP_WIDTH * TILE_MAP_HEIGHT)

enum CrtColor
{
    CrtColor_Blue,
    CrtColor_Orange
};

// the frames of the player's regeneration static, for each facing direction
#define NUM_REGEN_FRAMES 4

// DLExporter.cpp
extern std::string roomNames[];
std::string WriteByteAsHex(dl_u8 value);
void convert1bppImageTo8bppCrtEffectImage(const dl_u8* originalImage,
                                          dl_u8* destinationImage,
                                          dl_u16 width,
                                          dl_u16 height,
                                          enum CrtColor crtColor);
void writeStringDeclarations(std::ostringstream& oss);
void writeStrings(const Resources& resources, std::ostringstream& oss);
void createFolder(std::string& folder);

// export_tms9918.cpp: MSX, ColecoVision, SG-1000, TI-99 and NABU
void saveCharacterFont1bpp(const dl_u8* characterFont);
void saveDrop(const dl_u8* dropSprite, const std::string& name);
void saveCursor1bpp();
void saveTileSet(std::vector<Tile>& tileSet);
void saveStringsHeader();
void saveStringsSource(const Resources& resources);

// export_collision_rows.cpp
void saveCollisionRows(const Resources& resources);

// export_sprites_1bpp.cpp: the TMS9918 ports' sprites
void saveSprites1bpp(const Resources& resources);

// export_sega.cpp: Master System, Game Gear and CD-i
void saveSpriteSheets(const Resources& resources);

// export_nes.cpp
void drawTitleScreenText(const Resources& resources, TileMap& tileMap, dl_u16 firstFontTile);
void saveChr(const Resources& resources, const TileSet& tileSet);

// export_atari8bit.cpp: Atari 5200 and 400/800/XL/XE. The 7800 and the Sord M5 use these sprites too.
void saveRomSprites(const Resources& resources);

// export_atari7800.cpp. The Sord M5 uses these screens too.
void saveScreens(const Resources& resources);

// export_sordm5.cpp
void saveTitleScreenBackground(const Resources& resources);

#endif
