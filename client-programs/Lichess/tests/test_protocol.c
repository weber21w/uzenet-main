#include <assert.h>
#include <stdio.h>

#include "../LichessProtocol.h"

int main(void) {
	LchHello hello = {LCH_CL_HELLO, LCH_PROTO_VERSION, {0, 0}};
	LchMove move = {LCH_CL_MOVE, 12, 28, LCH_PROMO_NONE};
	LchMove accepted = {
		LCH_SV_MOVE_ACCEPTED, 12, 28, LCH_PROMO_NONE
	};

	assert(sizeof(hello) == 4);
	assert(sizeof(move) == 4);
	assert(sizeof(LchGameStart) == 14);
	assert(sizeof(LchClock) == 6);
	assert(sizeof(LchChallenge) == 25);
	assert(move.from_sq == 12 && move.to_sq == 28);
	assert(accepted.type == 0x8B);
	assert(LCH_TUNNEL == 6);

	puts("PASS: compact tunnel-6 Lichess protocol layout");
	return 0;
}
