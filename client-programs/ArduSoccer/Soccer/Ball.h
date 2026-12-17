#ifndef BALL_H_
#define BALL_H_

#include <stdint.h>
#include "Defines.h"

#define NO_BALL_OWNER 0xff

class Ball
{
public:
	void update();
	bool setPosition(int x, int y, int z = 0);

	int x, y, z;
	int16_t fixedX, fixedY, fixedZ;
	int16_t velocityX, velocityY, velocityZ;

	void setOwner(class Person* newOwner);

	class Person* owner;
	class Person* lastOwner;
	uint16_t ownerTimer;

	bool isInsideTopNet();
	bool isInsideBottomNet();
#ifdef UZEBOX
    uint8_t rollX,rollY,backspin;
    // 0: no attempt; 1/2: White/Red pass; 3/4: White/Red shot.
    uint8_t flight;
    void recordKick(bool shot);
    void roll(int16_t oldX,int16_t oldY);
    void project(uint8_t ticks,int16_t& outX,int16_t& outY);
    void landingPoint(int16_t& outX,int16_t& outY);
    uint8_t goalIntercept(int16_t goalY,int16_t& outX);
#endif

private:
	bool isColliding();
};

#endif

