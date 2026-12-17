#ifndef PLATFORM_H_
#define PLATFORM_H_

#include <stdint.h>

#include "Defines.h"

#define INPUT_BIT(x) (1 << (x))

enum
{
	Input_Dpad_Up		= INPUT_BIT(0),
	Input_Dpad_Right	= INPUT_BIT(1),
	Input_Dpad_Down		= INPUT_BIT(2),
	Input_Dpad_Left		= INPUT_BIT(3),
	Input_Btn_A			= INPUT_BIT(4),
	Input_Btn_B			= INPUT_BIT(5),
	Input_Btn_C            = INPUT_BIT(6),
    Input_Btn_L            = INPUT_BIT(6),
    Input_Btn_X            = INPUT_BIT(7),
    Input_Btn_Y            = INPUT_BIT(8),
    Input_Btn_R            = INPUT_BIT(9),
    Input_Btn_Start        = INPUT_BIT(10),
    Input_Btn_Select        = INPUT_BIT(11),
};

class PlatformBase
{
public:
	uint16_t readInput(uint8_t playerId = 0)		{ return inputState[playerId]; }
	uint16_t readInputDown(uint8_t playerId = 0) { return inputState[playerId] & (~lastInputState[playerId]); }
	uint16_t readInputUp(uint8_t playerId = 0)	{ return lastInputState[playerId] & (~inputState[playerId]); }

	bool isMuted() { return m_isMuted; }
	void setMuted(bool muted) { m_isMuted = muted; }

	uint16_t lastInputState[4];
	uint16_t inputState[4];
	bool m_isMuted : 1;
};

#endif
