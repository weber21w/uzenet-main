#include "Engine.h"
#include "WolfPak.h"
#include "WolfMusic.h"
#include "WolfAudio.h"
#include "WolfSpi.h"
#include "WolfNetwork.h"
#include "UzeNet.h"
#include "WolfProfile.h"

#if defined(__AVR__)
#include <avr/io.h>
#include <avr/interrupt.h>
#include <uzebox.h>
#endif


static uint8_t Game_PgmStringWidth(const char* str)
{
	uint8_t len = 0;

	while(pgm_read_byte(str + len) != 0)
	{
		len++;
	}

	return (uint8_t)(len * (FONT_WIDTH + 1));
}

static void Game_DrawBootIntroStringCentered(const char* str, uint8_t y)
{
	uint8_t width = Game_PgmStringWidth(str);
	uint8_t x = 0;

	if(width < DISPLAYWIDTH)
	{
		x = (uint8_t)((DISPLAYWIDTH - width) >> 1);
	}

	Renderer_drawString(&engine.renderer, str, x, y);
}

static void Game_ShowBootIntro(void)
{
	clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
	Game_DrawBootIntroStringCentered(PSTR("GAME BY:"), 8);
	Game_DrawBootIntroStringCentered(PSTR("JHHOWARD(@JAMESHOWARD)"), 18);
	Game_DrawBootIntroStringCentered(PSTR("UZEBOX PORT:"), 38);
	Game_DrawBootIntroStringCentered(PSTR("D3THADD3R(LEE WEBER)"), 48);

	Wolf3D_presentDeferredFrame();
}

#if WOLF3D_FRAME_VSYNC_METER && defined(__AVR__) && !defined(HOST_BUILD)
#define GAME_FRAME_METER_SAMPLES 16

static uint16_t Game_frameMeterStart;
static uint8_t Game_frameMeterSamples[GAME_FRAME_METER_SAMPLES];
static uint8_t Game_frameMeterIndex;
static uint8_t Game_frameMeterCount;
static uint16_t Game_frameMeterSum;
static uint16_t Game_frameMeterAvgTenths;

static void Game_frameMeterBegin(void)
{
	Game_frameMeterStart = (uint16_t)GetVsyncCounter();
}

static void Game_frameMeterEndWork(void)
{
	uint16_t frameEnd = (uint16_t)GetVsyncCounter();
	uint8_t frameVsyncs = (uint8_t)(frameEnd - Game_frameMeterStart);

	if(Game_frameMeterCount < GAME_FRAME_METER_SAMPLES)
	{
		Game_frameMeterCount++;
	}
	else
	{
		Game_frameMeterSum = (uint16_t)(Game_frameMeterSum - Game_frameMeterSamples[Game_frameMeterIndex]);
	}

	Game_frameMeterSamples[Game_frameMeterIndex] = frameVsyncs;
	Game_frameMeterSum = (uint16_t)(Game_frameMeterSum + frameVsyncs);
	Game_frameMeterIndex = (uint8_t)((Game_frameMeterIndex + 1u) & (GAME_FRAME_METER_SAMPLES - 1u));

	if(Game_frameMeterCount != 0)
	{
		Game_frameMeterAvgTenths = (uint16_t)(((uint32_t)Game_frameMeterSum * 10u + (Game_frameMeterCount >> 1)) / Game_frameMeterCount);
	}
}

static void Game_drawFrameMeter(void)
{
	uint8_t whole = (uint8_t)(Game_frameMeterAvgTenths / 10u);
	uint8_t frac = (uint8_t)(Game_frameMeterAvgTenths % 10u);
	uint8_t x = 0;
	uint8_t y = 0;

	Renderer_drawStringColour(&engine.renderer, PSTR("VS:"), x, y, WOLF3D_FONT_BACKGROUND_COLOUR, WOLF3D_FONT_FOREGROUND_COLOUR);
	x = (uint8_t)(x + ((FONT_WIDTH + 1) * 3));
	if(whole > 9)
	{
		Renderer_drawGlyphColour(&engine.renderer, (char)('9' - FIRST_FONT_GLYPH), x, y, WOLF3D_FONT_BACKGROUND_COLOUR, WOLF3D_FONT_FOREGROUND_COLOUR);
	}
	else
	{
		Renderer_drawGlyphColour(&engine.renderer, (char)(whole + '0' - FIRST_FONT_GLYPH), x, y, WOLF3D_FONT_BACKGROUND_COLOUR, WOLF3D_FONT_FOREGROUND_COLOUR);
	}
	x = (uint8_t)(x + FONT_WIDTH + 1);
	Renderer_drawGlyphColour(&engine.renderer, (char)('.' - FIRST_FONT_GLYPH), x, y, WOLF3D_FONT_BACKGROUND_COLOUR, WOLF3D_FONT_FOREGROUND_COLOUR);
	x = (uint8_t)(x + FONT_WIDTH + 1);
	Renderer_drawGlyphColour(&engine.renderer, (char)(frac + '0' - FIRST_FONT_GLYPH), x, y, WOLF3D_FONT_BACKGROUND_COLOUR, WOLF3D_FONT_FOREGROUND_COLOUR);
}
#else
static void Game_frameMeterBegin(void)
{
}

static void Game_frameMeterEndWork(void)
{
}

static void Game_drawFrameMeter(void)
{
}
#endif


static void Game_drawHexDigit(uint8_t value, uint8_t x, uint8_t y)
{
	char c;

	value &= 0x0fu;
	c = (value < 10u) ? (char)('0' + value) : (char)('A' + (value - 10u));
	Renderer_drawGlyphColour(&engine.renderer, (char)(c - FIRST_FONT_GLYPH), x, y, WOLF3D_FONT_FOREGROUND_COLOUR, WOLF3D_FONT_BACKGROUND_COLOUR);
}

static void Game_drawHex8(uint8_t value, uint8_t x, uint8_t y)
{
	Game_drawHexDigit((uint8_t)(value >> 4), x, y);
	Game_drawHexDigit(value, (uint8_t)(x + FONT_WIDTH + 1), y);
}

static void Game_drawHex16(uint16_t value, uint8_t x, uint8_t y)
{
	Game_drawHex8((uint8_t)(value >> 8), x, y);
	Game_drawHex8((uint8_t)value, (uint8_t)(x + ((FONT_WIDTH + 1) * 2)), y);
}

#ifndef WOLF3D_SPI_COLLISION_DEBUG_HALT
#define WOLF3D_SPI_COLLISION_DEBUG_HALT 1
#endif

static void Game_showSpiCollisionDebugScreen(void)
{
#if WOLF3D_SPI_COLLISION_DEBUG_HALT
	uint8_t faultCode;
	uint8_t userSection;
	uint8_t consumer;
	uint8_t expectedSection;
	uint8_t actualSection;
	uint16_t count;
	uint16_t faultCount;
	uint8_t lastUserSection;
	uint8_t open;
	uint8_t underflow;

	faultCode = WolfSpi_faultCode;
	userSection = WolfSpi_faultUserSection;
	consumer = WolfSpi_faultVsyncConsumer;
	expectedSection = WolfSpi_faultExpectedSection;
	actualSection = WolfSpi_faultActualSection;
	count = WolfSpi_vsyncBlockedCount;
	faultCount = WolfSpi_faultCount;
	lastUserSection = WolfSpi_lastUserTransactionSection;
	open = WolfSpi_userTransactionOpen;
	underflow = WolfSpi_userTransactionUnderflow;

	if(userSection == WOLF_SPI_USER_SECTION_NONE)
	{
		userSection = WolfSpi_vsyncBlockedUserSection;
	}
	if(consumer == WOLF_SPI_VSYNC_CONSUMER_NONE)
	{
		consumer = WolfSpi_vsyncBlockedConsumer;
	}

	for(;;)
	{
		clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
		Renderer_drawString(&engine.renderer, PSTR("SPI FATAL ASSERT"), 5, 2);
		Renderer_drawString(&engine.renderer, PSTR("CODE:"), 5, 11);
		Game_drawHex8(faultCode, 43, 11);
		Renderer_drawString(&engine.renderer, PSTR("USER:"), 66, 11);
		Game_drawHex8(userSection, 104, 11);
		Renderer_drawString(&engine.renderer, PSTR("VCON:"), 5, 20);
		Game_drawHex8(consumer, 43, 20);
		Renderer_drawString(&engine.renderer, PSTR("VCNT:"), 66, 20);
		Game_drawHex16(count, 104, 20);
		Renderer_drawString(&engine.renderer, PSTR("EXP:"), 5, 29);
		Game_drawHex8(expectedSection, 43, 29);
		Renderer_drawString(&engine.renderer, PSTR("ACT:"), 66, 29);
		Game_drawHex8(actualSection, 104, 29);
		Renderer_drawString(&engine.renderer, PSTR("FCNT:"), 5, 38);
		Game_drawHex16(faultCount, 43, 38);
		Renderer_drawString(&engine.renderer, PSTR("LAST:"), 66, 38);
		Game_drawHex8(lastUserSection, 104, 38);
		Renderer_drawString(&engine.renderer, PSTR("OPEN:"), 5, 47);
		Game_drawHex8(open, 43, 47);
		Renderer_drawString(&engine.renderer, PSTR("UNDER:"), 66, 47);
		Game_drawHex8(underflow, 112, 47);

		Wolf3D_presentDeferredFrame();
#if defined(__AVR__) && !defined(HOST_BUILD)
		WaitVsync(1);
#endif
	}
#else
	(void)WolfSpi_vsyncBlockedCount;
#endif
}

static void Game_checkSpiCollisionDebug(void)
{
    if(WolfAudio_error)
    {
        WolfMusic_stopAllPlayback();
        clearDisplay(WOLF3D_FONT_BACKGROUND_COLOUR);
        Renderer_drawString(&engine.renderer, PSTR("ADPCM LOAD ERROR"), 5, 10);
        Renderer_drawString(&engine.renderer, WolfAudio_error == 1 ? PSTR("NEEDS 4MB SPI RAM") : PSTR("CHECK WOLF3D.PAK V2"), 5, 28);
        Wolf3D_presentDeferredFrame();
        for(;;) { }
    }
#if WOLF3D_SPI_COLLISION_DEBUG_HALT
	if(WolfSpi_faultCode != WOLF_SPI_FAULT_NONE || WolfSpi_vsyncBlockedCount != 0)
	{
		Game_showSpiCollisionDebugScreen();
	}
#endif
}

int main(void)
{
#if defined(__AVR__)
	ClearVram();
#endif
	Platform_init();
	Game_ShowBootIntro();
    WolfPak_beginLoading(120);
    WOLF_PROFILE_MARK(boot_load_begin);
    WolfPak_mountSd();
    Engine_init();
#if !WOLF3D_TITLE_SCREEN_ENABLE
    Platform_startMenuMusic();
#endif
    WolfPak_endLoading();
    WOLF_PROFILE_MARK(boot_load_end);
    Game_checkSpiCollisionDebug();
	for(;;)
	{
#if defined(__AVR__)
		uint16_t frameStarted = (uint16_t)GetVsyncCounter();
		WOLF_PROFILE_MARK(frame_begin);
		ClearVsyncFlag();
#endif
		Game_checkSpiCollisionDebug();
		Game_frameMeterBegin();
		WolfMusic_serviceFrame();
		WolfNetwork_pump();
		Game_checkSpiCollisionDebug();
		WolfAudio_service();
		WolfNetwork_pump();
		Game_checkSpiCollisionDebug();
		Platform_updateInput();
		WolfNetwork_update();
		Game_checkSpiCollisionDebug();
		WOLF_PROFILE_MARK(update_begin);
        bool tickComplete=Engine_update();
        /* A grant is acknowledged only after its simulation finishes. Send
         * the next sample while drawing, before the next update needs it. */
        if(tickComplete && engine.gameState == GameState_Playing)
            WolfNetwork_queueInputs(Platform_readInput());
		WOLF_PROFILE_MARK(update_end);
		WolfNetwork_pump();
		Game_checkSpiCollisionDebug();
		Wolf3D_beginFrame();
		WOLF_PROFILE_MARK(scene_begin);
		Engine_draw();
		WOLF_PROFILE_MARK(scene_end);
		Game_checkSpiCollisionDebug();
#ifdef DEFER_RENDER
		if(engine.gameState == GameState_Playing
#if WOLF3D_MAP_DEDICATED_SCREEN
			&& !engine.mapVisible
#endif
		)
		{
			WOLF_PROFILE_MARK(raster_begin);
			Renderer_drawDeferredFrame(&engine.renderer);
			WOLF_PROFILE_MARK(raster_end);
		}
#endif
		Game_drawFrameMeter();
		Game_checkSpiCollisionDebug();
		Wolf3D_presentDeferredFrame();
		WolfNetwork_pump();
		Game_frameMeterEndWork();
#if defined(__AVR__)
		/* Catacombs: draw the local preview, then accept a late grant during
		 * the remaining frame interval instead of sleeping over it. */
		if(!tickComplete && engine.gameState==GameState_Playing &&
		   WolfNetwork_getMode()==WolfNetworkMode_UzeNet && !UzeNet_WaitingForLevel()){
			do{
				WolfAudio_service();WolfNetwork_pump();
				if(UzeNet_InputReady()){
					if(Engine_update() && engine.gameState==GameState_Playing)
						WolfNetwork_queueInputs(Platform_readInput());
					break;
				}
			}while((uint16_t)(GetVsyncCounter()-frameStarted)<2);
		}
		WOLF_PROFILE_MARK(wait_begin);
		WolfMusic_waitFramePaced(frameStarted, 2);
		WOLF_PROFILE_MARK(wait_end);
#endif
	}
	return 0;
}
