#include <csd.h>
#include <sysio.h>
#include <ucm.h>
#include <cdfm.h>
#include <memory.h>
#include <stdio.h>
#include <setsys.h>
#include "audio.h"
#include "cdi_hw/video.h"
#include "cdi_hw/graphics.h"
#include "cdi_hw/input.h"

#include "base_types.h"
#include "game.h"
#include "game_data.h"
#include "joystick_data.h"

#include "game_runner.h"


void dl_memset(void* source, dl_u8 value, dl_u16 count)
{
	memset(source, value, count);
}

dl_s32 intHandler(dl_s32 sigCode)
{
	handleVideoSignal(sigCode);
}

void initSystem()
{
	intercept(intHandler);
	initVideo();
	initGraphics();
	initInput();
	initAudio();
}

void closeSystem()
{
	closeVideo();
	closeInput();
	closeAudio();
}

static dl_u8 loadSoundEffectsFile()
{
	dl_s32 bytesRead;
	dl_s32 file;

	file = open("GAME.RTF", READ_);

	if (file < 0)
	{
		return 0;
	}

	bytesRead = loadSoundEffects(file);
	close(file);

	if (bytesRead <= 0)
	{
		return 0;
	}

	return 1;
}

void updateControls()
{
	dl_u16 buttonState = readInput();

	dl_u8 leftDown = (buttonState & I_LEFT) != 0;
	dl_u8 rightDown = (buttonState & I_RIGHT) != 0;
	dl_u8 upDown = (buttonState & I_UP) != 0;
	dl_u8 downDown = (buttonState & I_DOWN) != 0;
	dl_u8 jumpDown = (buttonState & I_BUTTON_ANY) != 0;
	dl_u8 startDown = 0;

	joystickState_leftPressed = (!joystickState_leftDown) & leftDown;
	joystickState_rightPressed = (!joystickState_rightDown) & rightDown;
	joystickState_upPressed = (!joystickState_upDown) & upDown;
	joystickState_downPressed = (!joystickState_downDown) & downDown;
	joystickState_jumpPressed = (!joystickState_jumpDown) & jumpDown;
	joystickState_startPressed = (!joystickState_startDown) & startDown;

	joystickState_leftDown = leftDown;
	joystickState_rightDown = rightDown;
	joystickState_upDown = upDown;
	joystickState_downDown = downDown;
	joystickState_jumpDown = jumpDown;
	joystickState_startDown = startDown;
}

void setPalette()
{
    dl_u32 paletteData[6];

    paletteData[0] = cp_cbnk(0);                     // select bank 0 (covers indices 0-63)
    paletteData[1] = cp_clut(0, 0, 0, 0);            // 0: black
    paletteData[2] = cp_clut(1, 0, 64, 200);         // 1: blue
    paletteData[3] = cp_clut(2, 255, 128, 0);        // 2: orange
    paletteData[4] = cp_clut(3, 255, 255, 255);      // 3: white
	paletteData[5] = cp_clut(4, 0, 0, 0);			 // 4: black

    dc_wrfct(videoPath, fctA, FCT_PAL_START, 6, paletteData);
	dc_wrfct(videoPath, fctB, FCT_PAL_START, 6, paletteData);
}

int main(int argc, char* argv[])
{
	initSystem();

	loadSoundEffectsFile();

	setPalette();

	GameRunner_Init();

	dc_ssig(videoPath, SIG_BLANK, 0);

	while (1) 
	{
		if (!frameDone) 
		{
			continue; // Wait for SIG_BLANK
		}

		frameDone = 0;

		updateControls();

		if (joystickState_startPressed)
		{
			gameData_paused = !gameData_paused;
		}

		if (!gameData_paused)
		{
			Game_Update();
		}

		GameRunner_Draw();

		swapVideoBuffers();

		// setup vblank signal
		dc_ssig(videoPath, SIG_BLANK, 0);
	}

	closeSystem();
	exit(0);
}
