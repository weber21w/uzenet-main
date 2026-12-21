#include "joust7800_flash.h"
#include "joust7800_game.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"

#include <string.h>

static const u8 HscLUTArgumentBlock[15] JOUST_FLASH = {
	0x8Bu,0x23u,
	0x00u,
	0x00u,
	0x00u,0x00u,
	0xC0u,0xD9u,
	0xAFu,0x27u,
	0x11u,0xD9u,
	0x70u,0xD9u,
	0x04u
};

static const u8 HscGameLogoDisplayLists[40] JOUST_FLASH = {
	0xCDu,0x40u,0xC0u,0xF2u,0x3Cu,0x00u,0x00u,
	0xDBu,0x40u,0xC0u,0xEFu,0x30u,0x00u,0x00u,
	0xDDu,0x40u,0xC8u,0xF1u,0x30u,0x00u,0x00u,
	0xECu,0x40u,0xC8u,0xEFu,0x2Cu,0x00u,0x00u,
	0xECu,0x40u,0xC0u,0xEFu,0x2Cu,0xECu,0x80u,0xC0u,0xFFu,0xA0u,0x00u,0x00u
};

static const u8 DifficultyTextLo[4] JOUST_FLASH = {0xC0u,0xD4u,0xE6u,0xF7u};
static const u8 DifficultyTextHi[4] JOUST_FLASH = {0xD9u,0xD9u,0xD9u,0xD9u};

u8 GetHscArgumentBlockByte(u8 index)
{
	if(index >= 15u){
		return 0u;
	}
	return JOUST_READ_BYTE(HscLUTArgumentBlock, index);
}

u8 GetHscLogoDisplayListByte(u8 index)
{
	if(index >= 40u){
		return 0u;
	}
	return JOUST_READ_BYTE(HscGameLogoDisplayLists, index);
}

u8 GetHscDifficultyRegisterValue(u8 current_player, u8 difficulty)
{
	return (u8)(((difficulty & 0x03u) << 2u) | (current_player & 0x01u));
}

u8 GetHscDifficultyTextPtrLo(u8 difficulty)
{
	return JOUST_READ_BYTE(DifficultyTextLo, difficulty & 0x03u);
}

u8 GetHscDifficultyTextPtrHi(u8 difficulty)
{
	return JOUST_READ_BYTE(DifficultyTextHi, difficulty & 0x03u);
}

u8 GetHscUnavailableStatusValue(void)
{
	return 0x80u;
}

u8 GetHscStatusOrDisplayTimeResetValue(void)
{
	return 0u;
}

u8 GetHscCurrentPlayerIndex(u8 current_player)
{
	return (u8)(current_player & 0x01u);
}

bool HscScoreEntryClearsDisplayTime(u8 player_count, u8 current_player)
{
	return player_count != 0u && GetHscCurrentPlayerIndex(current_player) == 0u;
}

u8 GetHscScoreBufferByte(u8 score_byte_index, u8 score0, u8 score1, u8 score2)
{
	switch(score_byte_index){
	case 1u:
		return score0;
	case 2u:
		return score1;
	case 3u:
		return score2;
	default:
		return 0u;
	}
}

static void CopyHscArgumentBlockToRam(void)
{
	for(u8 x = 0u; x < 15u; x++){
		W8(HscArgumentBlockRam + x, GetHscArgumentBlockByte(x));
	}
}

static void CopyHscLogoDisplayListsToRam(void)
{
	for(u8 x = 0u; x < 40u; x++){
		W8(HscLogoDLRamBase + x, GetHscLogoDisplayListByte(x));
	}
}

static void CopyScoreToHscRam(u16 score_base, bool clear_leading_byte)
{
	if(clear_leading_byte){
		W8(HscScoreBuffer, GetHscScoreBufferByte(0u, R8(score_base), R8(score_base + 1u), R8(score_base + 2u)));
	}
	for(u8 x = 3u; x != 0u; x--){
		W8(HscScoreBuffer + x, GetHscScoreBufferByte(x, R8(score_base), R8(score_base + 1u), R8(score_base + 2u)));
	}
}

void RestoreCharbaseAndExit(void)
{
	W8(CHARBASE, 0xC8u);
	W8(NMIModeFlag, 0u);
}

bool InitForHsc(void)
{
	u8 difficulty;

	if(!Platform_HscPresent()){
		return false;
	}

	CopyHscArgumentBlockToRam();
	CopyHscLogoDisplayListsToRam();
	W8(NMIModeFlag, 1u);

	difficulty = R8(Temp62) & 0x03u;
	W8(0x2502u, GetHscDifficultyRegisterValue(R8(CurrentPlayer), difficulty));
	W8(HscDifficultyNamePtrLo, GetHscDifficultyTextPtrLo(difficulty));
	W8(HscDifficultyNamePtrHi, GetHscDifficultyTextPtrHi(difficulty));

	if(GetHscCurrentPlayerIndex(R8(CurrentPlayer)) != 0u){
		CopyScoreToHscRam(P1Score, true);
	}else{
		CopyScoreToHscRam(P0Score, false);
	}

	return true;
}

u8 DoHscStatusCheck(void)
{
	u8 result;

	if(!InitForHsc()){
		return GetHscUnavailableStatusValue();
	}

	W8(HscStatusOrDisplayTime, GetHscStatusOrDisplayTimeResetValue());
	result = Platform_HscStatusCheck(RP(HscArgumentBlockRam));
	return result;
}

void DoHscAttractMode(void)
{
	if(!InitForHsc()){
		return;
	}
	Platform_HscAttractMode(RP(HscArgumentBlockRam));
	RestoreCharbaseAndExit();
}

void DoHscScoreEntry(void)
{
	u8 current_player;
	u8 difficulty;

	W8(Temp62, R8(Difficulty));
	if(!InitForHsc()){
		return;
	}

	current_player = GetHscCurrentPlayerIndex(R8(CurrentPlayer));
	difficulty = R8(Temp62) & 0x03u;
	if(HscScoreEntryClearsDisplayTime(R8(PlayerCount), current_player)){
		W8(HscStatusOrDisplayTime, GetHscStatusOrDisplayTimeResetValue());
	}
	Platform_HscScoreEntry(current_player, difficulty, RP(HscScoreBuffer), RP(HscArgumentBlockRam));
	RestoreCharbaseAndExit();
}
