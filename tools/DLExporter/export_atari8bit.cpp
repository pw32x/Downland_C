// The Atari 5200's and 400/800/XL/XE's graphics (-atari8bit).

#include "DLExporter.h"

#define PLAYER_FRAME_SIZE (PLAYER_SPRITE_BYTES_PER_ROW * PLAYER_SPRITE_ROWS)
#define PLAYER_LEFT_STANDING_FRAME 6
#define PLAYER_REGENERATION_FRAME_COUNT 4
#define FACING_DIRECTION_COUNT 2
#define PICKUP_SPRITE_SIZE (2 * PICKUPS_NUM_SPRITE_ROWS)
#define DROP_SPRITE_SIZE (2 * DROP_SPRITE_ROWS)

// The player's regeneration effect: a standing frame broken up with random static. The game
// redraws the static every frame; here four frames of it are made for each facing direction.
void writePlayerRegenerationFrames(const Resources& resources, std::ofstream& outFile)
{
    dl_u8 frame[PLAYER_FRAME_SIZE];
    const dl_u8* standingFrames[FACING_DIRECTION_COUNT];

    // facing right (the first frame), then facing left
    standingFrames[0] = resources.sprites_player;
    standingFrames[1] = resources.sprites_player + (PLAYER_FRAME_SIZE * PLAYER_LEFT_STANDING_FRAME);

    for (int directionLoop = 0; directionLoop < FACING_DIRECTION_COUNT; directionLoop++)
    {
        for (int frameLoop = 0; frameLoop < PLAYER_REGENERATION_FRAME_COUNT; frameLoop++)
        {
            memset(frame, 0, sizeof(frame));
            drawSprite_16PixelsWide_static_IntoSpriteBuffer(standingFrames[directionLoop], PLAYER_SPRITE_ROWS, frame);
            outFile.write(reinterpret_cast<const char*>(frame), sizeof(frame));
        }
    }
}

void writeRomBytes(const dl_u8* bytes, int count, std::ofstream& outFile)
{
    outFile.write(reinterpret_cast<const char*>(bytes), count);
}

// The Atari 8-bit ports show the CoCo's screen bytes as they are, so they take the sprites and
// the font as the rom has them, in one file: sprites.bin, in this order:
//   player                10 frames x 16 rows x 2 bytes
//   player regeneration    8 frames x 16 rows x 2 bytes (4 facing right, 4 facing left)
//   player splat           9 rows x 3 bytes
//   ball                   2 frames x 8 rows x 2 bytes
//   bird                   2 frames x 6 rows x 2 bytes
//   diamond, money bag, key  10 rows x 2 bytes each
//   door                  16 rows x 2 bytes
//   drop                   6 rows x 2 bytes
//   character font        39 characters x 7 rows x 1 byte
void saveRomSprites(const Resources& resources)
{
    std::ofstream outFile(g_destinationPath + "sprites.bin", std::ios::binary);

    writeRomBytes(resources.sprites_player, PLAYER_FRAME_SIZE * PLAYER_SPRITE_COUNT, outFile);
    writePlayerRegenerationFrames(resources, outFile);
    writeRomBytes(resources.sprite_playerSplat, PLAYER_SPLAT_SPRITE_BYTES_PER_ROW * PLAYER_SPLAT_SPRITE_ROWS, outFile);
    writeRomBytes(resources.sprites_bouncyBall, BALL_SPRITE_BYTES_PER_ROW * BALL_SPRITE_ROWS * BALL_SPRITE_COUNT, outFile);
    writeRomBytes(resources.sprites_bird, BIRD_SPRITE_BYTES_PER_ROW * BIRD_SPRITE_ROWS * BIRD_SPRITE_COUNT, outFile);
    writeRomBytes(resources.sprite_diamond, PICKUP_SPRITE_SIZE, outFile);
    writeRomBytes(resources.sprite_moneyBag, PICKUP_SPRITE_SIZE, outFile);
    writeRomBytes(resources.sprite_key, PICKUP_SPRITE_SIZE, outFile);
    writeRomBytes(resources.sprite_door, DOOR_SPRITE_BYTES_PER_ROW * DOOR_SPRITE_ROWS, outFile);
    writeRomBytes(resources.sprites_drops, DROP_SPRITE_SIZE, outFile);
    writeRomBytes(resources.characterFont, CHARACTER_FONT_COUNT * CHARACTER_FONT_HEIGHT, outFile);
}
