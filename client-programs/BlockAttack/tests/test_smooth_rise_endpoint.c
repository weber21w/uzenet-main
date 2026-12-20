#include <assert.h>
#include <string.h>
#include "../ba_video.h"

int main(void)
{
	u8 pixels;
	u8 previous = 0u;

	memset(&ba_video, 0, sizeof(ba_video));
	for (pixels = 0u; pixels <= BA_BSIZE; pixels++) {
		BA_VideoSetScrollFromPixels(BA_FIELD_P1, pixels);
		{
			u8 expected = (u8)(((u16)pixels * 16u) / BA_BSIZE);
			if (expected > 15u) expected = 15u;
			assert(ba_video.scroll[BA_FIELD_P1] == expected);
		}
		assert(ba_video.scroll[BA_FIELD_P1] <= 15u);
		assert(ba_video.scroll[BA_FIELD_P1] >= previous);
		previous = ba_video.scroll[BA_FIELD_P1];
	}

	/* The final pre-row-commit phase must remain fully scrolled, not wrap. */
	assert(ba_video.scroll[BA_FIELD_P1] == 15u);

	BA_VideoSetScroll(BA_FIELD_P1, 16u);
	assert(ba_video.scroll[BA_FIELD_P1] == 15u);
	BA_VideoSetScroll(BA_FIELD_P1, 255u);
	assert(ba_video.scroll[BA_FIELD_P1] == 15u);
	BA_VideoSetScroll(BA_FIELD_P1, 7u);
	assert(ba_video.scroll[BA_FIELD_P1] == 7u);
	return 0;
}
