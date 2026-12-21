#include "joust_uzebox_runtime.h"

#ifndef JOUST_UZEBOX_DESKTOP_FRAMES
#define JOUST_UZEBOX_DESKTOP_FRAMES 16u
#endif

#if defined(JOUST_UZEBOX_DESKTOP_STUB)
int main(void)
{
	const UzeboxRuntimeVideoStats *stats;

	UzeboxRuntime_Init();
	UzeboxRuntime_RunFrames(JOUST_UZEBOX_DESKTOP_FRAMES);
	stats = UzeboxRuntime_GetVideoStats();
#if JOUST_UZEBOX_USE_MODE24_RLE
	return (stats->frame_overflow == 0u && stats->sprite_overflow_count == 0u) ? 0 : 1;
#else
	return (stats->sprite_overflow_count == 0u &&
		stats->scanline_overflow_count == 0u &&
		stats->vram_update_overflow_count == 0u &&
		stats->frame_sprite_span_overflow_count == 0u &&
		stats->frame_sprite_span_byte_stream_overflow_count == 0u) ? 0 : 1;
#endif
}
#else
int main(void)
{
	UzeboxRuntime_Init();
	for(;;){
		UzeboxRuntime_RunFrame();
	}
	return 0;
}
#endif
