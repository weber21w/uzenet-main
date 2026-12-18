#include <assert.h>
#include "amoebax_render.h"
#include "amoebax_sd.h"

int main(void)
{
	AX_Match m;
	u16 guard = 0u;
	AX_RenderInit();
	AX_SDInit();
	assert(AX_SDReady());
	AX_MatchInit(&m, 0x31415926UL, AX_MODE_VERSUS, 3u);
	AX_RenderBeginMatch(6u);
	AX_RenderMatch(&m, 0u, 0u);
	assert(!AX_RenderVideoDiagCheck(4u, m.frame, 0u));
	while (guard++ < 400u && (m.board[0].pair_index < 2u || m.board[1].pair_index < 2u)) {
		AX_MatchStep(&m, BTN_DOWN, BTN_DOWN);
		assert(!AX_RenderVideoDiagCheck(3u, m.frame, 0u));
		AX_RenderMatch(&m, 0u, 0u);
		assert(!AX_RenderVideoDiagCheck(4u, m.frame, 0u));
		m.frame++;
	}
	assert(m.board[0].pair_index >= 2u && m.board[1].pair_index >= 2u);
	return 0;
}
