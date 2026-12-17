#ifndef TEAM_H_
#define TEAM_H_

#include <stdint.h>
#include "Defines.h"
class Person;

class Team
{
public:
	void init(Person* players, uint8_t inControllerType);
	void update();

	Person* getClosestPlayer(int16_t x, int16_t y);
	void calculateFormationPosition(uint8_t index, int16_t& outX, int16_t& outY);
	bool isTopHalf();
	void cycleSelectedPlayer(Person* person = nullptr);
	void calculateCycleSelectedPlayer();
	uint8_t inputSlot(Person* person);
	bool cooperative;
	bool cycleSecond;
	Person* secondSelectedPlayer;

	enum Controller
	{
		LocalPlayer,
		RemotePlayer,
		ComputerPlayer
	};

	uint8_t controllerType;
	Person* players;

	bool shouldCycleSelectedPlayer;
	Person* selectedPlayer;
	int16_t formationOffsetX, formationOffsetY;
#ifdef UZEBOX
    Person* pressingPlayer;
    Person* coveringPlayer;
    void prepareTactics();
    uint8_t runner,runTicks;
    enum { Shots, OnTarget, Passes, Completed };
    uint8_t stats[4];
    uint16_t possession;
    void count(uint8_t stat);
#else
    const int16_t* formation;
#endif

	uint8_t score;
};

#endif
