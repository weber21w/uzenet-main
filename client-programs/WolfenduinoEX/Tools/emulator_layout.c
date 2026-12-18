/* Build-only offsets for debugger-driven gameplay checks; never linked. */
#include <stddef.h>
#include "Engine.h"
const uint16_t test_offsets[] = {
sizeof(Engine), offsetof(Engine,gameState), offsetof(Engine,player),
offsetof(Engine,map), offsetof(Engine,frameCount), offsetof(Engine,menu),
offsetof(Player,hp), offsetof(Player,direction), offsetof(Player,weapon),
offsetof(Engine,world), sizeof(Door), offsetof(Map,currentLevel), offsetof(Engine,remotePlayer),
 offsetof(Engine,renderer)+offsetof(Renderer,view.rotSin)
};
