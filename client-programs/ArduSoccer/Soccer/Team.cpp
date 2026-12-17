#include "Defines.h"
#include "Team.h"
#include "Person.h"
#include "MathsFunctions.h"
#include "Engine.h"

static const int16_t formationPositions[] PROGMEM =
{
	0, -64,
	64, -32,
	-64, -32,
	0, 32
};

void Team::init(Person* inPlayers, uint8_t inControllerType)
{
	players = inPlayers;
	score = 0;
	selectedPlayer = nullptr;
	secondSelectedPlayer = nullptr;
	shouldCycleSelectedPlayer = cycleSecond = cooperative = false;
	formationOffsetX = formationOffsetY = 0;
#ifdef UZEBOX
    pressingPlayer=coveringPlayer=nullptr;runTicks=runner=0;
#else
    formation=nullptr;
#endif
	controllerType = inControllerType;
}

Person* Team::getClosestPlayer(int16_t x, int16_t y)
{
	Person* closest = nullptr;
	int closestDistance = -1;

	for (int n = 0; n < PLAYERS_PER_TEAM; n++)
	{
		Person& player = players[n];
		int distance = estimateDistance(player.x, player.y, x, y);

		if (closest == nullptr || distance < closestDistance)
		{
			closest = &player;
			closestDistance = distance;
		}
	}

	return closest;
}

#define FORMATION_EDGE_SPACING 32
#define MAX_FORMATION_OFFSET_X 32
#define MAX_FORMATION_OFFSET_Y 64
#define ATTACK_Y_OFFSET 20
#define DEFEND_Y_OFFSET -64
#define GOALIE_ATTACK_Y_OFFSET 128
#define GOALIE_DEFEND_Y_OFFSET -128

void Team::calculateFormationPosition(uint8_t index, int16_t& outX, int16_t& outY)
{
	int multiplier = isTopHalf() ? 1 : -1;

	if (engine.match.state == Match::KickOff)
	{
		formationOffsetX = 0;

		if (isTopHalf())
		{
			formationOffsetY = -64;
		}
		else
		{
			formationOffsetY = 64;
		}
	}
	else if (engine.match.state == Match::GoalKick)
	{
		formationOffsetX = 0;

		if (engine.match.electedTeam && engine.match.electedTeam->isTopHalf())
		{
			formationOffsetY = 64;
		}
		else
		{
			formationOffsetY = -64;
		}
	}
	else if (engine.match.state == Match::ThrowIn)
	{
		if (engine.ball.x < BACKGROUND_WIDTH / 2)
		{
			formationOffsetX = -MAX_FORMATION_OFFSET_X;
		}
		else
		{
			formationOffsetX = MAX_FORMATION_OFFSET_X;
		}
		formationOffsetY = engine.ball.y - CENTER_MARK_Y;

		if (engine.match.electedKicker == &engine.people[index])
		{
			if (engine.ball.x < BACKGROUND_WIDTH / 2)
			{
				outX = engine.ball.x - 5;
			}
			else
			{
				outX = engine.ball.x + 5;
			}

			outY = engine.ball.y - 1;
			return;
		}
	}
	else if (engine.match.state == Match::Corner)
	{
		formationOffsetX = 0;

		if (engine.match.electedTeam && engine.match.electedTeam->isTopHalf())
		{
			formationOffsetY = 64;
		}
		else
		{
			formationOffsetY = -64;
		}

		if (engine.match.electedKicker == &engine.people[index])
		{
			if (engine.ball.x < BACKGROUND_WIDTH / 2)
			{
				outX = engine.ball.x - 6;
			}
			else
			{
				outX = engine.ball.x + 6;
			}

			outY = engine.ball.y;
			return;
		}
	}

	if (index >= PLAYERS_PER_TEAM)
		index -= PLAYERS_PER_TEAM;

	if (index == 0)
	{
		// Goalie

		if (engine.match.state == Match::GoalKick && engine.match.electedTeam == this)
		{
			// Goal kick position
			outX = engine.ball.x - 6;
			outY = isTopHalf() ? engine.ball.y - 4 : engine.ball.y + 4;
		}
		else
		{
			// Standing in goal
			outX = BACKGROUND_WIDTH / 2;
			outY = CENTER_MARK_Y - 125 * multiplier;
#ifdef UZEBOX
            int16_t intercept;
            outX=max(LEFT_POST_X2+3,min(RIGHT_POST_X1-3,128+(engine.ball.x-128)/3));
            if(!engine.ball.owner && engine.ball.goalIntercept(isTopHalf()?PITCH_TOP:PITCH_BOTTOM,intercept))
                outX=max(LEFT_POST_X2,min(RIGHT_POST_X1,intercept));
            if(engine.frameCount&(engine.settings.difficulty?1:3))outX=players[0].x;
#endif
		}
		return;
	}

	if (engine.match.state == Match::KickOff && engine.match.electedTeam == this)
	{
		if (engine.match.electedKicker == &players[index])
		{
			if (isTopHalf())
			{
				outX = CENTER_MARK_X - 4;
				outY = CENTER_MARK_Y - 4;
			}
			else
			{
				outX = CENTER_MARK_X - 4;
				outY = CENTER_MARK_Y + 4;
			}
			return;
		}
		else if (index == PLAYERS_PER_TEAM - 2)
		{
			if (isTopHalf())
			{
				outX = CENTER_MARK_X + 24;
				outY = CENTER_MARK_Y - 4;
			}
			else
			{
				outX = CENTER_MARK_X + 24;
				outY = CENTER_MARK_Y + 4;
			}
			return;
		}
	}

	index--;

	outX = (int16_t)pgm_read_word(&formationPositions[index * 2]);
	outY = (int16_t)pgm_read_word(&formationPositions[index * 2] + 1);
	outY *= multiplier;

	outX += CENTER_MARK_X + formationOffsetX;
	outY += CENTER_MARK_Y + formationOffsetY;

#ifdef UZEBOX
    if(engine.match.state==Match::Playing){
        Person* owner=engine.ball.owner;
        if(owner && owner->getTeam()==this && owner!=&players[index+1]){
            outX=owner->x+((index&1)?36:-36);
            outY=owner->y+((&players[index+1]==coveringPlayer)?-40:24+(index/2)*20)*multiplier;
        }else if(&players[index+1]==coveringPlayer && pressingPlayer!=coveringPlayer){
            outX=(engine.ball.x+CENTER_MARK_X)/2;
            outY=engine.ball.y-32*multiplier;
        }
        // A recent passer offers a forward return ball. Selected humans keep
        // their own movement; this target is used only by off-ball AI.
        if(runTicks && players[index+1].index==runner){
            outX=players[index+1].x;outY=players[index+1].y+48*multiplier;
        }
        for(uint8_t n=1;n<PLAYERS_PER_TEAM;++n){
            Person* other=players+n;
            if(other!=&players[index+1] && mabs(outX-other->x)<16 && mabs(outY-other->y)<16)
                outX+=outX<128?-24:24;
        }
    }
#endif

	if (outX < PITCH_LEFT + FORMATION_EDGE_SPACING)
	{
		outX = PITCH_LEFT + FORMATION_EDGE_SPACING;
	}
	if (outY < PITCH_TOP + FORMATION_EDGE_SPACING)
	{
		outY = PITCH_TOP + FORMATION_EDGE_SPACING;
	}
	if (outX > PITCH_RIGHT - FORMATION_EDGE_SPACING)
	{
		outX = PITCH_RIGHT - FORMATION_EDGE_SPACING;
	}
	if (outY > PITCH_BOTTOM - FORMATION_EDGE_SPACING)
	{
		outY = PITCH_BOTTOM - FORMATION_EDGE_SPACING;
	}
}

bool Team::isTopHalf()
{
	return this != &engine.teams[engine.match.matchHalf];
}

void Team::update()
{
	int multiplier = isTopHalf() ? 1 : -1;

	if (engine.match.state == Match::KickOff)
	{
		if (cooperative) calculateCycleSelectedPlayer();
		return;
	}

	formationOffsetX = engine.ball.x - CENTER_MARK_X;
	formationOffsetY = engine.ball.y - CENTER_MARK_Y;

	if (engine.ball.owner)
	{
		int offset = 0;
		if (engine.ball.owner->isGoalie())
		{
			if (engine.ball.owner->getTeam() == this)
			{
				offset = GOALIE_ATTACK_Y_OFFSET;
			}
			else
			{
				offset = GOALIE_DEFEND_Y_OFFSET;
			}
		}
		else
		{
			if (engine.ball.owner->getTeam() == this)
			{
				offset = ATTACK_Y_OFFSET;
			}
			else
			{
				offset = DEFEND_Y_OFFSET;
			}
		}

		formationOffsetY += offset * multiplier;
	}

	if (formationOffsetX < -MAX_FORMATION_OFFSET_X)
		formationOffsetX = -MAX_FORMATION_OFFSET_X;
	if (formationOffsetX > MAX_FORMATION_OFFSET_X)
		formationOffsetX = MAX_FORMATION_OFFSET_X;
	if (formationOffsetY < -MAX_FORMATION_OFFSET_Y)
		formationOffsetY = -MAX_FORMATION_OFFSET_Y;
	if (formationOffsetY > MAX_FORMATION_OFFSET_Y)
		formationOffsetY = MAX_FORMATION_OFFSET_Y;

	if (controllerType != Team::ComputerPlayer)
	{
		if (shouldCycleSelectedPlayer || selectedPlayer == nullptr || (cooperative && (cycleSecond || !secondSelectedPlayer)))
		{
			calculateCycleSelectedPlayer();
		}
	}
}

uint8_t Team::inputSlot(Person* person)
{
    #ifdef UZEBOX
    if(Platform.mode!=UzeboxPlatform::Solo) {
        uint8_t wanted=this==&engine.teams[WHITE_TEAM]?0:1;
        uint8_t occurrence=person==secondSelectedPlayer && cooperative?1:0;
        for(uint8_t slot=0;slot<engine.sessionPlayers;slot++)if(engine.seatTeam(slot)==wanted) {
            if(!occurrence--)return slot;
        }
    }
#endif
    if (cooperative) return (this == &engine.teams[WHITE_TEAM] ? 0 : 1) + (person == secondSelectedPlayer ? 2 : 0);
    return controllerType == LocalPlayer ? LOCAL_PLAYER : REMOTE_PLAYER;
}

void Team::cycleSelectedPlayer(Person* person)
{
    if (cooperative && person == secondSelectedPlayer) cycleSecond = true;
    else shouldCycleSelectedPlayer = true;
}

void Team::calculateCycleSelectedPlayer()
{
    for(uint8_t seat=0;seat<(cooperative?2:1);++seat){
        Person*& selected=seat?secondSelectedPlayer:selectedPlayer;
        Person* other=cooperative?(seat?selectedPlayer:secondSelectedPlayer):nullptr;
        if(selected && selected->hasBall())continue;
        if(selected && !(seat?cycleSecond:shouldCycleSelectedPlayer))continue;
        Person* best=nullptr;int bestScore=32767;
        int16_t tx=engine.ball.x,ty=engine.ball.y;
#ifdef UZEBOX
        if(!engine.ball.owner)engine.ball.project(6,tx,ty);
#endif
        for(uint8_t i=1;i<PLAYERS_PER_TEAM;++i){
            Person* candidate=players+i;
            if(candidate==other || candidate==selected || candidate->state==Person::Fallen || candidate->state==Person::Stunned)continue;
            int score=estimateDistance(candidate->x,candidate->y,tx,ty);
            if(!candidate->isOnScreen(16))score+=32;
            if((isTopHalf()?candidate->y>ty+8:candidate->y<ty-8))score+=16;
            if(score<bestScore){best=candidate;bestScore=score;}
        }
        if(best)selected=best;
    }
    shouldCycleSelectedPlayer=cycleSecond=false;
}

#ifdef UZEBOX
void Team::prepareTactics(){
    if(runTicks){
        --runTicks;
        if(engine.match.state!=Match::Playing || (engine.ball.owner && engine.ball.owner->getTeam()!=this))runTicks=0;
    }
    pressingPlayer=coveringPlayer=nullptr;
    int16_t tx=engine.ball.x,ty=engine.ball.y;
    if(!engine.ball.owner)engine.ball.project(4,tx,ty);
    for(uint8_t role=0;role<2;++role){
        Person*& choice=role?coveringPlayer:pressingPlayer;
        int best=32767;
        for(uint8_t i=1;i<PLAYERS_PER_TEAM;++i){
            Person* p=players+i;
            if(p->state==Person::Stunned || p->state==Person::Fallen || (runTicks && p->index==runner))continue;
            if(role && (p==pressingPlayer || p==engine.ball.owner || p->isSelectedPlayer()))continue;
            int distance=estimateDistance(p->x,p->y,tx,ty);
            if(distance<best){best=distance;choice=p;}
        }
        tx=CENTER_MARK_X;ty=isTopHalf()?PITCH_TOP:PITCH_BOTTOM;
    }
}
#endif
