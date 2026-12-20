// collision_rows.h and .c (all targets): the sprite rows game_8bit's player_collisions.c tests

#include "DLExporter.h"

extern "C"
{
#include "pickup_types.h"
}

#define PIXELS_PER_ROW 8
#define SPRITE_BYTES_PER_ROW 2 // every sprite here is 8 pixels of 2 bits
#define FIRST_TESTED_PLAYER_ROW 1
#define TESTED_PLAYER_ROW_SPACING 3
#define OBJECT_ROWS PICKUPS_NUM_SPRITE_ROWS // the shorter sprites end in blank rows

const char* const playerFrameNames[PLAYER_SPRITE_COUNT] =
{
    "run right 0, stand",
    "run right 1",
    "run right 2, jump",
    "run right 3",
    "climb 0",
    "climb 1",
    "run left 0, stand",
    "run left 1",
    "run left 2, jump",
    "run left 3",
};

const char* const ballFrameNames[BALL_SPRITE_COUNT] = { "round", "squished" };
const char* const birdFrameNames[BIRD_SPRITE_COUNT] = { "wings up", "wings down" };
const char* const pickupNames[PICKUP_TYPE_KEY + 1] = { "diamond", "money bag", "key" };

// why each row is split into a byte of high bits and a byte of low bits:
//
// a sprite row is 8 pixels at 2 bits per pixel, 16 bits in all. to test an object against
// the player, we shift the object's row over by how many pixels apart they are.
//
// example: a row of the ball, 3 pixels right of the player.
//
//   pixel:          0  1  2  3  4  5  6  7
//   2 bits a pixel: 00 00 11 01 01 10 00 00
//
// kept like that, moving it 3 pixels is a 6 bit shift of all 16 bits. an 8-bit cpu shifts
// 16 bits one bit at a time, with 2 instructions per bit: shift the first byte, then carry
// into the second. that's 12 shift instructions.
//
//   00 00 11 01 01 10 00 00 >> 6 = 00 00 00 00 00 11 01 01
//
// split, each pixel is 1 bit in each byte:
//
//   pixel:     01234567
//   high bits: 00100100
//   low bits:  00111000
//
// moving it 3 pixels is a 3 bit shift of each byte, 6 shift instructions. no carry between
// the bytes.
//
//   high bits: 00100100 >> 3 = 00000100
//   low bits:  00111000 >> 3 = 00000111
//
// put back together, pixels 5, 6 and 7 are 11, 01 and 01, the same as the 16 bit shift.
//
// so it's half the shifting. and a byte that's all 0 isn't shifted at all. most rows of
// the ball have no high bits, so they take 3 shift instructions instead of 12.

// splits a row of 2 bit pixels into a byte of their high bits and a byte of their low bits
void splitRow(const dl_u8* row, dl_u8& highBits, dl_u8& lowBits)
{
    dl_u16 pixels = (row[0] << 8) | row[1];

    highBits = 0;
    lowBits = 0;

    for (int loop = 0; loop < PIXELS_PER_ROW; loop++)
    {
        if (pixels & 0x8000)
        {
            highBits |= 0x80 >> loop;
        }

        if (pixels & 0x4000)
        {
            lowBits |= 0x80 >> loop;
        }

        pixels <<= 2;
    }
}

std::string writeBinary(dl_u8 value)
{
    std::string binary = " ";

    for (int loop = 0; loop < 8; loop++)
    {
        binary += (value & (0x80 >> loop)) ? '1' : '0';
    }

    return binary;
}

void writeObjectRows(std::ostringstream& oss, const dl_u8* sprite, int spriteRows, const std::string& indent)
{
    for (int rowLoop = 0; rowLoop < OBJECT_ROWS; rowLoop++)
    {
        dl_u8 highBits = 0;
        dl_u8 lowBits = 0;

        if (rowLoop < spriteRows)
        {
            splitRow(sprite + (rowLoop * SPRITE_BYTES_PER_ROW), highBits, lowBits);
        }

        oss << indent << "{ " << WriteByteAsHex(highBits) << ", " << WriteByteAsHex(lowBits) << " }, //"
            << writeBinary(highBits) << writeBinary(lowBits) << "\n";
    }
}

void writeObjectFrames(std::ostringstream& oss,
                       const std::string& declaration,
                       const dl_u8* const* sprites,
                       const char* const* names,
                       int frameCount,
                       int spriteRows)
{
    oss << "\n" << declaration << " =\n";
    oss << "{\n";

    for (int frameLoop = 0; frameLoop < frameCount; frameLoop++)
    {
        oss << "\t{ // " << names[frameLoop] << "\n";
        writeObjectRows(oss, sprites[frameLoop], spriteRows, "\t\t");
        oss << "\t},\n";
    }

    oss << "};\n";
}

// the player's tested rows: the bits under the collision mask the sprite leaves at 0, and the
// mask itself, a bit a pixel
void writePlayerRows(std::ostringstream& oss, const Resources& resources)
{
    oss << "const PlayerCollisionRow playerCollisionRows[PLAYER_SPRITE_COUNT][PLAYER_TESTED_ROWS] =\n";
    oss << "{\n";

    for (int frameLoop = 0; frameLoop < PLAYER_SPRITE_COUNT; frameLoop++)
    {
        const dl_u8* sprite = resources.sprites_player + (frameLoop * PLAYER_SPRITE_ROWS * SPRITE_BYTES_PER_ROW);
        const dl_u8* collisionMask = resources.collisionmasks_player + (frameLoop * PLAYER_COLLISION_MASK_ROWS * SPRITE_BYTES_PER_ROW);

        oss << "\t{ // " << playerFrameNames[frameLoop] << "\n";
        oss << "\t\t                      // hi byte  low byte mask\n";

        for (int rowLoop = 0; rowLoop < PLAYER_COLLISION_MASK_ROWS; rowLoop++)
        {
            int spriteRow = FIRST_TESTED_PLAYER_ROW + (rowLoop * TESTED_PLAYER_ROW_SPACING);
            dl_u8 spriteHighBits;
            dl_u8 spriteLowBits;
            dl_u8 maskHighBits;
            dl_u8 maskLowBits;

            splitRow(sprite + (spriteRow * SPRITE_BYTES_PER_ROW), spriteHighBits, spriteLowBits);
            splitRow(collisionMask + (rowLoop * SPRITE_BYTES_PER_ROW), maskHighBits, maskLowBits);

            dl_u8 highBits = maskHighBits & ~spriteHighBits;
            dl_u8 lowBits = maskLowBits & ~spriteLowBits;
            dl_u8 mask = maskHighBits | maskLowBits;

            oss << "\t\t{ " << WriteByteAsHex(highBits) << ", " << WriteByteAsHex(lowBits) << ", " << WriteByteAsHex(mask) << " }, //"
                << writeBinary(highBits) << writeBinary(lowBits) << writeBinary(mask) << "\n";
        }

        oss << "\t},\n";
    }

    oss << "};\n";
}

void saveCollisionRowsHeader()
{
    std::ostringstream oss;

    oss << "#ifndef COLLISION_ROWS_INCLUDE_H\n";
    oss << "#define COLLISION_ROWS_INCLUDE_H\n";
    oss << "\n";
    oss << "#include \"base_types.h\"\n";
    oss << "#include \"base_defines.h\"\n";
    oss << "#include \"pickup_types.h\"\n";
    oss << "\n";
    oss << "#define PLAYER_TESTED_ROWS\t" << PLAYER_COLLISION_MASK_ROWS << "\n";
    oss << "#define OBJECT_ROWS\t\t\t" << OBJECT_ROWS << " // the pickups' height. the others end in blank rows\n";
    oss << "\n";
    oss << "// the original game tests rows 1, 4, 7, 10 and 13 of the player against what's on screen.\n";
    oss << "// See Player_HasCollision in game/player.c\n";
    oss << "typedef struct\n";
    oss << "{\n";
    oss << "\t// the bits inside the collision mask that the player's sprite leaves at 0. an object bit\n";
    oss << "\t// on one of them is a hit\n";
    oss << "\tdl_u8 highBits;\n";
    oss << "\tdl_u8 lowBits;\n";
    oss << "\tdl_u8 mask; // the player's collision mask, one bit per pixel\n";
    oss << "} PlayerCollisionRow;\n";
    oss << "\n";
    oss << "// a row of an object's sprite. highBits | lowBits has a bit for each drawn pixel\n";
    oss << "typedef struct\n";
    oss << "{\n";
    oss << "\tdl_u8 highBits;\n";
    oss << "\tdl_u8 lowBits;\n";
    oss << "} ObjectCollisionRow;\n";
    oss << "\n";
    oss << "extern const PlayerCollisionRow playerCollisionRows[PLAYER_SPRITE_COUNT][PLAYER_TESTED_ROWS];\n";
    oss << "extern const ObjectCollisionRow ballCollisionRows[BALL_SPRITE_COUNT][OBJECT_ROWS];\n";
    oss << "extern const ObjectCollisionRow birdCollisionRows[BIRD_SPRITE_COUNT][OBJECT_ROWS];\n";
    oss << "extern const ObjectCollisionRow dropCollisionRows[OBJECT_ROWS];\n";
    oss << "extern const ObjectCollisionRow pickupCollisionRows[PICKUP_TYPE_KEY + 1][OBJECT_ROWS];\n";
    oss << "\n";
    oss << "#endif\n";

    std::ofstream outFile(g_destinationPath + "collision_rows.h");
    outFile << oss.str();
}

void saveCollisionRowsSource(const Resources& resources)
{
    const dl_u8* ballSprites[BALL_SPRITE_COUNT];
    const dl_u8* birdSprites[BIRD_SPRITE_COUNT];

    for (int loop = 0; loop < BALL_SPRITE_COUNT; loop++)
    {
        ballSprites[loop] = resources.sprites_bouncyBall + (loop * BALL_SPRITE_ROWS * SPRITE_BYTES_PER_ROW);
    }

    for (int loop = 0; loop < BIRD_SPRITE_COUNT; loop++)
    {
        birdSprites[loop] = resources.sprites_bird + (loop * BIRD_SPRITE_ROWS * SPRITE_BYTES_PER_ROW);
    }

    std::ostringstream oss;

    oss << "#include \"collision_rows.h\"\n";
    oss << "\n";

    writePlayerRows(oss, resources);

    writeObjectFrames(oss,
                      "const ObjectCollisionRow ballCollisionRows[BALL_SPRITE_COUNT][OBJECT_ROWS]",
                      ballSprites,
                      ballFrameNames,
                      BALL_SPRITE_COUNT,
                      BALL_SPRITE_ROWS);

    writeObjectFrames(oss,
                      "const ObjectCollisionRow birdCollisionRows[BIRD_SPRITE_COUNT][OBJECT_ROWS]",
                      birdSprites,
                      birdFrameNames,
                      BIRD_SPRITE_COUNT,
                      BIRD_SPRITE_ROWS);

    oss << "\n";
    oss << "const ObjectCollisionRow dropCollisionRows[OBJECT_ROWS] =\n";
    oss << "{\n";
    writeObjectRows(oss, resources.sprites_drops, DROP_SPRITE_ROWS, "\t");
    oss << "};\n";

    writeObjectFrames(oss,
                      "const ObjectCollisionRow pickupCollisionRows[PICKUP_TYPE_KEY + 1][OBJECT_ROWS]",
                      resources.pickupSprites,
                      pickupNames,
                      PICKUP_TYPE_KEY + 1,
                      PICKUPS_NUM_SPRITE_ROWS);

    std::ofstream outFile(g_destinationPath + "collision_rows.c");
    outFile << oss.str();
}

void saveCollisionRows(const Resources& resources)
{
    saveCollisionRowsHeader();
    saveCollisionRowsSource(resources);
}
