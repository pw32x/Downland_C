// 4bpp sprites and fonts for the Master System and Game Gear (-sms, -gg).
// Each 8 x 8 tile is 8 rows of 4 bit planes.
// The CD-i (-cdi) takes the same sprites, for its 8bpp framebuffer.

#include "DLExporter.h"

#define BIT_PLANE_COUNT 4
#define BYTES_PER_PLANAR_TILE (TILE_HEIGHT * BIT_PLANE_COUNT)
#define DESTINATION_FONT_HEIGHT 8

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

// one byte a pixel, row by row, for the CD-i
void saveSprite8bpp(const dl_u8* spriteData, dl_u8 tileWidth, dl_u8 tileHeight, const char* name)
{
    std::ostringstream oss;
    dl_u16 width = tileWidth * TILE_WIDTH;
    dl_u16 height = tileHeight * TILE_HEIGHT;
    std::string sheetName = name;
    size_t bppPosition = sheetName.find("4bpp"); // the callers name their sheets 4bpp

    if (bppPosition != std::string::npos)
    {
        sheetName.replace(bppPosition, 4, "8bpp");
    }

    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    oss << "unsigned char const " << sheetName << "[" << width * height << "] = // " << width << " x " << height << " pixels\n";
    oss << "{\n";

    for (dl_u16 row = 0; row < height; row++)
    {
        oss << "    ";

        for (dl_u16 column = 0; column < width; column++)
        {
            oss << WriteByteAsHex(spriteData[column + (row * width)]) << ", ";
        }

        oss << "\n";
    }

    oss << "};\n\n";

    std::ofstream outFile(g_spritesPath + sheetName + ".c");
    outFile << oss.str();
}

// saves a finished sheet of 8bpp pixels the way the target wants it
void saveSpritePixels(const dl_u8* spriteData, dl_u8 tileWidth, dl_u8 tileHeight, const char* name)
{
    if (writes8bppSprites())
    {
        saveSprite8bpp(spriteData, tileWidth, tileHeight, name);
    }
    else
    {
        saveSpritePlanar(spriteData, tileWidth, tileHeight, name);
    }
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

    saveSpritePixels(destinationFont, 1, characterCount, name);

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

    saveSpritePixels(cursor8bpp, 1, 1, "cursor4bpp");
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

    saveSpritePixels(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames * 2, "playerRegen4bpp");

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

    saveSpritePixels(regenIconBuffer, regenWidth / 8, (iconImageHeight / 8) * numFrames, "playerLivesRegen4bpp");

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

    saveSpritePixels(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames, "playerSplat4bpp");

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

    saveSpritePixels(sprite8bpp, destinationWidth / 8, (destinationHeight / 8) * numFrames, name.c_str());

    delete [] sprite8bpp;
}

void saveSpriteSheets(const Resources& resources)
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
