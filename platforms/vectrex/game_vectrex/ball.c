#include "ball.h"
#include "dl_platform.h"
#include "resources.h"
#include "ball_events.h"

// Instead of performing fall and wall collision checks, which can be 
// expensive, we've pre-generated data that describe events when collisions 
// occur. We iterate over those events and repeat. We still perform basic
// gravity physics. 
static const BallEvents* ballEvents;
static dl_u16 ballUpdateNumber;
static const dl_u16* nextGroundEvent;
static const dl_u16* nextWallEvent;

static void startBallCycle(void)
{
	ballUpdateNumber = 0;
	nextGroundEvent = ballEvents->groundEvents;
	nextWallEvent = ballEvents->wallEvents;
}

// whether a test touches terrain on this update: the next of its update numbers is this one
static inline dl_u8 touchesOnUpdate(const dl_u16** nextEvent, dl_u16 updateNumber)
{
	if (**nextEvent == updateNumber)
	{
		(*nextEvent)++;
		return TRUE;
	}
	return FALSE;
}

dl_u8 ballData_enabled;
dl_u8 ballData_state;	// 0 - inactive
						// 1 - resetting?
						// 2 - active
						// 0xff - dying?
dl_u16 ballData_x; // high resolution position 256 pixels, 256 subpixels
dl_u16 ballData_y; // high resolution position 256 pixels, 256 subpixels
dl_u16 ballData_speedx;
dl_u16 ballData_speedy; // high resolution
dl_u8 ballData_fallStateCounter;

#define BALL_START_X 0x65 // 101
#define BALL_START_Y 0x74 // 116

#define BALL_GROUND_FREEZE_TIME 0xfb

#define BITSHIFTED_SPRITE_FRAME_SIZE (BALL_SPRITE_ROWS * 3) // rows * 3 bytes per row

void initBallPhysics(void)
{
	ballData_state = BALL_ACTIVE;
	ballData_x = SET_HIGH_BYTE(BALL_START_X);
	ballData_y = SET_HIGH_BYTE(BALL_START_Y);
	ballData_speedx = 0xffa8;
	ballData_speedy = 0;
}

void Ball_Init(dl_u8 roomNumber)
{
	const dl_u8* roomsWithBouncingBall;

	ballData_state = BALL_INACTIVE;
	ballData_enabled = FALSE;

	// check if this room uses the ball. if not, then return and
	// stay disabled.
	roomsWithBouncingBall = res_roomsWithBouncingBall;

	while (*roomsWithBouncingBall != roomNumber && *roomsWithBouncingBall != 0xff)
	{
		roomsWithBouncingBall++;
	}

	if (*roomsWithBouncingBall == 0xff)
	{
		return;
	}

	ballData_enabled = TRUE;
	ballData_fallStateCounter = 0; // unsure if should init every reset or just at room start

	ballEvents = ballEventsByRoom[roomNumber];
	startBallCycle();

	initBallPhysics();
}


void Ball_Update(void)
{
	dl_u16 updateNumber;

	if (!ballData_enabled)
		return;

	// this update's number within the period
	if (ballUpdateNumber == ballEvents->period)
	{
		startBallCycle();
	}
	updateNumber = ballUpdateNumber;
	ballUpdateNumber++;

	// we're deactivated, so activate
	if (!ballData_state)
	{
		initBallPhysics();
		return;
	}

	if ((dl_s8)ballData_fallStateCounter > 0)
	{
		// jumping up
		ballData_speedy += 0xa;
		ballData_fallStateCounter--;

		if (!ballData_fallStateCounter)
		{
			ballData_speedy = 0;
		}
	}
	else if ((dl_s8)ballData_fallStateCounter < 0)
	{
		// on ground
		ballData_fallStateCounter++;

		if (!ballData_fallStateCounter)
		{
			ballData_speedy = 0xff00;
			ballData_fallStateCounter = 0xa;
		}
	}
	else
	{
		if (touchesOnUpdate(&nextGroundEvent, updateNumber))
		{
			// we've hit the ground. stop our y speed
			// and set the counter so that we don't move
			// for a bit.
			ballData_speedy = 0xff00;
			ballData_fallStateCounter = BALL_GROUND_FREEZE_TIME; 
		}
		else
		{
			// continue falling
			ballData_speedy += 0x12;

			if (ballData_speedy > 0x100)
				ballData_speedy = 0x100;
		}
	}
	
	if ((dl_s8)ballData_fallStateCounter >= 0)
	{
		ballData_x += ballData_speedx;
		ballData_y += ballData_speedy;	

		if (touchesOnUpdate(&nextWallEvent, updateNumber))
		{
			ballData_state = 0xff;
		}
	}

	if (ballData_state == 0xff)
	{
		ballData_state = 0;
		return;
	}
}

