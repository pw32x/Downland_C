// DLExporter: run from a port's folder, it reads the rom and writes the port's generated
// folder. This file has what every port uses: the tile maps, the terrain tiles, the resources, the
// strings and the background drawing commands, and main. Each machine's own graphics are in an
// export_*.cpp file.

#include "DLExporter.h"

std::string g_destinationPath = "generated" PATH_SEPARATOR;
std::string g_tileMapsPath = g_destinationPath;
std::string g_spritesPath = g_destinationPath + SPRITES_FOLDER_NAME + PATH_SEPARATOR;
std::string g_tempPath = g_destinationPath + TEMP_FOLDER_NAME + PATH_SEPARATOR;

ExportTarget g_exportTarget = ExportTarget_None;

bool isSegaTarget()
{
    return g_exportTarget == ExportTarget_MasterSystem || g_exportTarget == ExportTarget_GameGear;
}

// the CD-i takes the Sega sprites' pixels before they are packed into bit planes
bool writes8bppSprites()
{
    return g_exportTarget == ExportTarget_Cdi;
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

// the Atari 8-bit shows the CoCo's screen bytes as they are, the 7800 and the Sord M5 make
// their own tiles from whole screens, the Vectrex draws vectors, and the CD-i draws the
// background into its framebuffer
bool writesTileMaps()
{
    return g_exportTarget != ExportTarget_Atari8bit && g_exportTarget != ExportTarget_Atari7800 &&
           g_exportTarget != ExportTarget_SordM5 && g_exportTarget != ExportTarget_Vectrex &&
           g_exportTarget != ExportTarget_Cdi;
}

// the 7800 makes its own tile maps, but from the same terrain tiles
bool writesTerrainTiles()
{
    return writesTileMaps() || g_exportTarget == ExportTarget_Atari7800;
}

// these ports make their graphics with their own tools, from what DLExporter puts in the temp folder
bool writesToolInputs()
{
    return g_exportTarget == ExportTarget_Atari8bit || g_exportTarget == ExportTarget_Atari7800 ||
           g_exportTarget == ExportTarget_SordM5 || g_exportTarget == ExportTarget_Vectrex;
}

bool g_writeBackgroundDrawCommands = false;

extern "C"
{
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

// keep the clean background bytes under each of the screen's tiles. game_8bit reads the terrain
// from these on the ports without a 6k clean background.
void addTerrainTiles(const dl_u8* background, const TileMap& tileMap, std::vector<TerrainTile>& terrainTiles)
{
    for (int tileMapY = 0; tileMapY < TILE_MAP_HEIGHT; tileMapY++)
    {
        for (int tileMapX = 0; tileMapX < TILE_MAP_WIDTH; tileMapX++)
        {
            dl_u16 tileIndex = tileMap[tileMapX + (tileMapY * TILE_MAP_WIDTH)];

            TerrainTile terrainTile;
            for (int rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
            {
                // a tile is 8 pixels wide, so one byte of the clean background
                terrainTile[rowLoop] = background[(((tileMapY * TILE_HEIGHT) + rowLoop) * FRAMEBUFFER_PITCH) + tileMapX];
            }

            // tiles are numbered in the order they're first seen
            if (tileIndex == terrainTiles.size())
            {
                terrainTiles.push_back(terrainTile);
            }
            else if (terrainTiles[tileIndex] != terrainTile)
            {
                throw std::runtime_error("a tile covers two different sets of clean background bytes");
            }
        }
    }
}

// stored row by row instead of tile by tile: terrainTileRows[row][tile]
void saveTerrainTiles(const std::vector<TerrainTile>& terrainTiles)
{
    const int bytesPerLine = 16;

    std::ostringstream header;

    header << "#ifndef TERRAIN_TILES_INCLUDE_H\n";
    header << "#define TERRAIN_TILES_INCLUDE_H\n";
    header << "\n";
    header << "#include \"base_types.h\"\n";
    header << "\n";
    header << "#define TERRAIN_TILE_HEIGHT " << TILE_HEIGHT << "\n";
    header << "#define TERRAIN_TILE_ROW_LENGTH " << terrainTiles.size() << " // a byte for each tile\n";
    header << "extern const dl_u8 terrainTileRows[TERRAIN_TILE_HEIGHT][TERRAIN_TILE_ROW_LENGTH];\n";
    header << "\n";
    header << "#endif\n";

    std::ofstream headerFile(g_destinationPath + "terrain_tiles.h");
    headerFile << header.str();

    std::ostringstream source;

    source << "#include \"base_defines.h\"\n";
    source << "#include \"terrain_tiles.h\"\n";
    source << "\n";
    source << "#ifdef CLEAN_BACKGROUND_FROM_TILES\n";
    source << "\n";
    source << "const dl_u8 terrainTileRows[TERRAIN_TILE_HEIGHT][TERRAIN_TILE_ROW_LENGTH] =\n";
    source << "{\n";

    for (int rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
    {
        // the 7800's make_atari7800_data.py looks for these row comments
        source << "    // row " << rowLoop << "\n";
        source << "    {";

        for (size_t tileLoop = 0; tileLoop < terrainTiles.size(); tileLoop++)
        {
            if (tileLoop % bytesPerLine == 0)
            {
                source << "\n        ";
            }

            source << WriteByteAsHex(terrainTiles[tileLoop][rowLoop]) << ", ";
        }

        source << "\n    },\n";
    }

    source << "};\n";
    source << "\n";
    source << "#endif\n";

    // the 7800 puts the tiles in its room data, with tools\make_atari7800_data.py
    std::string sourceFolder = (g_exportTarget == ExportTarget_Atari7800) ? g_tempPath : g_destinationPath;
    std::ofstream sourceFile(sourceFolder + "terrain_tiles.c");
    sourceFile << source.str();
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
        oss << "extern const BackgroundDrawData* const res_backgroundDrawData[NUM_ROOMS_PLUS_TITLESCREN];\n";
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

        // const, so the table stays in rom
        oss << "const BackgroundDrawData* const res_backgroundDrawData[" << NUM_ROOMS_PLUS_TITLESCREN << "] =\n";
        oss << "{\n";
        for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
        {
            oss << "    &" << roomNames[loop] << "_backgroundDrawData,\n";
        }
        oss << "};\n";
        oss << "\n";
    }

    if (writesTileMaps())
    {
        for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
        {
            oss << "extern const dl_u8 " << roomNames[loop] << "_tileMap[32 * 24];\n";
        }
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

        if (writesTileMaps())
        {
            oss << roomNames[loop] << "_tileMap, ";
        }
        else
        {
            oss << "NULL, ";
        }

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

void printHelp()
{
    std::cout << "DLExporter: run it in a port's folder. It reads the rom and writes the generated folder.\n";
    std::cout << "usage: DLExporter -rom <downland.rom> -tms9918 | -sms | -gg | -nes | -atari8bit | -atari7800 | -sordm5 | -vectrex | -cdi [-background-draw-commands]\n";
    std::cout << "  -rom <path>                the Downland V1.1 rom. build_and_run.bat passes the one in the root folder\n";
    std::cout << "  -tms9918                   1bpp tiles and sprites: MSX, ColecoVision, SG-1000, TI-99, NABU\n";
    std::cout << "  -sms                       Master System: 4bpp sprites\n";
    std::cout << "  -gg                        Game Gear: 4bpp sprites and the small UI font\n";
    std::cout << "  -nes                       NES: one CHR file\n";
    std::cout << "  -atari8bit                 Atari 8-bit: the rom's sprites as they are\n";
    std::cout << "  -atari7800                 Atari 7800: the rom's sprites as they are, whole screens and the terrain tiles\n";
    std::cout << "  -sordm5                    Sord M5: the 7800's, and the title screen without its text\n";
    std::cout << "  -vectrex                   Vectrex: the 7800's, for its vectors and collision maps\n";
    std::cout << "  -cdi                       CD-i: the Sega sprites, one byte a pixel, and no tiles\n";
    std::cout << "  -background-draw-commands  also each room's drawing commands, for the ports that draw\n";
    std::cout << "                             the clean background into RAM (TI-99, NABU, Atari 8-bit, CD-i)\n";
}

// Run from a port's folder: reads the rom and writes everything into generated\, which it
// clears first.
//
//   DLExporter -rom <downland.rom> -tms9918 | -sms | -gg | -nes | -atari8bit | -atari7800 | -sordm5 | -vectrex | -cdi [-background-draw-commands]
int exportPort(int argumentCount, char* arguments[])
{
    std::string romPath;

    for (int loop = 1; loop < argumentCount; loop++)
    {
        std::string argument = arguments[loop];

        if (argument == "-rom" && loop + 1 < argumentCount)
        {
            loop++;
            romPath = arguments[loop];
        }
        else if (argument == "-background-draw-commands")
        {
            g_writeBackgroundDrawCommands = true;
        }
        else if (argument == "-tms9918")
        {
            g_exportTarget = ExportTarget_Tms9918;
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
        else if (argument == "-atari8bit")
        {
            g_exportTarget = ExportTarget_Atari8bit;
        }
        else if (argument == "-atari7800")
        {
            g_exportTarget = ExportTarget_Atari7800;
        }
        else if (argument == "-sordm5")
        {
            g_exportTarget = ExportTarget_SordM5;
        }
        else if (argument == "-vectrex")
        {
            g_exportTarget = ExportTarget_Vectrex;
        }
        else if (argument == "-cdi")
        {
            g_exportTarget = ExportTarget_Cdi;
        }
        else
        {
            std::cout << "unknown option: " << argument << "\n";
            printHelp();
            return 1;
        }
    }

    if (g_exportTarget == ExportTarget_None || romPath.empty())
    {
        printHelp();
        return 1;
    }

    std::cout << "**** DLExporter START\n";

    // check the rom before clearing the generated folder
    if (!std::filesystem::exists(romPath))
    {
        std::cerr << "DLExporter: no rom at " << std::filesystem::absolute(romPath).lexically_normal().string() << "\n";
        return 1;
    }

    auto downlandRom = load_binary_file(romPath);

    Resources resources;

    if (!ResourceLoaderBuffer_Init(downlandRom.data(), static_cast<dl_u32>(downlandRom.size()), &resources))
    {
        std::cerr << "DLExporter: " << romPath << " is the wrong size for the Downland V1.1 rom\n";
        return 1;
    }

    createFolder(g_destinationPath);

    if (writesToolInputs())
    {
        createFolder(g_tempPath);
    }

    if (isSegaTarget())
    {
        g_tileMapsPath = g_destinationPath + TILE_MAPS_FOLDER_NAME + PATH_SEPARATOR;

        createFolder(g_tileMapsPath);
    }

    if (isSegaTarget() || writes8bppSprites())
    {
        createFolder(g_spritesPath);
    }

    dl_u8 background[FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT];
    dl_u8 background8bpp[FRAMEBUFFER_WIDTH * FRAMEBUFFER_HEIGHT];

    std::vector<Tile> tileSet;
    std::vector<TileMap> tileMaps;
    std::vector<TerrainTile> terrainTiles;

    for (int loop = 0; loop < NUM_ROOMS_PLUS_TITLESCREN; loop++)
    {
        if (writesTerrainTiles())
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
            addTerrainTiles(background, tileMap, terrainTiles);

            tileMaps.push_back(tileMap);
        }

        if (g_writeBackgroundDrawCommands)
        {
            saveBackgroundDrawData(&resources.roomResources[loop].backgroundDrawData, loop);
        }
    }

    if (isSegaTarget() || writes8bppSprites())
    {
        // the terrain tiles are built at startup, so no tile set here
        saveSpriteSheets(resources);

        if (writes8bppSprites())
        {
            // the CD-i draws the text of its collision background with the 1bpp font
            saveCharacterFont1bpp(resources.characterFont);
        }
    }
    else if (g_exportTarget == ExportTarget_Nes)
    {
        drawTitleScreenText(resources, tileMaps[TITLESCREEN_ROOM_INDEX], static_cast<dl_u16>(tileSet.size()));

        saveChr(resources, tileSet);
    }
    else if (g_exportTarget == ExportTarget_Atari8bit)
    {
        saveRomSprites(resources);
    }
    else if (g_exportTarget == ExportTarget_Atari7800)
    {
        saveRomSprites(resources);
        saveScreens(resources);
    }
    else if (g_exportTarget == ExportTarget_SordM5)
    {
        saveRomSprites(resources);
        saveScreens(resources);
        saveTitleScreenBackground(resources);
        saveSprites1bpp(resources);
    }
    else if (g_exportTarget == ExportTarget_Vectrex)
    {
        saveRomSprites(resources);
        saveScreens(resources);
    }
    else
    {
        saveCharacterFont1bpp(resources.characterFont);

        saveDrop(resources.sprites_drops, "drop1bpp");
        saveCursor1bpp();

        saveTileSet(tileSet);
        saveSprites1bpp(resources);

        saveStringsHeader();
        saveStringsSource(resources);
    }

    if (writesTileMaps())
    {
        saveTileMapSource(tileMaps);
    }

    if (writesTerrainTiles())
    {
        saveTerrainTiles(terrainTiles);
    }

    saveResourcesHeader(resources);
    saveResourcesSource(resources);

    saveCollisionRows(resources);

    std::cout << "**** DLExporter END\n";

    return 0;
}

// print what went wrong instead of crashing without a word
int main(int argumentCount, char* arguments[])
{
    try
    {
        return exportPort(argumentCount, arguments);
    }
    catch (const std::exception& exception)
    {
        std::cerr << "DLExporter: " << exception.what() << "\n";
        return 1;
    }
}
