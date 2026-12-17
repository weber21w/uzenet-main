#define private public
#include "../Soccer/Engine.h"
#include <stddef.h>
extern "C" const uint16_t layout[] = {
 offsetof(Engine,frameCount),offsetof(Engine,gameState),offsetof(Engine,renderer),offsetof(Engine,menu),offsetof(Engine,people),sizeof(Engine),
 offsetof(UzeboxPlatform,mode),offsetof(UzeboxPlatform,connecting),offsetof(Engine,teams),sizeof(Team),offsetof(Team,selectedPlayer),offsetof(Team,secondSelectedPlayer),offsetof(Engine,ball),sizeof(Person),DISPLAYWIDTH,DISPLAYHEIGHT,VM23_BUFFER_SIZE,offsetof(Engine,camera),offsetof(Team,controllerType),offsetof(Team,cooperative),offsetof(Person,x),offsetof(Person,y),offsetof(PlatformBase,inputState),offsetof(Engine,settings),offsetof(Engine,sessionConfigured),offsetof(Engine,teamMask),offsetof(Engine,readyMask),offsetof(Engine,match),offsetof(Match,state),offsetof(Match,timeInState),offsetof(Match,matchTimer),offsetof(Ball,owner),offsetof(Ball,lastOwner),offsetof(Ball,velocityX),offsetof(Ball,velocityY),offsetof(Ball,velocityZ),offsetof(Person,shotCharge),offsetof(Renderer,largeMessageCounter),offsetof(Person,animation)-1,offsetof(Person,animation)-2,offsetof(Team,score),offsetof(UzeboxPlatform,radarBlend),offsetof(Engine,sessionPlayers),offsetof(Person,z),offsetof(Person,animationFrame),offsetof(Team,pressingPlayer),offsetof(Team,coveringPlayer)
};
