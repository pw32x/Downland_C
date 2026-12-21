// 1bpp sprites made from the rom, for the TMS9918 ports and the Sord M5. Each sprite goes through
// the CRT artifact colours, every coloured pixel is turned on, then the hand edits in
// sprite_edits_1bpp.h are applied.

#include "DLExporter.h"
#include "sprite_edits_1bpp.h"

extern "C"
{
#include "player_types.h"
#include "dl_rand.h"
}

#define SPRITE_SHEET_WIDTH 16 // a TMS9918 sprite, so the splat loses its right 8 pixels
#define PLAYER_FRAME_SIZE (PLAYER_SPRITE_BYTES_PER_ROW * PLAYER_SPRITE_ROWS)
#define PLAYER_LEFT_STANDING_FRAME 6
#define PLAYER_REGENERATION_FRAME_COUNT 4
#define FACING_DIRECTION_COUNT 2
#define SPLAT_BYTES_PER_ROW (PLAYER_SPLAT_SPRITE_WIDTH / 8)
#define SPLAT_HIDDEN_ROWS 5 // the second splat frame is the first without its top five rows
#define LIVES_ICON_SLOT_HEIGHT 8
#define REGEN_STATIC_SEED 1 // dl_rand's starting seed, so other targets' regen sprites don't change ours

// frames stacked top to bottom, a byte a pixel, 1 is on
struct SpriteSheet
{
    int width;
    int height;
    std::vector<dl_u8> pixels;
};

// the edits for each sheet: a character a pixel, + on, - off, . as it is
using SpriteEdits = std::map<std::string, std::vector<std::string>>;

// adds rowCount rows of a rom sprite in a slot of slotHeight rows. Any CRT colour is on.
void addFrame(SpriteSheet& sheet, const dl_u8* sprite, int spriteWidth, int rowCount, int slotHeight)
{
    std::vector<dl_u8> colourPixels(spriteWidth * rowCount);

    convert1bppImageTo8bppCrtEffectImage(sprite,
                                         colourPixels.data(),
                                         spriteWidth,
                                         rowCount,
                                         CrtColor_Blue);

    int firstRow = sheet.height;
    sheet.height += slotHeight;
    sheet.pixels.resize(sheet.width * sheet.height, 0);

    for (int rowLoop = 0; rowLoop < rowCount; rowLoop++)
    {
        for (int columnLoop = 0; columnLoop < spriteWidth && columnLoop < sheet.width; columnLoop++)
        {
            if (colourPixels[columnLoop + (rowLoop * spriteWidth)])
            {
                sheet.pixels[columnLoop + ((firstRow + rowLoop) * sheet.width)] = 1;
            }
        }
    }
}

void addFrames(SpriteSheet& sheet,
               const dl_u8* sprites,
               int spriteWidth,
               int spriteRows,
               int frameCount,
               int slotHeight)
{
    int frameSize = (spriteWidth / 8) * spriteRows;

    for (int frameLoop = 0; frameLoop < frameCount; frameLoop++)
    {
        addFrame(sheet, sprites + (frameLoop * frameSize), spriteWidth, spriteRows, slotHeight);
    }
}

// the top rowCount rows of each of the sheet's frames, each in a slot of slotHeight rows
SpriteSheet makeTopsSheet(const SpriteSheet& sheet, int frameHeight, int rowCount, int slotHeight)
{
    int frameCount = sheet.height / frameHeight;
    SpriteSheet tops = { sheet.width, frameCount * slotHeight, std::vector<dl_u8>(sheet.width * frameCount * slotHeight, 0) };

    for (int frameLoop = 0; frameLoop < frameCount; frameLoop++)
    {
        std::copy_n(sheet.pixels.begin() + (frameLoop * frameHeight * sheet.width),
                    rowCount * sheet.width,
                    tops.pixels.begin() + (frameLoop * slotHeight * sheet.width));
    }

    return tops;
}

// a line with a name starts a sheet, the lines after it are its rows
SpriteEdits readSpriteEdits()
{
    std::istringstream text(spriteEdits1bpp);
    SpriteEdits edits;
    std::vector<std::string>* currentSheet = nullptr;
    std::string line;

    while (std::getline(text, line))
    {
        if (line.empty())
        {
            continue;
        }

        if (line.find_first_not_of(".+-") == std::string::npos)
        {
            if (currentSheet == nullptr)
            {
                throw std::runtime_error("sprite edits before a sheet name");
            }

            currentSheet->push_back(line);
        }
        else
        {
            currentSheet = &edits[line];
        }
    }

    return edits;
}

// the edits must fit the sheet, and only turn on what's off and off what's on, or the rom isn't
// the one they were made for
void applySpriteEdits(SpriteSheet& sheet, const SpriteEdits& edits, const std::string& name)
{
    auto found = edits.find(name);
    if (found == edits.end())
    {
        return;
    }

    const std::vector<std::string>& rows = found->second;

    if (rows.size() != static_cast<size_t>(sheet.height))
    {
        throw std::runtime_error("the sprite edits for " + name + " don't have the sheet's " + std::to_string(sheet.height) + " rows");
    }

    for (int rowLoop = 0; rowLoop < sheet.height; rowLoop++)
    {
        if (rows[rowLoop].size() != static_cast<size_t>(sheet.width))
        {
            throw std::runtime_error("the sprite edits for " + name + " aren't " + std::to_string(sheet.width) + " wide at row " + std::to_string(rowLoop + 1));
        }

        for (int columnLoop = 0; columnLoop < sheet.width; columnLoop++)
        {
            dl_u8& pixel = sheet.pixels[columnLoop + (rowLoop * sheet.width)];
            char edit = rows[rowLoop][columnLoop];

            if ((edit == '+' && pixel) || (edit == '-' && !pixel))
            {
                throw std::runtime_error("the sprite edits for " + name + " don't fit the rom at row " + std::to_string(rowLoop + 1));
            }

            if (edit == '+')
            {
                pixel = 1;
            }
            else if (edit == '-')
            {
                pixel = 0;
            }
        }
    }
}

// where the sheets go, and each saved sheet's byte size for sprites.h
struct SavedSheets
{
    std::string folder;
    std::map<std::string, int> sizes;
};

// 8 x 8 tiles, left to right then top to bottom
void saveSpriteSheet1bpp(const SpriteSheet& sheet, const std::string& name, SavedSheets& savedSheets)
{
    int tileColumns = sheet.width / TILE_WIDTH;
    int tileRows = sheet.height / TILE_HEIGHT;
    int tileCount = tileColumns * tileRows;

    std::ostringstream oss;

    oss << "#include \"base_types.h\"\n";
    oss << "\n";
    oss << "const dl_u8 " << name << "1bpp[" << tileCount * TILE_HEIGHT << "] = // " << tileCount << " tiles\n";
    oss << "{\n";

    for (int tileRowLoop = 0; tileRowLoop < tileRows; tileRowLoop++)
    {
        for (int tileColumnLoop = 0; tileColumnLoop < tileColumns; tileColumnLoop++)
        {
            for (int rowLoop = 0; rowLoop < TILE_HEIGHT; rowLoop++)
            {
                dl_u8 value = 0;
                int y = (tileRowLoop * TILE_HEIGHT) + rowLoop;

                for (int columnLoop = 0; columnLoop < TILE_WIDTH; columnLoop++)
                {
                    int x = (tileColumnLoop * TILE_WIDTH) + columnLoop;

                    if (sheet.pixels[x + (y * sheet.width)])
                    {
                        value |= 0x80 >> columnLoop; // leftmost pixel is bit 7
                    }
                }

                oss << "    " << WriteByteAsHex(value) << ",\n";
            }

            oss << "\n";
        }
    }

    oss << "};\n";

    std::ofstream outFile(savedSheets.folder + name + "1bpp.c");
    outFile << oss.str();

    savedSheets.sizes[name] = tileCount * TILE_HEIGHT;
}

void saveSpritesHeader(const SavedSheets& savedSheets)
{
    std::ostringstream oss;

    oss << "#ifndef SPRITES_H\n";
    oss << "#define SPRITES_H\n";
    oss << "\n";
    oss << "#include \"base_types.h\"\n";
    oss << "\n";

    for (const auto& savedSheet : savedSheets.sizes)
    {
        oss << "extern const dl_u8 " << savedSheet.first << "1bpp[" << savedSheet.second << "];\n";
    }

    oss << "\n";
    oss << "#endif // SPRITES_H\n";

    std::ofstream outFile(savedSheets.folder + "sprites.h");
    outFile << oss.str();
}

void saveEditedSheet(SpriteSheet& sheet, const SpriteEdits& edits, const std::string& name, SavedSheets& savedSheets)
{
    applySpriteEdits(sheet, edits, name);
    saveSpriteSheet1bpp(sheet, name, savedSheets);
}

void saveSprites1bpp(const Resources& resources)
{
    SpriteEdits edits = readSpriteEdits();
    SavedSheets savedSheets;

    // the M5 packs them with tools\pack_sprites.py
    savedSheets.folder = (g_exportTarget == ExportTarget_SordM5) ? g_tempPath : g_destinationPath;

    dl_srand(REGEN_STATIC_SEED);

    SpriteSheet ball = { SPRITE_SHEET_WIDTH, 0 };
    addFrames(ball, resources.sprites_bouncyBall, BALL_SPRITE_WIDTH, BALL_SPRITE_ROWS, BALL_SPRITE_COUNT, 8);
    saveEditedSheet(ball, edits, "ball", savedSheets);

    SpriteSheet bird = { SPRITE_SHEET_WIDTH, 0 };
    addFrames(bird, resources.sprites_bird, BIRD_SPRITE_WIDTH, BIRD_SPRITE_ROWS, BIRD_SPRITE_COUNT, 8);
    saveEditedSheet(bird, edits, "bird", savedSheets);

    SpriteSheet diamond = { SPRITE_SHEET_WIDTH, 0 };
    addFrame(diamond, resources.sprite_diamond, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, 16);
    saveEditedSheet(diamond, edits, "diamond", savedSheets);

    SpriteSheet key = { SPRITE_SHEET_WIDTH, 0 };
    addFrame(key, resources.sprite_key, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, 16);
    saveEditedSheet(key, edits, "key", savedSheets);

    SpriteSheet moneyBag = { SPRITE_SHEET_WIDTH, 0 };
    addFrame(moneyBag, resources.sprite_moneyBag, PICKUPS_NUM_SPRITE_WIDTH, PICKUPS_NUM_SPRITE_ROWS, 16);
    saveEditedSheet(moneyBag, edits, "moneyBag", savedSheets);

    SpriteSheet door = { SPRITE_SHEET_WIDTH, 0 };
    addFrame(door, resources.sprite_door, DOOR_SPRITE_WIDTH, DOOR_SPRITE_ROWS, 16);
    saveEditedSheet(door, edits, "door", savedSheets);

    SpriteSheet player = { SPRITE_SHEET_WIDTH, 0 };
    addFrames(player, resources.sprites_player, PLAYER_SPRITE_WIDTH, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_COUNT, PLAYER_SPRITE_ROWS);
    saveEditedSheet(player, edits, "player", savedSheets);

    // the lives icons are the top of each edited player frame
    SpriteSheet playerLives = makeTopsSheet(player, PLAYER_SPRITE_ROWS, PLAYERICON_NUM_SPRITE_ROWS, LIVES_ICON_SLOT_HEIGHT);
    saveEditedSheet(playerLives, edits, "playerLives", savedSheets);

    // regen: the standing frames broken up with static, four of each facing direction
    SpriteSheet playerRegen = { SPRITE_SHEET_WIDTH, 0 };
    const dl_u8* standingFrames[FACING_DIRECTION_COUNT];
    standingFrames[0] = resources.sprites_player;
    standingFrames[1] = resources.sprites_player + (PLAYER_FRAME_SIZE * PLAYER_LEFT_STANDING_FRAME);

    for (int directionLoop = 0; directionLoop < FACING_DIRECTION_COUNT; directionLoop++)
    {
        for (int frameLoop = 0; frameLoop < PLAYER_REGENERATION_FRAME_COUNT; frameLoop++)
        {
            dl_u8 regenSprite[PLAYER_FRAME_SIZE];
            memset(regenSprite, 0, sizeof(regenSprite));
            drawSprite_16PixelsWide_static_IntoSpriteBuffer(standingFrames[directionLoop], PLAYER_SPRITE_ROWS, regenSprite);

            addFrame(playerRegen, regenSprite, PLAYER_SPRITE_WIDTH, PLAYER_SPRITE_ROWS, PLAYER_SPRITE_ROWS);
        }
    }

    saveEditedSheet(playerRegen, edits, "playerRegen", savedSheets);

    SpriteSheet playerLivesRegen = makeTopsSheet(playerRegen, PLAYER_SPRITE_ROWS, PLAYERICON_NUM_SPRITE_ROWS, LIVES_ICON_SLOT_HEIGHT);
    saveEditedSheet(playerLivesRegen, edits, "playerLivesRegen", savedSheets);

    // splat, then splat without its top rows
    SpriteSheet playerSplat = { SPRITE_SHEET_WIDTH, 0 };
    addFrame(playerSplat, resources.sprite_playerSplat, PLAYER_SPLAT_SPRITE_WIDTH, PLAYER_SPLAT_SPRITE_ROWS, 16);

    dl_u8 lowerSplat[SPLAT_BYTES_PER_ROW * PLAYER_SPLAT_SPRITE_ROWS];
    memcpy(lowerSplat, resources.sprite_playerSplat, sizeof(lowerSplat));
    memset(lowerSplat, 0, SPLAT_BYTES_PER_ROW * SPLAT_HIDDEN_ROWS);
    addFrame(playerSplat, lowerSplat, PLAYER_SPLAT_SPRITE_WIDTH, PLAYER_SPLAT_SPRITE_ROWS, 16);
    saveEditedSheet(playerSplat, edits, "playerSplat", savedSheets);

    saveSpritesHeader(savedSheets);
}
