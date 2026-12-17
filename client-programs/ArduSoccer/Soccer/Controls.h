#ifndef SOCCER_CONTROLS_H
#define SOCCER_CONTROLS_H
#include <stdint.h>
enum BallAction { Pass=1, Shoot, ThroughPass, LoftedPass, IconPass0 };
extern uint16_t queuedActions[4];
void clearQueuedActions();
void tickQueuedActions();
#endif
