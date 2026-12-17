#include "../Soccer/Engine.h"
#include "../Soccer/Controls.h"
#include "Baseball.h"
#include <string.h>
uint16_t queuedActions[4];
void clearQueuedActions(){memset(queuedActions,0,sizeof queuedActions);}
void Team::init(Person* p,uint8_t controller){players=p;controllerType=controller;cooperative=false;selectedPlayer=p;secondSelectedPlayer=p+1;score=0;}
void Team::calculateCycleSelectedPlayer(){}
void Match::reset(){baseball.reset();}
char* Match::printInt(char* p,uint8_t n,bool zero){if(n>99)n=99;if(n>=10||zero)*p++='0'+n/10;*p++='0'+n%10;return p;}
void Match::regenerateScoreText(){char* p=printInt(scoreText,engine.teams[0].score);*p++='-';p=printInt(p,engine.teams[1].score);*p=0;}

void Team::count(uint8_t stat){if(stats[stat]!=255)++stats[stat];}
