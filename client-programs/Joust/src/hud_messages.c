#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_ram.h"

#include <string.h>

#define SCORE_POPUP_DL_MODE_BYTE 0x60u
#define SCORE_POPUP_DL_CHAR_HI_BYTE 0x27u

static const u8 HudPlayerLifeIconCharLUT[2] JOUST_FLASH = {0x0Bu, 0x16u};
static const u8 HudPlayerLivesStartXOffsetLUT[2] JOUST_FLASH = {0x07u, 0x14u};

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
static const u8 MessageLineNumber[19] JOUST_FLASH = {
	0u,2u,3u,1u,1u,1u,1u,1u,2u,2u,3u,2u,1u,1u,1u,2u,1u,1u,1u
};

static const u8 MessageDisplayTime[19] JOUST_FLASH = {
	0x3Cu,0x46u,0x28u,0x3Cu,0x3Cu,0x3Cu,0x3Cu,0x3Cu,
	0x3Cu,0x3Cu,0x3Cu,0xF0u,0x3Cu,0x3Cu,0x3Cu,0x3Cu,
	0x3Cu,0x3Cu,0x3Cu
};

static const u16 MsgBufferAddr[4] JOUST_FLASH = {
	MessageLine0Buffer, MessageLine1Buffer, MessageLine2Buffer, MessageLine3Buffer
};

static const u8 GameMessages[19][16] JOUST_FLASH = {
	{0x00,0x00,0x00,0x00,0x00,0x29,0x17,0x28,0x1B,0x00,0x00,0x00,0x00,0x00,0x00,0x00},
	{0x23,0x24,0x1B,0x23,0x17,0x24,0x1B,0x00,0x26,0x0C,0x00,0x1F,0x0C,0x27,0x25,0x26},
	{0x00,0x00,0x18,0x27,0x2C,0x2C,0x17,0x24,0x1A,0x00,0x18,0x17,0x1E,0x26,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x1B,0x1C,0x1C,0x00,0x29,0x17,0x28,0x1B,0x00,0x00,0x00,0x00},
	{0x00,0x1C,0x20,0x17,0x1A,0x1E,0x17,0x26,0x0C,0x24,0x00,0x29,0x17,0x28,0x1B,0x00},
	{0x00,0x00,0x23,0x26,0x1B,0x24,0x24,0x2B,0x00,0x00,0x29,0x17,0x28,0x1B,0x00,0x00},
	{0x00,0x25,0x27,0x24,0x28,0x1E,0x28,0x17,0x20,0x00,0x00,0x29,0x17,0x28,0x1B,0x00},
	{0x00,0x00,0x00,0x26,0x1B,0x17,0x21,0x00,0x00,0x29,0x17,0x28,0x1B,0x00,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x23,0x20,0x17,0x2B,0x1B,0x24,0x00,0x0D,0x00,0x00,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x23,0x20,0x17,0x2B,0x1B,0x24,0x00,0x0E,0x00,0x00,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x1C,0x17,0x21,0x1B,0x00,0x00,0x0C,0x28,0x1B,0x24,0x00,0x00},
	{0x26,0x1D,0x2B,0x00,0x1C,0x17,0x21,0x1B,0x00,0x1E,0x25,0x00,0x0C,0x28,0x1B,0x24},
	{0x00,0x0F,0x0C,0x0C,0x0C,0x00,0x00,0x25,0x27,0x24,0x28,0x1E,0x28,0x17,0x20,0x00},
	{0x00,0x00,0x00,0x0F,0x0C,0x0C,0x0C,0x00,0x00,0x26,0x1B,0x17,0x21,0x00,0x00,0x00},
	{0x00,0x0F,0x0C,0x0C,0x0C,0x00,0x1C,0x20,0x17,0x1A,0x1E,0x17,0x26,0x0C,0x24,0x00},
	{0x00,0x23,0x0C,0x1E,0x22,0x26,0x25,0x00,0x17,0x29,0x17,0x24,0x1A,0x1B,0x1A,0x00},
	{0x00,0x00,0x22,0x0C,0x00,0x00,0x25,0x27,0x24,0x28,0x1E,0x28,0x17,0x20,0x00,0x00},
	{0x00,0x00,0x00,0x00,0x22,0x0C,0x00,0x00,0x26,0x1B,0x17,0x21,0x00,0x00,0x00,0x00},
	{0x00,0x00,0x22,0x0C,0x00,0x1C,0x20,0x17,0x1A,0x1E,0x17,0x26,0x0C,0x24,0x00,0x00}
};

#endif
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_SCORE_POPUP_REFERENCE)
static const u8 ScorePopupValues[6] JOUST_FLASH = {0xB3u,0xB7u,0xBBu,0xBFu,0xC3u,0xC7u};
#endif

#if defined(__AVR__) && JOUST_NATIVE_VIDEO
extern void JoustHudChar(u8 value);
#define AddCharToScoreHudString JoustHudChar
#else
static void AddCharToScoreHudString(u8 value)
{
	u8 offset = R8(Temp5E);
	W8(HudDisplayStringBuffer + offset, value);
	W8(Temp5E, (u8)(offset + 1u));
}

#endif

static void AddSpaceToScoreHudString(void)
{
	AddCharToScoreHudString(0u);
}

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_HUD_SCORE_REFERENCE)
static void UpdateSingleScoreDisplay(u16 score_base, u8 start_offset, u8 digit_base, u8 terminator)
{
	u8 x = 0u;

	W8(Temp5E, start_offset);
	while(x < 3u){
		u8 hi = (u8)(R8(score_base + x) >> 4u);
		u8 lo;
		if(hi != 0u){
			goto process_hi_digit;
		}
		AddSpaceToScoreHudString();
		lo = (u8)(R8(score_base + x) & 0x0Fu);
		if(lo != 0u){
			goto process_lo_digit;
		}
		AddSpaceToScoreHudString();
		x++;
	}
	AddCharToScoreHudString(terminator);
	return;

process_hi_digit:
	for(;;){
		u8 hi = (u8)(R8(score_base + x) >> 4u);
		AddCharToScoreHudString((u8)(hi + digit_base));
process_lo_digit:
		AddCharToScoreHudString((u8)((R8(score_base + x) & 0x0Fu) + digit_base));
		x++;
		if(x >= 3u){
			break;
		}
	}
	AddCharToScoreHudString(terminator);
}

void UpdateScoreDisplay(void)
{
	UpdateSingleScoreDisplay(P0Score, 0u, 0x01u, 0x01u);
	if(R8(PlayerCount) != 0u){
		UpdateSingleScoreDisplay(P1Score, 0x0Du, 0x0Cu, 0x0Cu);
	}
}

#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_HUD_LIVES_REFERENCE)
static void UpdateOnePlayerLivesDisplayed(u8 player)
{
	W8(Temp5E, JOUST_READ_BYTE(HudPlayerLivesStartXOffsetLUT, player));
	for(s8 y = 3; y >= 0; y--){
		u8 diff = (u8)((u8)y - R8(P0Lives + player));
		if((diff & 0x80u) == 0u){
			AddSpaceToScoreHudString();
		}else{
			AddCharToScoreHudString(JOUST_READ_BYTE(HudPlayerLifeIconCharLUT, player));
		}
	}
}

void UpdatePlayerLivesDisplayed(void)
{
	if(R8(DemoMode) != 0u){
		return;
	}
	UpdateOnePlayerLivesDisplayed(0u);
	UpdateOnePlayerLivesDisplayed(1u);
}

#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void ClearHudDisplayStringBuffer(void)
{
	memset(RP(HudDisplayStringBuffer), 0, 0x68u);
	for(u8 i = 0u; i < 4u; i++){
		W8(MessageLine0Enable + i, 0xFFu);
		W8(MessageLine0Timer + i, 0xFFu);
	}
	for(u8 i = 0u; i < 12u; i++){
		W8(ScorePopup_ActiveTimerBase + i, 0u);
	}
}

void DisplayGameMessage(u8 message_index)
{
	if(message_index >= 19u){
		return;
	}
	W8(MessageLine0Enable + JOUST_READ_BYTE(MessageLineNumber, message_index), message_index);
}

static void UpdateDLWithMessageString(u8 line, u8 message)
{
	u16 dst = JOUST_READ_WORD(MsgBufferAddr, line & 0x03u);
	for(u8 i = 0u; i < 16u; i++){
		W8(dst + i, JOUST_READ_BYTE(GameMessages[message], i));
	}
}

static void DisplayMessageAndSetTimer(u8 message)
{
	u8 line;
	if(message >= 19u){
		return;
	}
	line = JOUST_READ_BYTE(MessageLineNumber, message);
	W8(MessageLine0Timer + line, JOUST_READ_BYTE(MessageDisplayTime, message));
	UpdateDLWithMessageString(line, message);
	if(message == 0u){
		u8 hi = (u8)(R8(LevelBCD) >> 4u);
		if(hi != 0u){
			W8(HudWaveNumberDigit1, (u8)(hi + 0x0Cu));
		}
		W8(HudWaveNumberDigit2, (u8)((R8(LevelBCD) & 0x0Fu) + 0x0Cu));
	}
}

void ManageMessageTimers(void)
{
	for(s8 line = 3; line >= 0; line--){
		u8 pending = R8(MessageLine0Enable + (u8)line);
		if((pending & 0x80u) == 0u && (R8(MessageLine0Timer + (u8)line) & 0x80u) != 0u){
			DisplayMessageAndSetTimer(pending);
			W8(MessageLine0Enable + (u8)line, 0xFFu);
		}
	}

	for(s8 line = 3; line >= 0; line--){
		u8 timer = R8(MessageLine0Timer + (u8)line);
		if(timer == 0xFFu || (timer & 0x80u) != 0u){
			continue;
		}
		timer = (u8)(timer - 1u);
		W8(MessageLine0Timer + (u8)line, timer);
		if(timer == 0u){
			u16 dst = JOUST_READ_WORD(MsgBufferAddr, (u8)line);
			for(u8 i = 0u; i < 16u; i++){
				W8(dst + i, 0u);
			}
		}
	}
}

#endif
#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_SCORE_POPUP_REFERENCE)
void CreateScorePopupAtObjectLocation(void)
{
	u8 slot = 0x0Bu;
	u8 a;
	u8 value_index;

	while(slot != 0xFFu && R8(ScorePopup_ActiveTimerBase + slot) != 0u){
		slot--;
	}
	if(slot == 0xFFu){
		slot = 0x0Bu;
	}

	W8(ScorePopup_ActiveTimerBase + slot, 0x1Eu);
	a = (u8)(R8(Temp5E) - 0x10u);
	if((a & 0x80u) != 0u && a >= 0xE0u){
		W8(Temp5F, (u8)(R8(Temp5F) - 0x12u));
		a = 0u;
	}
	W8(ScorePopup_ZoneIndexBase + slot, (u8)(a >> 3u));

	a = (u8)(R8(Temp5F) - 0x26u);
	if(a >= 0x91u){
		if(a < 0xC0u){
			a = 0x90u;
		}else{
			a = 0u;
		}
	}
	W8(ScorePopup_XCoordBase + slot, a);

	value_index = R8(Temp60ScoreAdd);
	W8(ScorePopup_CharDataLoBase + slot, JOUST_READ_BYTE(ScorePopupValues, value_index % 6u));
}

#endif

#if !(defined(__AVR__) && JOUST_NATIVE_VIDEO) || defined(JOUST_C_GAMEPLAY_REFERENCE)
void ProcessScorePopups(void)
{
	for(s8 slot = 0x0B; slot >= 0; slot--){
		u8 active = R8(ScorePopup_ActiveTimerBase + (u8)slot);
#if !JOUST_NATIVE_VIDEO
		u8 zone;
		u16 ptr;
#endif
		if(active == 0u){
			continue;
		}
		W8(ScorePopup_ActiveTimerBase + (u8)slot, (u8)(active - 1u));

#if !JOUST_NATIVE_VIDEO
		zone = R8(ScorePopup_ZoneIndexBase + (u8)slot);
		if(zone >= 24u){
			continue;
		}
		ptr = (u16)(((u16)R8(DisplayListHi + zone) << 8u) | R8(DisplayListLo + zone));
		if(ptr == 0u){
			continue;
		}
		ptr = (u16)(ptr - 5u);
		W8(DisplayListLo + zone, (u8)ptr);
		W8(DisplayListHi + zone, (u8)(ptr >> 8u));
		W8(ptr + 0u, R8(ScorePopup_CharDataLoBase + (u8)slot));
		W8(ptr + 1u, SCORE_POPUP_DL_MODE_BYTE);
		W8(ptr + 2u, SCORE_POPUP_DL_CHAR_HI_BYTE);
		W8(ptr + 3u, 0x7Cu);
		W8(ptr + 4u, R8(ScorePopup_XCoordBase + (u8)slot));
#endif
	}
}
#endif
