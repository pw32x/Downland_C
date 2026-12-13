#include "string_utils.h"

#include "base_defines.h"

// Determine each digit by subtracting its power of ten as many times as it goes, rather than by
// dividing, which usually requires linking to an expensive division function.
#define LARGEST_DIGIT_COUNT 7

static const dl_u32 powersOfTen[LARGEST_DIGIT_COUNT] = { 1000000, 100000, 10000, 1000, 100, 10, 1 };

void convertNumberToString(dl_u32 value, dl_u8* string, dl_u8 length)
{
	dl_u8 loop;
	dl_u8 index = 0;
	dl_u8 powerIndex = (dl_u8)(LARGEST_DIGIT_COUNT - (length - 1)); // length counts the end marker

	for (; powerIndex < LARGEST_DIGIT_COUNT; powerIndex++)
	{
		dl_u32 power = powersOfTen[powerIndex];
		dl_u8 digit = 0;

		while (value >= power)
		{
			value -= power;
			digit++;
		}
		string[index++] = digit;
	}

	length -= 2;

	for (loop = 0; loop < length; loop++)
	{
		if (string[loop] == CHAR_0)
			string[loop] = CHAR_SPACE;
		else
			break;
	}	
} 


void convertTimerToString(dl_u16 timerValue, dl_u8* timerString)
{
	convertNumberToString(timerValue, timerString, TIMER_STRING_SIZE);
}

void convertScoreToString(dl_u32 score, dl_u8* scoreString)
{
	convertNumberToString(score, scoreString, SCORE_STRING_SIZE);
}