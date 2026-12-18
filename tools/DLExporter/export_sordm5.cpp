// The Sord M5's title screen background (-sordm5). Its sprites are saveRomSprites's and its
// other screens saveScreens's.

#include "DLExporter.h"

// The M5 shows the title screen's text with font tiles, so it makes the title screen's tile map
// from its background without the text: title_screen_background.bin, 32 x 192 bytes
void saveTitleScreenBackground(const Resources& resources)
{
    std::ofstream outFile(g_destinationPath + "title_screen_background.bin", std::ios::binary);
    dl_u8 screen[FRAMEBUFFER_PITCH * FRAMEBUFFER_HEIGHT];

    drawBackground(&resources.roomResources[TITLESCREEN_ROOM_INDEX].backgroundDrawData, &resources, screen);
    outFile.write(reinterpret_cast<const char*>(screen), sizeof(screen));
}
