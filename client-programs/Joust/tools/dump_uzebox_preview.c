#include "joust7800_game.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"
#include "joust_uzebox_backend.h"
#include "joust_uzebox_debug.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void build_path(char *dst, size_t dst_size, const char *dir, const char *name)
{
	size_t len;

	if(dst_size == 0u){
		return;
	}
	len = strlen(dir);
	if(len != 0u && dir[len - 1u] == '/'){
		(void)snprintf(dst, dst_size, "%s%s", dir, name);
	}else{
		(void)snprintf(dst, dst_size, "%s/%s", dir, name);
	}
}

int main(int argc, char **argv)
{
	const char *out_dir = argc > 1 ? argv[1] : "generated";
	unsigned long preview_frames = argc > 2 ? strtoul(argv[2], NULL, 0) : 300ul;
	char ascii_path[512];
	char ppm_path[512];
	InputState input = {0xFFu, 0x80u, 0x80u, 0xFFu};
	JoustUzeboxFrame frame;

	build_path(ascii_path, sizeof(ascii_path), out_dir, "joust_uzebox_preview.txt");
	build_path(ppm_path, sizeof(ppm_path), out_dir, "joust_uzebox_preview.ppm");

	ColdInit();
	StartNewGameFromMenu();
	Platform_SetInput(&input);
	for(unsigned long i = 0ul; i < preview_frames; i++){
		input.swcha = 0xFFu;
		input.p0_fire = 0x80u;
		if(i >= 180ul){
			input.swcha &= (u8)~0x80u;
			if(((i - 180ul) % 12ul) < 3ul){
				input.p0_fire = 0x00u;
			}
		}
		Platform_SetInput(&input);
		Frame();
	}
	/* Keep one deterministic popup active so the desktop preview validates the
	 * generated 2-cell HUD sprite path even when no score event occurred on the
	 * selected simulation frame. */
	W8(ScorePopup_ActiveTimerBase, 1u);
	W8(ScorePopup_CharDataLoBase, 0xBFu);
	W8(ScorePopup_XCoordBase, 72u);
	W8(ScorePopup_ZoneIndexBase, 11u);
	JoustUzebox_BuildFrame(&frame);
	if(JoustUzebox_DebugWriteAscii(&frame, ascii_path) != 0){
		fprintf(stderr, "failed to write %s\n", ascii_path);
		return 1;
	}
	if(JoustUzebox_DebugWritePpm(&frame, ppm_path) != 0){
		fprintf(stderr, "failed to write %s\n", ppm_path);
		return 1;
	}
	printf("wrote %s\n", ascii_path);
	printf("wrote %s\n", ppm_path);
	return 0;
}
