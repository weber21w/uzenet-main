#include "Engine.h"
#include "Person.h"
#include "MathsFunctions.h"
#ifdef UZEBOX
#include "Controls.h"
#endif

#define ENABLE_AI_PLAYER 1

enum FrameNames
{
	SOUTH_STAND = 0,
	SOUTH_WALK1,
	SOUTH_WALK2,
	EAST_STAND,
	EAST_WALK1,
	EAST_WALK2,
	WEST_STAND,
	WEST_WALK1,
	WEST_WALK2,
	NORTH_STAND,
	NORTH_WALK1,
	NORTH_WALK2,
	FALL_RIGHT,
	EAST_TACKLE,
	SOUTH_TACKLE,
	NORTH_TACKLE,
	WEST_TACKLE,
	SOUTH_DIVE_RIGHT1,
	SOUTH_DIVE_RIGHT2,
	SOUTH_DIVE_LEFT1,
	SOUTH_DIVE_LEFT2,
	NORTH_DIVE_RIGHT1,
	NORTH_DIVE_RIGHT2,
	NORTH_DIVE_LEFT1,
	NORTH_DIVE_LEFT2
};

const uint8_t walkAnimations[] PROGMEM =
{
	NORTH_STAND, NORTH_WALK1, NORTH_STAND, NORTH_WALK2,
	EAST_STAND, EAST_WALK1, EAST_STAND, EAST_WALK2,
	SOUTH_STAND, SOUTH_WALK1, SOUTH_STAND, SOUTH_WALK2,
	WEST_STAND, WEST_WALK1, WEST_STAND, WEST_WALK2,
};

// Screen up/right/down/left map to rink-space west/south/east/north.
const uint8_t inputToDirection[16] PROGMEM={8,6,4,5,2,8,3,4,0,7,8,6,1,0,2,8};
const uint8_t directionToWalkAnimation[] PROGMEM={3,2,2,2,1,0,0,0};
const uint8_t directionToSlideTackleFrame[] PROGMEM={WEST_TACKLE,SOUTH_TACKLE,SOUTH_TACKLE,EAST_TACKLE,EAST_TACKLE,NORTH_TACKLE,NORTH_TACKLE,WEST_TACKLE};

const uint8_t directionToFallFrame[] PROGMEM =
{
	FALL_RIGHT,
	FALL_RIGHT, 
	FALL_RIGHT,
	FALL_RIGHT,
	FALL_RIGHT,
	FALL_RIGHT,
	FALL_RIGHT,
	FALL_RIGHT,
};

const int8_t directionToX[] PROGMEM =
{
	0,
	1,
	1,
	1,
	0,
	-1,
	-1,
	-1
};

const int8_t directionToY[] PROGMEM =
{
	-1,
	-1,
	0,
	1,
	1,
	1,
	0,
	-1,
};

const uint8_t goalieDiveZ[] PROGMEM =
{
	0,
	2,
	4,
	6,
	7,
	8,
	8,
	8,
	7,
	6,
	4,
	2,
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	0,
	0
};

struct DifficultySettings
{
	uint8_t tackleDelay;
	uint8_t chaseBallDelay;
	uint8_t applyPressureDelay;
	uint8_t pressureDistance;
};

const DifficultySettings difficultySettings[] PROGMEM =
{
	// Easy
	{
		// Tackle delay
		60,
		// Chase ball delay
		45,
		// Apply pressure delay
		90,
		// Pressure distance
		50,
	},

	// Hard
	{
		// Tackle delay
		15,
		// Chase ball delay
		0,
		// Apply pressure delay
		30,
		// Pressure distance
		40,
	}
};


int8_t Person::ballDeltaX;
int8_t Person::ballDeltaY;

void Person::init(uint8_t startIndex)
{
    skateX=skateY=0;
	index = startIndex;
	z = animationFrame = shotCharge = 0;
	x = CENTER_MARK_X; y = CENTER_MARK_Y;
	animation = 0;
	state = Person::Standing;
	if (index < PLAYERS_PER_TEAM)
	{
		team = 0;
		direction = South;
		displayFrame = SOUTH_STAND;
	}
	else if (index < PLAYERS_PER_TEAM * 2)
	{
		team = 1;
		direction = North;
		displayFrame = NORTH_STAND;
	}
	else
	{
		team = 2;
		direction = East;
		displayFrame = EAST_STAND;
	}
}

void Person::stun(uint8_t frames, bool shouldFall)
{
    skateX=skateY=0;
	animationFrame = frames;
	state = shouldFall ? Person::Fallen : Person::Stunned;

	if (shouldFall)
	{
		displayFrame = pgm_read_byte(&directionToFallFrame[direction]);
	}
}

bool Person::isOnScreen(int margin)
{
	int displayX = y - engine.camera.y;
	int displayY = (x - engine.camera.x)/2;

	return displayX >= -4 - margin && displayY >= -margin && displayX < DISPLAYWIDTH + 4 + margin && displayY < DISPLAYHEIGHT + 16 + margin;
}

void Person::kickBall(int velocityX, int velocityY, int velocityZ)
{
	if (engine.match.state == Match::ThrowIn)
	{
		velocityZ *= 2;
	}

	engine.ball.setOwner(nullptr);
	engine.ball.velocityX = velocityX;
	engine.ball.velocityY = velocityY;
	engine.ball.velocityZ = velocityZ;

	stun(KICK_RECOVERY_FRAMES);
	animation = pgm_read_byte(&directionToWalkAnimation[direction]);
	displayFrame = pgm_read_byte(&walkAnimations[animation * 4 + 1]);

	engine.match.onKick();

	if (velocityZ > 60)
	{
		Platform.playSound(Sounds::largeKick);
	}
	else
	{
		Platform.playSound(Sounds::kick);
	}
}

bool Person::isBenched(){return engine.match.benched(index);}

void Person::update()
{
    if(isBenched())return;
	bool movementAllowed = engine.match.shouldAllowFreeMovement();
	uint8_t teamDifficulty = team != REFEREE_TEAM && getTeam()->controllerType == Team::ComputerPlayer ? engine.settings.difficulty : 1;
	uint16_t input = 0;
	uint16_t inputDown = 0;
    if(!hasBall())shotCharge=0;

	if (isSelectedPlayer())
	{
        uint8_t slot = getTeam()->inputSlot(this);
        input = Platform.readInput(slot);
        inputDown = Platform.readInputDown(slot);

        if(!hasBall() && ((inputDown&Input_Btn_R) || ((inputDown&Input_Btn_A) &&
            (engine.ball.owner || estimateDistance(x,y,engine.ball.x,engine.ball.y)>=24)))) {
            getTeam()->cycleSelectedPlayer(this);
#ifdef UZEBOX
            queuedActions[slot]=0;
#endif
        }
	}

	bool canControl = state == Person::Standing || state == Person::Walking;

	if (canControl)
	{
		uint8_t inputDirection = pgm_read_byte(&inputToDirection[input & 0xf]);

		// Referee AI - follow ball around
		if (team == REFEREE_TEAM)
		{
			inputDirection = calculateFacingDirection(x, y, engine.ball.x, engine.ball.y);
			int distanceToBall = estimateDistance(x, y, engine.ball.x, engine.ball.y);
			
			if (distanceToBall < 32)
			{
				inputDirection = (inputDirection + 4) & 7;
			}
			else if (distanceToBall < 64)
			{
				inputDirection = NoDirection;
			}
		}
		else 
		{
			// General player AI

			// Celebration behaviour if scoring a goal
			if (engine.match.state == Match::Scored)
			{
				if (getTeam() == engine.match.electedTeam && engine.match.electedKicker)
				{
					movementAllowed = true;

					if (engine.match.electedKicker == this)
					{
						if (getTeam()->isTopHalf())
						{
							inputDirection = calculateFacingDirection(x, y, PITCH_RIGHT, PITCH_TOP);
						}
						else
						{
							inputDirection = calculateFacingDirection(x, y, PITCH_RIGHT, PITCH_BOTTOM);
						}
					}
					else
					{
						if ((engine.frameCount & 3) == (index & 3))	// Only change direction every 4 frames to avoid flip flop behaviour
						{
							inputDirection = calculateFacingDirection(x, y, engine.match.electedKicker->x, engine.match.electedKicker->y);
							inputDirection = getAvoidDirection(inputDirection);
						}
						else
						{
							inputDirection = direction;
						}

						if (estimateDistance(x, y, engine.match.electedKicker->x, engine.match.electedKicker->y) < 32)
						{
							inputDirection = NoDirection;
						}
					}
				}
				else
				{
					inputDirection = NoDirection;
				}
			}
			else
			{
				if (!isSelectedPlayer() && ENABLE_AI_PLAYER)
				{
					bool shouldChangeDirection = (engine.frameCount & 7) == 0;		// Only change direction every few frames to avoid flip flop behaviour

					// Follow formation
					{
						int16_t targetX, targetY;
						getTeam()->calculateFormationPosition(index, targetX, targetY);
						int formationLooseness = 16;

						if (isGoalie())
						{
							if (hasBall())
							{
								inputDirection = NoDirection;
								direction = getTeam()->isTopHalf() ? South : North;
							}
							else
							{
								inputDirection = calculateFacingDirection(x, y, targetX, targetY);
								if (inputDirection == NoDirection)
								{
									direction = calculateFacingDirection(x, y, engine.ball.x, engine.ball.y);
								}
							}
						}
						else
						{
							if (estimateDistance(x, y, targetX, targetY) > formationLooseness)
							{
								if (shouldChangeDirection)
								{
									inputDirection = calculateFacingDirection(x, y, targetX, targetY);
									inputDirection = getAvoidDirection(inputDirection);
								}
								else
								{
									inputDirection = direction;
								}
							}
						}
					}

					if (hasBall())
					{
						if (movementAllowed)
						{
							if (isGoalie())
							{
								uint8_t targetDirection = getTeam()->isTopHalf() ? South : North;
								if (direction == targetDirection && engine.ball.ownerTimer > 32)
								{
									inputDown |= Input_Btn_A;
								}

								if (direction != targetDirection)
								{
									inputDirection = targetDirection;
								}
							}
							else
							{
								// Run towards the goal
								int goalX = BACKGROUND_WIDTH / 2;
								int goalY = getTeam()->isTopHalf() ? PITCH_BOTTOM : PITCH_TOP;

								inputDirection = calculateFacingDirection(x, y, goalX, goalY);

								// Try shoot
								if (estimateDistance(x, y, goalX, goalY) < 48 && direction == inputDirection)
								{
									inputDown |= Input_Btn_B;
								}
								else
								{
									if (shouldChangeDirection)
									{
										// Run down a wing
										if (x > BACKGROUND_WIDTH / 4 && x < 3 * BACKGROUND_WIDTH / 4 && y > BACKGROUND_HEIGHT / 4 && y < 3 * BACKGROUND_HEIGHT / 4)
										{
											if (index & 1)
												inputDirection++;
											else
												inputDirection--;
											inputDirection &= 7;
										}

										inputDirection = getAvoidDirection(inputDirection);
									}
									else
									{
										inputDirection = direction;
									}

									// Pass the ball if we have had it too long
									if (engine.ball.ownerTimer > 60)
									{
										inputDown |= Input_Btn_A;
									}
								}
							}
						}
						else
						{
							if (engine.ball.ownerTimer > 60)
							{
								inputDown |= Input_Btn_A;
							}
						}
					}
					else
					{
#ifdef UZEBOX
                        int distance=estimateDistance(x,y,engine.ball.x,engine.ball.y);
                        bool rival=engine.ball.owner && engine.ball.owner->team!=team;
                        bool chase=movementAllowed && (!engine.ball.owner || rival) &&
                            (!engine.ball.owner || !engine.ball.owner->isHoldingBall());
                        chase &= engine.match.offside!=team+1;
                        chase &= isGoalie() ? distance<18 && isInOwnPenaltyBox() && engine.ball.z<PERSON_HEIGHT :
                            getTeam()->pressingPlayer==this;
                        if(rival && engine.ball.ownerTimer<pgm_read_byte(&difficultySettings[teamDifficulty].chaseBallDelay))chase=false;
                        if(chase){
                            if(shouldChangeDirection || isGoalie()){
                                int16_t tx,ty;engine.ball.project(4,tx,ty);
                                if(engine.ball.owner){tx=engine.ball.x;ty=engine.ball.y;}
                                inputDirection=calculateFacingDirection(x,y,tx,ty);
                            }else inputDirection=direction;
                            if(rival && distance<10 && engine.ball.ownerTimer>
                                pgm_read_byte(&difficultySettings[teamDifficulty].tackleDelay))inputDown|=Input_Btn_B;
                        }
#else
						bool shouldChaseBall = engine.match.shouldAllowFreeMovement();

						if (shouldChaseBall && (!engine.ball.owner || !engine.ball.owner->isHoldingBall()))
						{
							int estimatedBallDistance = estimateDistance(x, y, engine.ball.x, engine.ball.y);
							bool otherTeamHasBall = engine.ball.owner && engine.ball.owner->team != team;
							bool isClosestPlayer = getTeam()->getClosestPlayer(engine.ball.x, engine.ball.y) == this;

							if (otherTeamHasBall)
							{
								uint8_t chaseDelay = pgm_read_byte(&difficultySettings[teamDifficulty].chaseBallDelay);

								if (engine.ball.ownerTimer < chaseDelay)
								{
									shouldChaseBall = false;
								}
								else if (!isClosestPlayer)
								{
									uint8_t applyPressureDelay = pgm_read_byte(&difficultySettings[teamDifficulty].applyPressureDelay);
									uint8_t pressureDistance = pgm_read_byte(&difficultySettings[teamDifficulty].pressureDistance);
									if (engine.ball.ownerTimer < applyPressureDelay || estimatedBallDistance > pressureDistance)
									{
										shouldChaseBall = false;
									}
								}
							}
							else
							{
								if (!isClosestPlayer)
								{
									shouldChaseBall = false;
								}
							}

							if (shouldChaseBall)
							{
								if (shouldChangeDirection)
								{
									inputDirection = calculateFacingDirection(x, y, engine.ball.x, engine.ball.y);
								}
								else
								{
									inputDirection = direction;
								}

								if (otherTeamHasBall)
								{
									uint8_t tackleDelay = pgm_read_byte(&difficultySettings[engine.settings.difficulty].tackleDelay);
									bool autoSlideTackle = engine.ball.ownerTimer > tackleDelay;

									if (estimatedBallDistance < 10 && (autoSlideTackle || isGoalie()))
									{
										// Slide tackle opponent
										inputDown |= Input_Btn_B;
									}
								}
							}
						}
#endif
					}
				}
			}
		}

		if (inputDirection != NoDirection && movementAllowed)
		{
			state = Person::Walking;

			// Slow turn if dribbling the ball
			if (hasBall())
			{
				int directionDelta = inputDirection - direction;
				if (directionDelta > 4 || directionDelta < -4)
				{
					if (inputDirection < direction)
					{
						if (direction == NorthWest)
							direction = North;
						else direction++;
					}
					else if (inputDirection > direction)
					{
						if (direction == North)
							direction = NorthWest;
						else direction--;
					}
				}
				else
				{
					if (inputDirection < direction)
						direction--;
					else if (inputDirection > direction)
						direction++;
				}
			}
			else
			{
				direction = inputDirection;
			}
		}
		else
		{
			state = Person::Standing;

			if (!isSelectedPlayer() && !hasBall())
			{
				// Face the ball
				//direction = calculateFacingDirection(x, y, engine.ball.x, engine.ball.y);
			}

		}

        if(isGoalie() && movementAllowed && !engine.ball.owner)goalieDive();

		if (engine.match.shouldAllowKicking())
		{
#ifdef UZEBOX
            if(isSelectedPlayer() && controlActions(input,inputDown,inputDirection))return;
#endif
			if (inputDown & Input_Btn_A)
			{
				if (hasBall())
				{
					// Pass
					tryPass(inputDirection != NoDirection ? inputDirection : direction);
					//kickBall(deltaX * 50, deltaY * 50, 50);
					return;
				}
			}
			if (inputDown & Input_Btn_B)
			{
				if (hasBall())
				{
					// Shoot
					tryShoot();
					return;
				}
				else
				{
					// Slide tackle
					animationFrame = 0;
					state = Person::SlideTackle;
					displayFrame = pgm_read_byte(&directionToSlideTackleFrame[direction]);
					Platform.playSound(Sounds::slide);
				}
			}
		}
	}

	if (state == Person::Stunned || state == Person::Fallen)
	{
		if (animationFrame == 0)
		{
			if (!isColliding())
			{
				state = Person::Standing;
			}
		}
		else animationFrame--;
		return;
	}

    if(state==Standing || state==Walking){
        int8_t dx=0,dy=0;
        if(state==Walking)getDirectionOffset(direction,dx,dy);
        int8_t tx=dx*24,ty=dy*24;
        skateX+=skateX<tx?4:skateX>tx?-4:0;
        skateY+=skateY<ty?4:skateY>ty?-4:0;
        if((skateX/16 || skateY/16) && !tryMove(skateX/16,skateY/16)){skateX=skateY=0;}
        if((engine.frameCount&1) && (skateX%16 || skateY%16))tryMove(sign(skateX)*(skateX%16!=0),sign(skateY)*(skateY%16!=0));
    }else skateX=skateY=0;
	switch (state)
	{
	case Person::Standing:
		animationFrame = 0;
		break;
	case Person::Walking:
		//if ((engine.frameCount & 1) == 0)
		{
			int8_t deltaX, deltaY;
			getDirectionOffset(direction, deltaX, deltaY);

			if (true)
			{
				if ((engine.frameCount & 3) == 0)
				{
					animationFrame++;
					if (animationFrame == 4)
					{
						animationFrame = 0;
					}
				}
			}
		}
		break;
	case Person::DiveLeft:
		{
			if (animationFrame < GOALIE_DIVE_FRAMES / 2)
			{
				displayFrame = direction == South ? SOUTH_DIVE_LEFT1 : NORTH_DIVE_LEFT1;
				tryMove(-2, 0);
			}
			else if(animationFrame < GOALIE_DIVE_FRAMES)
			{
				displayFrame = direction == South ? SOUTH_DIVE_LEFT2 : NORTH_DIVE_LEFT2;
				tryMove(-1, 0);
			}
			else
			{
				stun(0);
				z = 0;
				return;
			}
			
			z = pgm_read_byte(&goalieDiveZ[animationFrame]);
			animationFrame++;
		}
		break;
	case Person::DiveRight:
		{
			if (animationFrame < GOALIE_DIVE_FRAMES / 2)
			{
				displayFrame = direction == South ? SOUTH_DIVE_RIGHT1 : NORTH_DIVE_RIGHT1;
				tryMove(2, 0);
			}
			else if(animationFrame < GOALIE_DIVE_FRAMES)
			{
				displayFrame = direction == South ? SOUTH_DIVE_RIGHT2 : NORTH_DIVE_RIGHT2;
				tryMove(1, 0);
			}
			else
			{
				stun(0);
				z = 0;
				return;
			}
			
			z = pgm_read_byte(&goalieDiveZ[animationFrame]);
			animationFrame++;
		}
		break;
	case Person::SlideTackle:
		{
			int8_t deltaX, deltaY;
			getDirectionOffset(direction, deltaX, deltaY);
			if (animationFrame < SLIDE_TACKLE_FRAMES / 3)
			{
				tryMove(deltaX, deltaY);
			}
			if (animationFrame < 2 * SLIDE_TACKLE_FRAMES / 3)
			{
				tryMove(deltaX, deltaY);
			}

			// Check if we are fouling anyone
			if (!hasBall())
			{
				for (int n = 0; n < PLAYERS_PER_TEAM * 2; n++)
				{
					Person& other = engine.people[n];
					if (other.team != team && !other.hasBall() && other.state != Person::Stunned && other.state != Person::Fallen)
					{
						int diffX = other.x - x;
						int diffY = other.y - y;

						if (diffX >= -TACKLE_DISTANCE && diffX <= TACKLE_DISTANCE && diffY >= -TACKLE_DISTANCE && diffY <= TACKLE_DISTANCE)
						{
							engine.match.penalize(this);return;
						}
					}
				}
			}

			animationFrame++;
			if (animationFrame >= SLIDE_TACKLE_FRAMES || (hasBall() && engine.ball.ownerTimer > SLIDE_TACKLE_FRAMES / 2))
			{
				state = Person::Standing;
				animationFrame = 0;
			}
		}
		break;
	}

	// Animate standing / walking
	if (state == Person::Standing || state == Person::Walking)
	{
		animation = pgm_read_byte(&directionToWalkAnimation[direction]);
		displayFrame = pgm_read_byte(&walkAnimations[animation * 4 + animationFrame]);
	}

	// Check for tackling / gaining control of the ball
	if (team != REFEREE_TEAM && engine.ball.z < PERSON_HEIGHT+z && engine.match.shouldAllowFreeMovement())
	{
		int diffX = engine.ball.x - x;
		int diffY = engine.ball.y - y;

		if (engine.ball.owner == NULL && diffX >= -GET_BALL_DISTANCE && diffX <= GET_BALL_DISTANCE && diffY >= -GET_BALL_DISTANCE && diffY <= GET_BALL_DISTANCE)
		{
			takeBall();
		}
		else if (engine.ball.owner && engine.ball.owner->team != team && diffX >= -TACKLE_DISTANCE && diffX <= TACKLE_DISTANCE && diffY >= -TACKLE_DISTANCE && diffY <= TACKLE_DISTANCE)
		{
#if 1
			if(state==Person::SlideTackle && engine.ball.owner->isHoldingBall()){engine.match.penalize(this);return;}
			if (state == Person::SlideTackle && !engine.ball.owner->isHoldingBall())
			{
				engine.ball.owner->stun(SLIDE_TACKLE_RECOVERY_FRAMES, true);
				takeBall();
			}
#else
			if (state == Person::SlideTackle)
			{
				engine.ball.owner->stun(SLIDE_TACKLE_RECOVERY_FRAMES, true);
  			}
			else
			{
				engine.ball.owner->stun(TACKLE_RECOVERY_FRAMES);
			}
			takeBall();
#endif
		}
	}

	if (hasBall())
	{


		if (engine.match.state == Match::ThrowIn)
		{
			engine.ball.setPosition(engine.ball.x, engine.ball.y, 6);
			if (engine.ball.x < BACKGROUND_WIDTH / 2)
			{
				direction = Direction::East;
			}
			else
			{
				direction = Direction::West;
			}
		}

		if (engine.match.shouldAllowFreeMovement())
		{
			int8_t deltaX, deltaY;
			getDirectionOffset(direction, deltaX, deltaY);

			if (state == Person::DiveRight)
			{
				// Saving during a dive
				engine.ball.setPosition(x + 2, y + deltaY, z + 3);
			}
			else if (state == Person::DiveLeft)
			{
				// Saving during a dive
				engine.ball.setPosition(x - 2, y + deltaY, z + 3);
			}
			else
			{
				// Dribbling the ball
				int ballZ = engine.ball.z;

				if (isHoldingBall())
				{
					// Goalie Holding ball in hands
					ballZ = z + 4;
					deltaX *= 5;
					deltaY *= 2;
					engine.ball.velocityZ = 0;
				}
				else
				{
					// Dribbling on floor
					deltaX *= 6;
					deltaY *= 4;

					if (deltaX == 0 && deltaY < 0)
					{
						if (x < BACKGROUND_WIDTH / 2)
						{
							deltaX = 5;
						}
						else
						{
							deltaX = -5;
						}
					}
				}

				if (ballDeltaX < deltaX)
					ballDeltaX++;
				else if (ballDeltaX > deltaX)
					ballDeltaX--;
				if (ballDeltaY < deltaY)
					ballDeltaY++;
				else if (ballDeltaY > deltaY)
					ballDeltaY--;

				engine.ball.setPosition(x + ballDeltaX, y + ballDeltaY, ballZ);
			}
		}
	}
}

void Person::getDirectionOffset(uint8_t direction, int8_t& dx, int8_t& dy)
{
	dx = ((int8_t)pgm_read_byte(&directionToX[direction]));
	dy = ((int8_t)pgm_read_byte(&directionToY[direction]));
}

bool Person::tryMove(int deltaX, int deltaY)
{
	bool moved = false;
	bool isRestrictedToPenaltyBox = isHoldingBall();

	if (deltaX != 0)
	{
		x += deltaX;
		if (isColliding() || (isRestrictedToPenaltyBox && !isInOwnPenaltyBox()))
		{
			x -= deltaX;
		}
		else moved = true;
	}
	if (deltaY != 0)
	{
		y += deltaY;
		if (isColliding() || (isRestrictedToPenaltyBox && !isInOwnPenaltyBox()))
		{
			y -= deltaY;
		}
		else moved = true;
	}

	return moved;
}

bool Person::isColliding()
{
    if(x<PITCH_LEFT+4 || x>PITCH_RIGHT-4 || y<PITCH_TOP+4 || y>PITCH_BOTTOM-4)return true;
	if (x < PERSON_HALF_WIDTH)
		return true;
	if (y < 16)
		return true;
	if (x >= BACKGROUND_WIDTH - PERSON_HALF_WIDTH)
		return true;
	if (y >= BACKGROUND_HEIGHT)
		return true;

	// Left post
	if (x >= LEFT_POST_X1 && x <= LEFT_POST_X2)
	{
		// Top goal
		if (y >= TOP_GOAL_POST_Y1 && y <= TOP_GOAL_POST_Y2)
		{
			return true;
		}
		// Bottom goal
		if (y >= BOTTOM_GOAL_POST_Y1 && y <= BOTTOM_GOAL_POST_Y2)
		{
			return true;
		}
	}

	// Right post
	if (x >= RIGHT_POST_X1 && x <= RIGHT_POST_X2)
	{
		// Top goal
		if (y >= TOP_GOAL_POST_Y1 && y <= TOP_GOAL_POST_Y2)
		{
			return true;
		}
		// Bottom goal
		if (y >= BOTTOM_GOAL_POST_Y1 && y <= BOTTOM_GOAL_POST_Y2)
		{
			return true;
		}
	}

	if (x >= GOAL_NET_X1 && x <= GOAL_NET_X2 && y >= TOP_GOAL_NET_Y1 && y <= TOP_GOAL_NET_Y2)
		return true;

	if (x >= GOAL_NET_X1 && x <= GOAL_NET_X2 && y >= BOTTOM_GOAL_NET_Y1 && y <= BOTTOM_GOAL_NET_Y2)
		return true;

	// Person can collide with another person if one of them has the ball
	/*for (int n = 0; n < NUM_PEOPLE; n++)
	{
		Person& other = engine.people[n];
		if (&other != this && other.state != Person::Fallen)
		{
			if (hasBall() || other.hasBall())
			{
				if (y >= other.y - 1 && y <= other.y + 1 && x >= other.x - PERSON_HALF_WIDTH && x <= other.x + PERSON_HALF_WIDTH)
				{
					return true;
				}
			}
		}
	}*/

	return false;
}

void Person::goalieDive()
{
#ifdef UZEBOX
    uint8_t reaction=engine.settings.difficulty?1:3;
    if((engine.frameCount&reaction) || state==DiveLeft || state==DiveRight)return;
    int16_t intercept;
    uint8_t ticks=engine.ball.goalIntercept(getTeam()->isTopHalf()?PITCH_TOP:PITCH_BOTTOM,intercept);
    if(!ticks || ticks>(engine.settings.difficulty?7:5))return;
    direction=getTeam()->isTopHalf()?South:North;
    if(intercept<x-PERSON_HALF_WIDTH)state=DiveLeft;
    else if(intercept>x+PERSON_HALF_WIDTH)state=DiveRight;
    else return;
    animationFrame=0;
#else

	int goalLine;

	if (state == Person::DiveLeft || state == Person::DiveRight)
	{
		// Already diving
		return;
	}

	if (getTeam()->isTopHalf())
	{
		direction = South;
		goalLine = (PITCH_TOP << FIXED_SHIFT);

		if (engine.ball.y > PITCH_TOP + 32 || engine.ball.velocityY > -16)
		{
			// No need to dive
			return;
		}
	}
	else
	{
		direction = North;
		goalLine = (PITCH_BOTTOM << FIXED_SHIFT);

		if (engine.ball.y < PITCH_BOTTOM - 32 || engine.ball.velocityY < 16)
		{
			// No need to dive
			return;
		}
	}

	int time = (goalLine - engine.ball.fixedY) / engine.ball.velocityY;
	int predictedX = engine.ball.x + ((time * engine.ball.velocityX) >> FIXED_SHIFT);

	if (predictedX < LEFT_POST_X1 - PERSON_HALF_WIDTH || predictedX > RIGHT_POST_X2 + PERSON_HALF_WIDTH)
	{
		// No need to dive
		return;
	}

	if (predictedX < x - PERSON_HALF_WIDTH)
	{
		state = Person::DiveLeft;
	}
	else if (predictedX > x + PERSON_HALF_WIDTH)
	{
		state = Person::DiveRight;
	}
	else if (predictedX < x)
	{
		direction = West;
		state = Person::Walking;
	}
	else if (predictedX > x)
	{
		direction = East;
		state = Person::Walking;
	}

	animationFrame = 0;
#endif
}

void Person::tryShoot(uint8_t charge)
{
    int8_t dx,dy;getDirectionOffset(direction,dx,dy);
    uint8_t power=60+charge*2/3;
    kickBall(dx*power,dy*power,8+charge/4);
#ifdef UZEBOX
    engine.ball.recordKick(true);
#endif
}

Person* Person::passTarget(uint8_t passDirection)
{
    Person* target=nullptr;int best=32767;
    for(uint8_t n=1;n<PLAYERS_PER_TEAM;++n){
        Person* other=&getTeam()->players[n];
        if(other==this || other->state==Fallen || other->state==Stunned)continue;
        int diff=mabs(calculateFacingDirection(x,y,other->x,other->y)-passDirection);
        if(diff>4)diff=8-diff;
        int score=estimateDistance(x,y,other->x,other->y)+(diff==0?0:diff<=2?512:1024);
#ifdef UZEBOX
        Person* rivals=engine.teams[team^1].players;
        for(uint8_t r=0;r<PLAYERS_PER_TEAM;++r){
            Person& rival=rivals[r];
            if(rival.state!=Fallen && rival.state!=Stunned && estimateDistance(other->x,other->y,rival.x,rival.y)<24){score+=96;break;}
        }
#endif
        if(score<best){best=score;target=other;}
    }
    return target;
}

Person* Person::iconTarget(uint8_t icon)
{
    if(team==REFEREE_TEAM || icon>3)return nullptr;
    for(uint8_t i=0;i<PLAYERS_PER_TEAM;i++) {
        Person* other=&getTeam()->players[i];
        if(other==this || other->isBenched())continue;
        if(!icon--)return other;
    }
    return nullptr;
}

#ifdef UZEBOX
void Person::startPassRun(uint8_t kind){
    engine.ball.recordKick(false);
    Team* own=getTeam();own->runner=index;own->runTicks=isGoalie()?0:30;
}
#endif

void Person::tryPass(uint8_t passDirection,uint8_t kind)
{
#ifdef UZEBOX
    if(isSelectedPlayer() && !(engine.settings.flags&Engine::AimAssist)) {
        int8_t dx,dy;getDirectionOffset(passDirection,dx,dy);
        uint8_t speed=kind==ThroughPass?80:50;
        kickBall(dx*speed,dy*speed,kind==LoftedPass?42:kind==ThroughPass?0:4);startPassRun(kind);return;
    }
#endif
    passTo(passTarget(passDirection),kind);
}

void Person::passTo(Person* target,uint8_t kind)
{
    if(!target || target==this || target->team!=team || target->isBenched())return;

	int16_t dirX = target->x - x;
	int16_t dirY = target->y - y;
#ifdef UZEBOX
    uint8_t lead=min(12,estimateMagnitude(dirX,dirY)/4);
    if(kind==ThroughPass)lead+=8;
    if(target->state==Walking || kind==ThroughPass){
        int8_t dx,dy;getDirectionOffset(target->state==Walking?target->direction:direction,dx,dy);
        int16_t aimX=max(PITCH_LEFT,min(PITCH_RIGHT,target->x+dx*lead));
        int16_t aimY=max(PITCH_TOP,min(PITCH_BOTTOM,target->y+dy*lead));
        dirX=aimX-x;dirY=aimY-y;
    }
#endif
	int16_t magnitude = estimateMagnitude(dirX, dirY);

	const int MIN_PASS_MAGNITUDE = 32;
	const int MAX_PASS_MAGNITUDE = 128;

	while (magnitude > MAX_PASS_MAGNITUDE)
	{
		magnitude >>= 1;
		dirX /= 2;
		dirY /= 2;
	}

	while (magnitude && magnitude < MIN_PASS_MAGNITUDE)
	{
		magnitude <<= 1;
		dirX *= 2;
		dirY *= 2;
	}
	
	int16_t dirZ = 4;

	if (dirZ < 4)
	{
		dirZ = 4;
	}
#ifdef UZEBOX
    if(kind==ThroughPass){dirX=dirX*3/2;dirY=dirY*3/2;dirZ=12;}
    if(kind==LoftedPass)dirZ=42;
#endif

	kickBall(dirX, dirY, dirZ);
#ifdef UZEBOX
    startPassRun(kind);
#endif
}

Team* Person::getTeam()
{
	if (team == REFEREE_TEAM)
		return nullptr;
	return &engine.teams[team];
}

void Person::takeBall()
{
    if(isBenched())return;
	int diffX = engine.ball.x - x;
	int diffY = engine.ball.y - y;
	#ifdef UZEBOX
    if(team!=REFEREE_TEAM && getTeam()->controllerType!=Team::ComputerPlayer && !isSelectedPlayer()) {
        Team* own=getTeam();
        if(own->cooperative && engine.ball.lastOwner==own->secondSelectedPlayer)own->secondSelectedPlayer=this;
        else own->selectedPlayer=this;
    }
#endif
    engine.ball.setOwner(this);
	ballDeltaX = diffX;
	ballDeltaY = diffY;
#ifdef UZEBOX
    if(state==Standing || state==Walking)useQueuedAction();
#endif
}

bool Person::isInOwnPenaltyBox()
{
	if (getTeam()->isTopHalf())
	{
		return x > (BACKGROUND_WIDTH / 2) - (PENALTY_BOX_WIDTH / 2)
			&& x < (BACKGROUND_WIDTH / 2) + (PENALTY_BOX_WIDTH / 2)
			&& y > PITCH_TOP && y < PITCH_TOP + PENALTY_BOX_HEIGHT;
	}
	else
	{
		return x > (BACKGROUND_WIDTH / 2) - (PENALTY_BOX_WIDTH / 2)
			&& x < (BACKGROUND_WIDTH / 2) + (PENALTY_BOX_WIDTH / 2)
			&& y < PITCH_BOTTOM && y > PITCH_BOTTOM - PENALTY_BOX_HEIGHT;
	}
}

bool Person::hasBall()
{
	return engine.ball.owner == this;
}

bool Person::isSelectedPlayer()
{
	return team != REFEREE_TEAM && (getTeam()->selectedPlayer == this ||
        (getTeam()->cooperative && getTeam()->secondSelectedPlayer == this));
}

uint8_t Person::getAvoidDirection(uint8_t dir)
{
	int8_t offsetX, offsetY;
	int checkX, checkY;

	/*for (int n = 0; n < PLAYERS_PER_TEAM * 2; n++)
	{
		Person& other = engine.people[n];

		if (this != &other)
		{
			if (estimateDistance(x, y, other.x, other.y) < 16)
			{
				uint8_t awayDirection = calculateFacingDirection(other.x, other.y, x, y);
				getDirectionOffset(awayDirection, offsetX, offsetY);
				checkX = x + offsetX * 16;
				checkY = y + offsetY * 16;

				if (checkX > PITCH_LEFT + 32 && checkX < PITCH_RIGHT - 32 && checkY > PITCH_TOP + 32 && checkY < PITCH_BOTTOM - 32)
				{
					return awayDirection;
				}
			}
		}
	}
	*/
	bool needAvoid = false;

	getDirectionOffset(dir, offsetX, offsetY);
	checkX = x + offsetX * 16;
	checkY = y + offsetY * 16;

	for (int n = 0; n < PLAYERS_PER_TEAM * 2; n++)
	{
		Person& other = engine.people[n];

		if (this != &other)
		{
			if (estimateDistance(checkX, checkY, other.x, other.y) < 16)
			{
				needAvoid = true;
				break;
			}
		}
	}

	if (!needAvoid)
	{
		return dir;
	}

	if (index & 1)
	{
		dir = (dir + 1) & 7;
	}
	else
	{
		dir = (dir - 1) & 7;
	}

	return dir;
}
