/* v1.4 collision reference for differential tests; retains original arithmetic. */
static u8 LegacyMgRectIntersects(const MgRect *a,const MgRect *b)
{
	if((a->x + a->w) <= b->x) return 0;
	if((b->x + b->w) <= a->x) return 0;
	if((a->y + a->h) <= b->y) return 0;
	if((b->y + b->h) <= a->y) return 0;
	return 1;
}
static MgRect LegacyMgGetBallHitbox(const MgBall *ball){ MgRect r; r.x=(s16)ball->x - 1; r.y=(s16)ball->y - 1; r.w=2; r.h=2; return r; }
static u8 LegacyMgBallInHole(const MgBall *ball,const MgMap *map)
{
	float r = (float)MG_HOLE_RADIUS - 0.5f;
	return (MgDistSq(ball->x,ball->y,(float)map->end.x,(float)map->end.y) <= (r * r)) ? 1u : 0u;
}

static u8 LegacyMgIsCollidingWall(const MgBall *ball,const MgWall *wall)
{
	float dx=(float)wall->p2.x-(float)wall->p1.x;
	float dy=(float)wall->p2.y-(float)wall->p1.y;
	float fx=ball->x-(float)wall->p1.x;
	float fy=ball->y-(float)wall->p1.y;
	float lenSquared=dx*dx+dy*dy,t,closestX,closestY;
	if(lenSquared <= 0.0001f){ float dx2=ball->x-(float)wall->p1.x, dy2=ball->y-(float)wall->p1.y, r=(float)MG_BALL_RADIUS; return ((dx2*dx2+dy2*dy2) <= (r*r)) ? 1u:0u; }
	t = (fx*dx + fy*dy) / lenSquared;
	t = MgClampFloat(t,0.0f,1.0f);
	closestX = (float)wall->p1.x + t*dx;
	closestY = (float)wall->p1.y + t*dy;
	{ float dx2=ball->x-closestX, dy2=ball->y-closestY, r=(float)MG_BALL_RADIUS; return ((dx2*dx2+dy2*dy2) <= (r*r)) ? 1u:0u; }
}

static void LegacyMgHandleCollisionWall(MgBall *ball,const MgWall *wall)
{
	float wallDirX=(float)wall->p2.x-(float)wall->p1.x;
	float wallDirY=(float)wall->p2.y-(float)wall->p1.y;
	float wallNormalX, wallNormalY;
	float ballToWallStartX=ball->x-(float)wall->p1.x;
	float ballToWallStartY=ball->y-(float)wall->p1.y;
	float sideTest,dotProduct,wallLenSq,projection,closestX,closestY,ballToClosestX,ballToClosestY,distanceToWall,penetrationDepth;

	MgNormalize(-wallDirY, wallDirX, &wallNormalX, &wallNormalY);
	sideTest = MgDot(ballToWallStartX, ballToWallStartY, wallNormalX, wallNormalY);
	if(sideTest < 0.0f){ wallNormalX = -wallNormalX; wallNormalY = -wallNormalY; }
	dotProduct = MgDot(ball->velocity.x, ball->velocity.y, wallNormalX, wallNormalY);
	ball->velocity.x -= 2.0f * dotProduct * wallNormalX;
	ball->velocity.y -= 2.0f * dotProduct * wallNormalY;
	ball->velocity.x *= 0.96f; ball->velocity.y *= 0.96f;
	wallLenSq = wallDirX*wallDirX + wallDirY*wallDirY;
	if(wallLenSq <= 0.0001f) return;
	projection = MgDot(ballToWallStartX, ballToWallStartY, wallDirX, wallDirY) / wallLenSq;
	projection = MgClampFloat(projection,0.0f,1.0f);
	closestX = (float)wall->p1.x + projection * wallDirX;
	closestY = (float)wall->p1.y + projection * wallDirY;
	ballToClosestX = ball->x - closestX;
	ballToClosestY = ball->y - closestY;
	distanceToWall = MgLength(ballToClosestX,ballToClosestY);
	if(distanceToWall < (float)MG_BALL_RADIUS)
	{
		penetrationDepth = (float)MG_BALL_RADIUS - distanceToWall;
		ball->x += penetrationDepth * wallNormalX;
		ball->y += penetrationDepth * wallNormalY;
	}
}

static u8 LegacyMgIsCollidingCircle(const MgBall *ball,const MgCircle *circle)
{
	float dx=ball->x-(float)circle->location.x, dy=ball->y-(float)circle->location.y;
	float r=(float)circle->radius+(float)MG_BALL_RADIUS;
	return ((dx*dx + dy*dy) <= (r*r)) ? 1u : 0u;
}

static void LegacyMgHandleCollisionCircle(MgBall *ball,const MgCircle *circle)
{
	float dx=ball->x-(float)circle->location.x, dy=ball->y-(float)circle->location.y, distance=MgLength(dx,dy), nx, ny, dotProduct;
	if(distance <= 0.0001f){ nx=1.0f; ny=0.0f; } else { nx=dx/distance; ny=dy/distance; }
	ball->x += nx; ball->y += ny;
	dotProduct = MgDot(ball->velocity.x, ball->velocity.y, nx, ny);
	ball->velocity.x -= 2.0f * dotProduct * nx;
	ball->velocity.y -= 2.0f * dotProduct * ny;
	ball->velocity.x *= 0.96f; ball->velocity.y *= 0.96f;
}

static u8 LegacyMgIsCollidingSandTrap(const MgBall *ball,const MgSandTrap *sand)
{
	MgRect ballRect=LegacyMgGetBallHitbox(ball), sandRect;
	sandRect.x=sand->x; sandRect.y=sand->y; sandRect.w=sand->width; sandRect.h=sand->height;
	return LegacyMgRectIntersects(&ballRect,&sandRect);
}
static void LegacyMgHandleCollisionSandTrap(MgBall *ball,float dt){ u8 i; for(i=0;i<6;i++) MgBallApplyFriction(ball,dt); }

static u8 LegacyMgIsCollidingTreadmill(const MgBall *ball,const MgTreadmill *treadmill)
{
	MgRect ballRect=LegacyMgGetBallHitbox(ball), treadRect;
	treadRect.x=treadmill->x; treadRect.y=treadmill->y; treadRect.w=treadmill->width; treadRect.h=treadmill->height;
	return LegacyMgRectIntersects(&ballRect,&treadRect);
}
static void LegacyMgHandleCollisionTreadmill(MgBall *ball,const MgTreadmill *t,float dt)
{
	float velocityDelta = MG_TREADMILL_SPEED * dt;
	switch(t->direction)
	{
		case MG_DIR_UP: ball->velocity.y -= velocityDelta; break;
		case MG_DIR_DOWN: ball->velocity.y += velocityDelta; break;
		case MG_DIR_LEFT: ball->velocity.x -= velocityDelta; break;
		default: ball->velocity.x += velocityDelta; break;
	}
}

static void LegacyMgHandleAllCollisions(MgBall *ball,const MgMap *map,float secondsDelta)
{
	u8 i;
	if(MgLengthSq(ball->velocity.x,ball->velocity.y) < 0.25f) return;

	for(i=0;i<MG_MAX_WALLS;i++)
	{
		const MgWall *wall=&map->walls[i];
		if((wall->p1.x==0)&&(wall->p1.y==0)&&(wall->p2.x==0)&&(wall->p2.y==0)) continue;
		if(LegacyMgIsCollidingWall(ball,wall))
		{
			float wallDir1X=(float)wall->p2.x-(float)wall->p1.x;
			float wallDir1Y=(float)wall->p2.y-(float)wall->p1.y;
			float wallDir2X=(float)wall->p1.x-(float)wall->p2.x;
			float wallDir2Y=(float)wall->p1.y-(float)wall->p2.y;
			float dp1=MgDot(ball->velocity.x,ball->velocity.y,wallDir1X,wallDir1Y);
			float dp2=MgDot(ball->velocity.x,ball->velocity.y,wallDir2X,wallDir2Y);
			if(dp1 > 0.0f){ MgCircle c; c.location.x=wall->p1.x; c.location.y=wall->p1.y; c.radius=1; if(LegacyMgIsCollidingCircle(ball,&c)) LegacyMgHandleCollisionCircle(ball,&c); else LegacyMgHandleCollisionWall(ball,wall); }
			else if(dp2 > 0.0f){ MgCircle c; c.location.x=wall->p2.x; c.location.y=wall->p2.y; c.radius=1; if(LegacyMgIsCollidingCircle(ball,&c)) LegacyMgHandleCollisionCircle(ball,&c); else LegacyMgHandleCollisionWall(ball,wall); }
			else LegacyMgHandleCollisionWall(ball,wall);
		}
	}
	for(i=0;i<MG_MAX_CIRCLES;i++){ const MgCircle *circle=&map->circles[i]; if(circle->radius && LegacyMgIsCollidingCircle(ball,circle)) LegacyMgHandleCollisionCircle(ball,circle); }
	for(i=0;i<MG_MAX_SANDTRAPS;i++){ const MgSandTrap *sand=&map->sandTraps[i]; if((sand->width||sand->height) && LegacyMgIsCollidingSandTrap(ball,sand)) LegacyMgHandleCollisionSandTrap(ball,secondsDelta); }
	for(i=0;i<MG_MAX_TREADMILLS;i++){ const MgTreadmill *t=&map->treadmills[i]; if((t->width||t->height) && LegacyMgIsCollidingTreadmill(ball,t)) LegacyMgHandleCollisionTreadmill(ball,t,secondsDelta); }
}


