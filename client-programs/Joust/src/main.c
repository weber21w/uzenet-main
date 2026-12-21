#include "joust7800_game.h"
#include "joust7800_platform.h"
#include "joust7800_ram.h"

#include <stdio.h>

int main(void)
{
	InputState input = {0xFFu,0x80u,0x80u,0xFFu};
	ColdInit();
	StartNewGameFromMenu();
	Platform_SetInput(&input);
	for(unsigned i = 0; i < 16u; i++){
		Frame();
	}
	printf("P0 state=%02X x=%02X y=%02X score=%02X%02X%02X lives=%02X\n",
		R8(GameObjectState), R8(GameObjectXCoordHi), R8(GameObjectYCoordHi),
		R8(P0Score), R8(P0Score + 1u), R8(P0Score + 2u), R8(P0Lives));
	return 0;
}
