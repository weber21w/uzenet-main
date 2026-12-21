#define LINK_CHAT_IMPLEMENTATION
#include "LinkChat.h"

#include "Font.h"
#include "Game.h"
#include "Screen.h"
#include "SerialLink.h"
#include "SpiStore.h"

#if WITH_LINK_CHAT

#define LINK_CHAT_SPI_PAGE 0
#define LINK_CHAT_SPI_ADDR 0x0100
#define LINK_CHAT_LOG_WIDTH 28
#define LINK_CHAT_LINE_PREFIX_BYTES 4
#define LINK_CHAT_INPUT_X 8

static uint8_t chatReady;
static uint8_t chatLogNext;
static uint8_t chatLogCount;
static char chatInput[LINK_CHAT_INPUT_MAX + 1];
static uint8_t chatInputLen;
static uint8_t chatTxActive;
static uint8_t chatTxPos;
static uint8_t chatTxEndPending;
static char chatRxInput[LINK_CHAT_INPUT_MAX + 1];
static uint8_t chatRxLen;
static uint8_t chatRxPlayer;
static uint8_t chatLineBuffer[LINK_CHAT_LOG_WIDTH];

static void LinkChat_ClearTextLine(uint8_t line){
	memset(Screen_GetBuffer() + ((uint16_t)line << 7), 0, DISPLAY_WIDTH);
}

static bool LinkChat_IsPrintable(uint8_t key){
	return key >= 32 && key <= 126;
}

static uint16_t LinkChat_LineAddr(uint8_t line){
	return (uint16_t)(LINK_CHAT_SPI_ADDR + ((uint16_t)line * LINK_CHAT_LOG_WIDTH));
}

static void LinkChat_WriteLogLine(uint8_t line, uint8_t playerId, const char *message, uint8_t len){
	uint8_t n;

	chatLineBuffer[0] = 'P';
	chatLineBuffer[1] = (uint8_t)('1' + (playerId & 1));
	chatLineBuffer[2] = '>';
	chatLineBuffer[3] = ' ';
	for(n = 0; n < LINK_CHAT_LOG_WIDTH - LINK_CHAT_LINE_PREFIX_BYTES; n++){
		if(n < len && message[n] != 0)
			chatLineBuffer[LINK_CHAT_LINE_PREFIX_BYTES + n] = (uint8_t)message[n];
		else
			chatLineBuffer[LINK_CHAT_LINE_PREFIX_BYTES + n] = ' ';
	}

	// One sequential SPI transaction replaces 28 single-byte transactions.
	// This keeps UART HSYNC service responsive while a chat line is committed.
	SpiStore_Write(LINK_CHAT_SPI_PAGE, LinkChat_LineAddr(line), chatLineBuffer, LINK_CHAT_LOG_WIDTH);
}

static void LinkChat_AddLogLine(uint8_t playerId, const char *message, uint8_t len){
	if(!LinkChat_IsAvailable())
		return;

	LinkChat_WriteLogLine(chatLogNext, playerId, message, len);
	chatLogNext++;
	if(chatLogNext >= LINK_CHAT_LOG_LINES)
		chatLogNext = 0;
	if(chatLogCount < LINK_CHAT_LOG_LINES)
		chatLogCount++;
}

static void LinkChat_DrawLogBack(uint8_t back, uint8_t line){
	uint8_t logLine;
	uint8_t n;

	if(chatLogCount < back)
		return;

	logLine = (uint8_t)((chatLogNext + LINK_CHAT_LOG_LINES - back) % LINK_CHAT_LOG_LINES);
	SpiStore_Read(LINK_CHAT_SPI_PAGE, LinkChat_LineAddr(logLine), chatLineBuffer, LINK_CHAT_LOG_WIDTH);
	for(n = 0; n < LINK_CHAT_LOG_WIDTH; n++){
		if(chatLineBuffer[n] != ' ')
			Font_PrintChar((char)chatLineBuffer[n], line, (uint8_t)(n << 2), COLOUR_WHITE);
	}
}

static void LinkChat_StartSend(void){
	if(chatInputLen == 0 || chatTxActive)
		return;

	chatInput[chatInputLen] = 0;
	LinkChat_AddLogLine(Game_localPlayerId, chatInput, chatInputLen);
	chatTxActive = 1;
	chatTxPos = 0;
	chatTxEndPending = 1;
}

static void LinkChat_HandleKey(uint8_t key){
	if(key == 0)
		return;
	if(chatTxActive)
		return;

	if(key == KB_ENTER){
		LinkChat_StartSend();
		return;
	}
	if(key == KB_BCKSP){
		if(chatInputLen > 0){
			chatInputLen--;
			chatInput[chatInputLen] = 0;
		}
		return;
	}
	if(key == KB_ESC){
		chatInputLen = 0;
		chatInput[0] = 0;
		return;
	}
	if(LinkChat_IsPrintable(key) && chatInputLen < LINK_CHAT_INPUT_MAX){
		chatInput[chatInputLen++] = (char)key;
		chatInput[chatInputLen] = 0;
	}
}

void LinkChat_Init(void){
	chatReady = SpiStore_IsAvailable() ? 1 : 0;
	LinkChat_Reset();
}

void LinkChat_Reset(void){
	uint8_t line;

	chatLogNext = 0;
	chatLogCount = 0;
	chatInputLen = 0;
	chatInput[0] = 0;
	chatTxActive = 0;
	chatTxPos = 0;
	chatTxEndPending = 0;
	chatRxLen = 0;
	chatRxInput[0] = 0;
	chatRxPlayer = 1;

	if(!LinkChat_IsAvailable())
		return;

	memset(chatLineBuffer, ' ', sizeof(chatLineBuffer));
	for(line = 0; line < LINK_CHAT_LOG_LINES; line++)
		SpiStore_Write(LINK_CHAT_SPI_PAGE, LinkChat_LineAddr(line), chatLineBuffer, LINK_CHAT_LOG_WIDTH);
}

bool LinkChat_IsAvailable(void){
	return chatReady != 0 && SpiStore_IsAvailable();
}

void LinkChat_Tick(void){
	uint8_t key;

	if(!LinkChat_IsAvailable() || !Game_IsSerialMultiplayer())
		return;

	KeyboardPoll();
	if(KeyboardHasKey()){
		key = KeyboardGetKey(true);
		LinkChat_HandleKey(key);
	}
}

uint8_t LinkChat_TakeOutgoingByte(void){
	uint8_t value;

	if(!chatTxActive)
		return LINK_CHAT_BYTE_NONE;

	if(chatTxPos < chatInputLen){
		value = (uint8_t)chatInput[chatTxPos++];
		return value;
	}

	if(chatTxEndPending){
		chatTxEndPending = 0;
		chatTxActive = 0;
		chatTxPos = 0;
		chatInputLen = 0;
		chatInput[0] = 0;
		return LINK_CHAT_BYTE_END;
	}

	chatTxActive = 0;
	return LINK_CHAT_BYTE_NONE;
}

void LinkChat_ReceiveByte(uint8_t value){
	uint8_t playerId;

	if(!LinkChat_IsAvailable() || value == LINK_CHAT_BYTE_NONE)
		return;

	playerId = Game_localPlayerId ^ 1;
	if(chatRxLen == 0)
		chatRxPlayer = playerId;
	if(playerId != chatRxPlayer){
		chatRxLen = 0;
		chatRxInput[0] = 0;
		chatRxPlayer = playerId;
	}

	if(value == LINK_CHAT_BYTE_END){
		if(chatRxLen > 0)
			LinkChat_AddLogLine(chatRxPlayer, chatRxInput, chatRxLen);
		chatRxLen = 0;
		chatRxInput[0] = 0;
		return;
	}

	if(LinkChat_IsPrintable(value) && chatRxLen < LINK_CHAT_INPUT_MAX){
		chatRxInput[chatRxLen++] = (char)value;
		chatRxInput[chatRxLen] = 0;
	}
}

void LinkChat_DrawOverlay(void){
	uint8_t pingFrames;
	uint16_t pingMs;
	uint8_t n;

	if(!LinkChat_IsAvailable() || !Game_IsSerialMultiplayer())
		return;

	LinkChat_ClearTextLine(5);
	LinkChat_ClearTextLine(6);
	LinkChat_ClearTextLine(7);

	if(chatLogCount == 0){
		Font_PrintString(PSTR("CHAT READY"), 5, 0, COLOUR_WHITE);
	}else{
		LinkChat_DrawLogBack(2, 5);
		LinkChat_DrawLogBack(1, 6);
	}

	pingFrames = SerialLink_GetApproxPingFrames();
	pingMs = (uint16_t)pingFrames * 33;
	Font_PrintString(PSTR("P"), 5, 112, COLOUR_WHITE);
	Font_PrintInt(pingMs, 5, 116, COLOUR_WHITE);

	if(chatTxActive){
		Font_PrintString(PSTR("SENDING"), 7, 0, COLOUR_WHITE);
	}else{
		Font_PrintString(PSTR(">"), 7, 0, COLOUR_WHITE);
		for(n = 0; n < chatInputLen && n < LINK_CHAT_INPUT_MAX; n++)
			Font_PrintChar(chatInput[n], 7, (uint8_t)(LINK_CHAT_INPUT_X + (n << 2)), COLOUR_WHITE);
		if((Game_globalTickFrame & 16) == 0 && chatInputLen < LINK_CHAT_INPUT_MAX)
			Font_PrintChar('_', 7, (uint8_t)(LINK_CHAT_INPUT_X + (chatInputLen << 2)), COLOUR_WHITE);
	}
}

#endif
