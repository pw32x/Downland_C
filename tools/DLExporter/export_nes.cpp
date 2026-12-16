// The NES CHR file (-nes): 256 sprite tiles, then 256 background tiles.
// Each 8 x 8 tile is 8 rows of low bits, then 8 rows of high bits.
// Also the title screen's text, which the NES has in its title screen tile map.

#include "DLExporter.h"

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
