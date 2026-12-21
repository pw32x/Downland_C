// The TMS9918 ports' graphics (the default): 1bpp tiles, sprites and font, and the strings in
// their own strings.c. MSX, ColecoVision, SG-1000, TI-99 and NABU.

#include "DLExporter.h"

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
