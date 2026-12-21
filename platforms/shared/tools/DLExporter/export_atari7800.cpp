// The Atari 7800's screens (-atari7800). Its sprites are saveRomSprites's.

#include "DLExporter.h"

#define SCREEN_SIZE (FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT)
#define GET_READY_TEXT_DRAW_LOCATION 0x0b66
#define TEXT_END 0xff

void writeScreen(const dl_u8* screen, std::ofstream& outFile)
{
    outFile.write(reinterpret_cast<const char*>(screen), SCREEN_SIZE);
}

void drawRoomBackground(const Resources& resources, int roomNumber, dl_u8* screen)
{
    drawBackground(&resources.roomResources[roomNumber].backgroundDrawData, &resources, screen);
}

void drawTitleScreen(const Resources& resources, dl_u8* screen)
{
    const dl_u8* font = resources.characterFont;

    drawRoomBackground(resources, TITLESCREEN_ROOM_INDEX, screen);

    drawText(resources.text_downland, font, screen, 0x03c9);
    drawText(resources.text_writtenBy, font, screen, 0x050a);
    drawText(resources.text_michaelAichlmayer, font, screen, 0x0647);
    drawText(resources.text_copyright1983, font, screen, 0x0789);
    drawText(resources.text_spectralAssociates, font, screen, 0x08c6);
    drawText(resources.text_licensedTo, font, screen, 0x0a0a);
    drawText(resources.text_tandyCorporation, font, screen, 0x0b47);
    drawText(resources.text_allRightsReserved, font, screen, 0x0c86);
    drawText(resources.text_onePlayer, font, screen, 0x0f05);
    drawText(resources.text_twoPlayer, font, screen, 0x0f11);
    drawText(resources.text_highScore, font, screen, 0x118b);
    drawText(resources.text_playerOne, font, screen, 0x1406);
    drawText(resources.text_playerTwo, font, screen, 0x1546);
}

// get ready uses the title screen's background
void drawGetReadyScreen(const Resources& resources, const dl_u8* text, dl_u8* screen)
{
    drawRoomBackground(resources, TITLESCREEN_ROOM_INDEX, screen);
    drawText(text, resources.characterFont, screen, GET_READY_TEXT_DRAW_LOCATION);
}

// a chamber with its fixed text. The score and timer aren't drawn.
void drawChamberScreen(const Resources& resources, dl_u8 roomNumber, const dl_u8* playerText, dl_u8* screen)
{
    const dl_u8* font = resources.characterFont;
    const dl_u8 roomNumberText[] = { roomNumber, TEXT_END };

    drawRoomBackground(resources, roomNumber, screen);
    drawText(playerText, font, screen, PLAYERLIVES_TEXT_DRAW_LOCATION);
    drawText(resources.text_chamber, font, screen, CHAMBER_TEXT_DRAW_LOCATION);
    drawText(roomNumberText, font, screen, CHAMBER_NUMBER_TEXT_DRAW_LOCATION);
}

// The 7800 shows whole screens as characters, so it takes the screens as the CoCo draws them,
// 32 x 192 bytes each (the Sord M5 and the Vectrex use them too):
//   screens.bin          chambers 0 to 9 without text, the title screen, get ready player one,
//                        get ready player two
//   chamber_screens.bin  each chamber with its text, for player one then player two (7800 only)
void saveScreens(const Resources& resources)
{
    std::ofstream screensFile(g_tempPath + "screens.bin", std::ios::binary);
    std::ofstream chamberScreensFile;
    dl_u8 screen[SCREEN_SIZE];

    if (g_exportTarget == ExportTarget_Atari7800)
    {
        chamberScreensFile.open(g_tempPath + "chamber_screens.bin", std::ios::binary);
    }

    for (int loop = 0; loop < NUM_ROOMS; loop++)
    {
        dl_u8 roomNumber = static_cast<dl_u8>(loop);

        drawRoomBackground(resources, roomNumber, screen);
        writeScreen(screen, screensFile);

        if (chamberScreensFile.is_open())
        {
            drawChamberScreen(resources, roomNumber, resources.text_pl1, screen);
            writeScreen(screen, chamberScreensFile);

            drawChamberScreen(resources, roomNumber, resources.text_pl2, screen);
            writeScreen(screen, chamberScreensFile);
        }
    }

    drawTitleScreen(resources, screen);
    writeScreen(screen, screensFile);

    drawGetReadyScreen(resources, resources.text_getReadyPlayerOne, screen);
    writeScreen(screen, screensFile);

    drawGetReadyScreen(resources, resources.text_getReadyPlayerTwo, screen);
    writeScreen(screen, screensFile);
}
