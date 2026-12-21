#include "joust_uzebox_runtime.h"

#include "joust7800_game.h"
#include "joust_uzebox_input.h"

static u16 s_frame_count;

void UzeboxRuntime_Init(void)
{
	s_frame_count = 0u;
	ColdInit();
	StartNewGameFromMenu();
#if JOUST_UZEBOX_USE_MODE24_RLE
	JoustVideoMode24Rle_Init();
#else
	JoustVideoMode3Like_Init();
#endif
}

void UzeboxRuntime_RunFrame(void)
{
	UzeboxInput_ReadAndApply();
	Frame();
#if JOUST_UZEBOX_USE_MODE24_RLE
	JoustVideoMode24Rle_BuildAndPresent();
#else
	JoustVideoMode3Like_BuildAndPresent();
#endif
	s_frame_count = (u16)(s_frame_count + 1u);
}

void UzeboxRuntime_RunFrames(u16 frame_count)
{
	while(frame_count != 0u){
		UzeboxRuntime_RunFrame();
		frame_count = (u16)(frame_count - 1u);
	}
}

u16 UzeboxRuntime_GetFrameCount(void)
{
	return s_frame_count;
}

const UzeboxRuntimeVideoStats *UzeboxRuntime_GetVideoStats(void)
{
#if JOUST_UZEBOX_USE_MODE24_RLE
	return JoustVideoMode24Rle_GetStats();
#else
	return JoustVideoMode3Like_GetStats();
#endif
}
