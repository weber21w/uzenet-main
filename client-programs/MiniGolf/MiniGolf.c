#include "MiniGolf.h"
#include "MgNet.h"
#include "MgControls.h"
#include "MgText.h"
#include "MgKeyboard.h"
#include "MgRaster.h"
#include "network/uzenet_rom_identity.h"
#include "network/build.h"
UZENET_ROM_IDENTITY_DEFINE(mg_identity,"MINIGLF1",MG_BUILD);
#include "data.inc"

#define MG_HALF_SCREEN_W (MG_SCREEN_W / 2)
#define MG_HALF_SCREEN_H (MG_SCREEN_H / 2)

static inline float MgClampFloat(float v,float lo,float hi){ if(v<lo) return lo; if(v>hi) return hi; return v; }
static inline float MgDot(float ax,float ay,float bx,float by){ return ax*bx + ay*by; }
static inline float MgDistSq(float x1,float y1,float x2,float y2){ float dx=x2-x1, dy=y2-y1; return dx*dx+dy*dy; }
static inline float MgLengthSq(float x,float y){ return x*x + y*y; }
static float MgLength(float x,float y){ return sqrtf(x*x + y*y); }

static void MgNormalize(float x,float y,float *nx,float *ny)
{
	float len = MgLength(x,y);
	if(len <= 0.0001f){ *nx = 1.0f; *ny = 0.0f; return; }
	*nx = x / len;
	*ny = y / len;
}

static s8 MgSin8(u8 angle)
{
	u8 q = angle >> 6;
	u8 i = angle & 63;
	u8 v;
	switch(q)
	{
		case 0: v = pgm_read_byte(&mg_sin_q1[i]); return (s8)v;
		case 1: v = pgm_read_byte(&mg_sin_q1[64 - i]); return (s8)v;
		case 2: v = pgm_read_byte(&mg_sin_q1[i]); return -(s8)v;
		default: v = pgm_read_byte(&mg_sin_q1[64 - i]); return -(s8)v;
	}
}

static s8 MgCos8(u8 angle){ return MgSin8((u8)(angle + 64)); }
static s16 MgAngleDeg(u8 angle){ return (s16)(((u16)angle * 360u + 128u) >> 8); }

static void MgDrawPackedBitmap(s16 x,s16 y,const u8 *bmp,u8 w,u8 h,u8 color)
{
    MgRasterBlit(x,y,bmp,0,w,h,color);
}

static void MgDrawPackedBitmapFrame(s16 x,s16 y,const u8 *bmp,u8 w,u8 h,u8 frame,u8 color)
{
	u16 frameSize = (u16)((w + 7u) >> 3) * h;
	MgDrawPackedBitmap(x,y,bmp + frameSize * frame,w,h,color);
}

static void MgDrawPackedMaskedFrame(s16 x,s16 y,const u8 *img,const u8 *mask,u8 w,u8 h,u8 frame)
{
    u16 frameSize=(u16)(((u16)w+7)>>3)*h;
    MgRasterBlit(x,y,img+frameSize*frame,mask+frameSize*frame,w,h,MG_WHITE);
}

static const u8 *MgFindGlyph4x6(char ch)
{
    /* Asset groups are contiguous: punctuation, digits, capitals, lowercase.
     * Direct indexing avoids scanning the font for every displayed letter. */
    static const u8 punctuation[26] PROGMEM={
        ['!'-'!']=1,['-'-'!']=2,['+'-'!']=3,['.'-'!']=4,[':'-'!']=5,['/'-'!']=6
    };
    u8 c=(u8)ch,index=0;
    if(c>='a' && c<='z')index=43+c-'a';
    else if(c>='A' && c<='Z')index=17+c-'A';
    else if(c>='0' && c<='9')index=7+c-'0';
    else if(c>='!' && c<=':')index=pgm_read_byte(punctuation+c-'!');
    return mg_font4x6[index].data;
}

static void MgDrawChar4x6(s16 x,s16 y,char ch,u8 color)
{
	u8 col,row,bits;
	const u8 *glyph = MgFindGlyph4x6(ch);
	if(!glyph) return;
	for(col=0; col<((ch=='W'||ch=='w'||ch=='M'||ch=='m'||ch=='V'||ch=='v')?5:4); col++)
	{
		bits = pgm_read_byte(glyph + col);
		for(row=0; row<5; row++) if(bits & (1u << row)) ArduboyDrawPixel(x + col, y + row, color);
	}
}

static u8 MgCharAdvance(char ch){return (ch=='W'||ch=='w'||ch=='M'||ch=='m'||ch=='V'||ch=='v')?6:5;}
static void MgDrawText4x6(s16 x,s16 y,const char *text,u8 color){ while(*text){char ch=*text++; MgDrawChar4x6(x,y,ch,color); x += MgCharAdvance(ch); } }
static void MgDrawText4x6P(s16 x,s16 y,const char *text,u8 color){char ch;while((ch=pgm_read_byte(text++))){MgDrawChar4x6(x,y,ch,color);x+=MgCharAdvance(ch);}}
static void MgDrawNumber4x6(s16 x,s16 y,s16 value,u8 color)
{
	char buf[8]; u8 len=0,i; u16 mag;
	if(value<0){ MgDrawChar4x6(x,y,'-',color); x+=5; mag=(u16)(-value); } else mag=(u16)value;
	if(mag==0){ MgDrawChar4x6(x,y,'0',color); return; }
	while(mag && len < sizeof(buf)){ buf[len++] = (char)('0' + (mag % 10u)); mag /= 10u; }
	for(i=0;i<len;i++){ MgDrawChar4x6(x,y,buf[len-1u-i],color); x += 5; }
}
/* Complete 6x8 cells, using the font already resident in the video kernel. */
static void MgDrawName(s16 x,s16 y,const char *text,u8 limit){
    for(u8 i=0;i<limit && text[i];i++){
        u8 ch=(u8)text[i];if(ch<32 || ch>126)ch='?';
        MgRasterGlyph6x8(x+i*6,y,font6x8_h+(u16)ch*8);
    }
}
static const char *MgPlayerName(const MgGame *g,u8 p){
    static const char local[2][9]={"Player 1","Player 2"};
    return g->online?MgNetName(p):local[p&1u];
}

static void MgChatReset(MgGame *g){
    g->chatLength=g->chatEditing=g->chatGuard=0;g->chatDraft[0]=0;
    MgTextClear(0,MG_TEXT_ROWS);
}
static void MgChatLog(const MgGame *g,u8 seat,const char *text,u8 length){
    /* Names are their own line, preserving the full configured profile name.
     * Three rolling lines retain the latest message and preceding context. */
    memmove(vm22_text+2*MG_TEXT_COLS,vm22_text+4*MG_TEXT_COLS,MG_TEXT_COLS);
    MgTextClear(3,2);
    u8 col=MgTextPut(3,0,MgPlayerName(g,seat));
    MgTextPutP(3,col,seat==g->localSeat?PSTR(" (you):"):PSTR(":"));
    for(u8 i=0;i<length;i++)vm22_text[4*MG_TEXT_COLS+i]=text[i];
}
static void MgChatKey(MgGame *g,u8 key){
    if(!g->online || g->state==MG_STATE_NET_CONNECT || g->state==MG_STATE_NET_ERROR)return;
    if(key==27){g->chatEditing=0;g->chatLength=0;g->chatDraft[0]=0;return;}
    if(key==13){
        if(!g->chatEditing){g->chatEditing=g->chatGuard=1;return;}
        if(!g->chatLength){g->chatEditing=0;return;}
        if(MgNetChat(g->chatDraft,g->chatLength)){
            MgChatLog(g,g->localSeat,g->chatDraft,g->chatLength);
            g->chatEditing=0;g->chatLength=0;g->chatDraft[0]=0;
        }
    }else if(g->chatEditing){
        if(key==8){if(g->chatLength)g->chatLength--;}
        else if(key>=32 && key<=126 && g->chatLength<35)g->chatDraft[g->chatLength++]=key;
        g->chatDraft[g->chatLength]=0;
    }
}

static void MgDrawBox(s16 x,s16 y,u8 w,u8 h){ ArduboyFillRect(x,y,w,h,MG_BLACK); ArduboyDrawRect(x,y,w,h,MG_WHITE); }

static void MgDrawPowerBar(s16 x,s16 y,u8 w,u8 h,float power)
{
	s16 p = (s16)power;
	s16 num = p - MG_BALL_MIN_POWER;
	s16 den = MG_BALL_MAX_POWER - MG_BALL_MIN_POWER;
	u8 fill;
	if(num < 0) num = 0;
	if(num > den) num = den;
	fill = (u8)((num * (w - 2)) / den);
	ArduboyDrawRect(x,y,w,h,MG_WHITE);
	if(fill) ArduboyFillRect(x + 1,y + 1,fill,h - 2,MG_WHITE);
}

static u8 MgPressed(const MgInputState *in,u16 mask){ return ((in->current & mask)!=0u) ? 1u : 0u; }
static u8 MgJustPressed(const MgInputState *in,u16 mask){ return (((in->current & mask)!=0u)&&((in->previous & mask)==0u)) ? 1u:0u; }
static u8 MgJustReleased(const MgInputState *in,u16 mask){ return (((in->current & mask)==0u)&&((in->previous & mask)!=0u)) ? 1u:0u; }
static void MgPollInput(MgGame *g){
	g->input.previous=g->input.current;
    u8 port=(g->playerCount==2 && !g->online && g->state>=MG_STATE_MAP_SUMMARY && g->state<=MG_STATE_GAME_SUMMARY)?g->activePlayer:0;
    MgControlReport report=MgControls_Take(port);
    /* Consume the inactive port too, so its motion cannot leak into a turn. */
    (void)MgControls_Take(port^1u);
    g->input.current=report.buttons;g->input.port=port;g->input.mouse=report.mouse;
    g->input.mouseDx=report.dx;g->input.mouseDy=report.dy;
}

static void MgLoadMap(u8 index,MgMap *dst){ memcpy_P(dst,&mg_maps[index],sizeof(MgMap)); dst->name=(const char*)pgm_read_word(&mg_map_names[index]); }
static u8 MgGetTotalPar(void){u8 total=0;for(u8 i=0;i<MG_MAX_MAPS;i++)total+=pgm_read_byte(&mg_maps[i].par);return total;}

static void MgFocusCamera(MgCameraState *cam,s16 x,s16 y,u8 mapWidth,u8 mapHeight)
{
	s16 maxX,maxY;
	cam->cameraX = x - MG_HALF_SCREEN_W;
	cam->cameraY = y - MG_HALF_SCREEN_H;
	maxX = (mapWidth > MG_SCREEN_W) ? ((s16)mapWidth - MG_SCREEN_W + 5) : 0;
	maxY = (mapHeight > MG_SCREEN_H) ? ((s16)mapHeight - MG_SCREEN_H + 5) : 0;
	if(cam->cameraX > maxX) cam->cameraX = maxX;
	if(cam->cameraY > maxY) cam->cameraY = maxY;
	if(cam->cameraX < -5) cam->cameraX = -5;
	if(cam->cameraY < -5) cam->cameraY = -5;
}

static void MgMoveCamera(MgGame *g,s8 dx,s8 dy)
{
	g->cam.cameraX += dx;
	g->cam.cameraY += dy;
	MgFocusCamera(&g->cam, g->cam.cameraX + MG_HALF_SCREEN_W, g->cam.cameraY + MG_HALF_SCREEN_H, g->map.width, g->map.height);
}

static u8 MgCursorClamp(s16 value,u8 maximum){return value<0?0:value>maximum?maximum:(u8)value;}
static void MgAimCursorFromDirection(MgGame *g)
{
    u8 p=g->input.port;const MgBall *b=&g->balls[g->activePlayer];
    g->cursorX[p]=MgCursorClamp((s16)b->x-g->cam.cameraX+(s16)MgCos8(b->direction)*22/127,MG_SCREEN_W-1);
    g->cursorY[p]=MgCursorClamp((s16)b->y-g->cam.cameraY-(s16)MgSin8(b->direction)*22/127,MG_SCREEN_H-1);
}
static void MgUpdatePointer(MgGame *g)
{
    u8 p=g->input.port,moved=g->input.mouseDx || g->input.mouseDy;
    if(g->cursorState!=g->state || g->cursorPort!=p){
        g->pointerAction=0;
        if(g->state==MG_STATE_AIMING)MgAimCursorFromDirection(g);
        g->cursorState=g->state;g->cursorPort=p;
    }
    if(g->input.mouse)g->cursorVisible[p]=1;
    if(moved){
        g->cursorVisible[p]=1;
        g->cursorX[p]=MgCursorClamp((s16)g->cursorX[p]+g->input.mouseDx,MG_SCREEN_W-1);
        g->cursorY[p]=MgCursorClamp((s16)g->cursorY[p]+g->input.mouseDy,MG_SCREEN_H-1);
        u8 x=g->cursorX[p],y=g->cursorY[p];
        if(g->state==MG_STATE_START_SCREEN && x>=8 && x<98 && y>=4 && y<36)g->startScreenOptionIdx=(y-4)/8;
        else if(g->state==MG_STATE_MULTIPLAYER_SETUP && x>=8 && x<110 && y>=17 && y<37)g->setupOption=(y-17)/10;
        else if(g->state==MG_STATE_PAUSE_MENU){
            if(y>=46 && y<55 && x<62)g->pauseOptionIdx=0;
            else if(y>=55)g->pauseOptionIdx=x<64?1:2;
        }
        else if(g->state==MG_STATE_AIMING && !MgPressed(&g->input,MG_BTN_B) && (!g->online || g->activePlayer==g->localSeat)){
            const MgBall *b=&g->balls[g->activePlayer];
            float dx=(float)x+g->cam.cameraX-b->x,dy=b->y-(float)y-g->cam.cameraY;
            if(dx*dx+dy*dy>=1.0f){
                float angle=atan2f(dy,dx)*(256.0f/6.28318530718f);
                g->balls[g->activePlayer].direction=(u8)((s16)(angle+(angle<0?-0.5f:0.5f))&255);
            }
        }
    }
    if(g->input.current&(MG_BTN_UP|MG_BTN_DOWN|MG_BTN_LEFT|MG_BTN_RIGHT))g->pointerAction=0;
    if(moved && g->state==MG_STATE_HOLE_SELECTION)
        g->pointerAction=(g->cursorY[p]>=30 && g->cursorY[p]<39)?(g->cursorX[p]<64?1:2):0;
    if(moved && g->state==MG_STATE_INSTRUCTIONS)
        g->pointerAction=g->cursorX[p]<32?1:g->cursorX[p]>95?2:0;
    if(g->pointerAction && MgPressed(&g->input,MG_BTN_A)){
        g->input.current&=(u16)~MG_BTN_A;
        if(g->state==MG_STATE_HOLE_SELECTION)g->input.current|=g->pointerAction==1?MG_BTN_UP:MG_BTN_DOWN;
        else if(g->state==MG_STATE_INSTRUCTIONS)g->input.current|=g->pointerAction==1?MG_BTN_LEFT:MG_BTN_RIGHT;
    }
}

static void MgBallResetPower(MgBall *b){ b->power = MG_BALL_DEFAULT_POWER; b->powerIncreasing = 1; }
static void MgBallStartHit(MgBall *b)
{
	s8 cx = MgCos8(b->direction), sy = MgSin8(b->direction);
	b->velocity.x = ((float)cx * b->power) / 127.0f;
	b->velocity.y = -((float)sy * b->power) / 127.0f;
	b->minVelocitySeconds = 0.0f;
}
static void MgBallApplyFriction(MgBall *b,float dt)
{
	b->velocity.x -= b->velocity.x * MG_FRICTION * dt;
	b->velocity.y -= b->velocity.y * MG_FRICTION * dt;
	if(MgLengthSq(b->velocity.x,b->velocity.y) < (MG_MIN_VELOCITY_THRESHOLD * MG_MIN_VELOCITY_THRESHOLD)) b->minVelocitySeconds += dt;
	else b->minVelocitySeconds = 0.0f;
}
static u8 MgBallIsStopped(const MgBall *b){ return (b->minVelocitySeconds >= MG_MIN_VELOCITY_SECONDS_THRESH) ? 1u : 0u; }

static s16 MgGetTotalStrokes(const MgGame *g){ u8 i; s16 total=0; for(i=0;i<MG_MAX_MAPS;i++) total += g->strokes[g->activePlayer][i]; return total; }
static s16 MgGetCurrentHoleDelta(const MgGame *g){ return (s16)g->strokes[g->activePlayer][g->mapIndex] - (s16)g->map.par; }
static s16 MgGetRunDelta(const MgGame *g){ return MgGetTotalStrokes(g) - (s16)g->totalPar; }

static void MgFormatDelta(s16 delta,char *buf)
{
	if(delta > 0){ buf[0]='+'; if(delta>=10){ buf[1]='0'+(delta/10); buf[2]='0'+(delta%10); buf[3]=0; } else { buf[1]='0'+delta; buf[2]=0; } }
	else if(delta < 0){ s16 mag=-delta; buf[0]='-'; if(mag>=10){ buf[1]='0'+(mag/10); buf[2]='0'+(mag%10); buf[3]=0; } else { buf[1]='0'+mag; buf[2]=0; } }
	else { buf[0]='E'; buf[1]=0; }
}

static void MgResetBallForCurrentMap(MgGame *g)
{
	g->balls[g->activePlayer].x = (float)g->map.start.x;
	g->balls[g->activePlayer].y = (float)g->map.start.y;
	g->balls[g->activePlayer].velocity.x = 0.0f;
	g->balls[g->activePlayer].velocity.y = 0.0f;
	g->balls[g->activePlayer].direction = 0;
	g->balls[g->activePlayer].power = MG_BALL_DEFAULT_POWER;
	g->balls[g->activePlayer].powerIncreasing = 1;
	g->balls[g->activePlayer].minVelocitySeconds = 0.0f;
	g->holeNameTimer = 90;
	MgFocusCamera(&g->cam,(s16)g->balls[g->activePlayer].x,(s16)g->balls[g->activePlayer].y,g->map.width,g->map.height);
}

static void MgLoadCurrentMap(MgGame *g){
    MgLoadMap(g->mapIndex,&g->map);g->finishedMask=0;
    g->remoteValid=0;g->cursorState=255;g->turnTimer=75;
    for(u8 p=0;p<g->playerCount;p++){g->activePlayer=p;MgResetBallForCurrentMap(g);}
    g->activePlayer=g->mapIndex%g->playerCount;
    g->input.current=g->input.previous=MgControls_Buttons(g->online?0:g->activePlayer);
}
static void MgStartGameAtMap(MgGame *g,u8 mapIndex,u8 singleHoleMode){ g->mapIndex = mapIndex; g->singleHoleMode = singleHoleMode; MgLoadCurrentMap(g); g->state = g->online?MG_STATE_AIMING:MG_STATE_MAP_SUMMARY; }
static void MgAdvanceAfterHole(MgGame *g)
{
	if(g->singleHoleMode){ g->state = MG_STATE_START_SCREEN; return; }
	g->mapIndex++;
	if(g->mapIndex >= MG_MAX_MAPS){ g->totalScoreDelta = MgGetRunDelta(g); g->state = MG_STATE_GAME_SUMMARY; return; }
	MgLoadCurrentMap(g);
	g->state = g->online?MG_STATE_AIMING:MG_STATE_MAP_SUMMARY;
}
static void MgRestartCurrentHole(MgGame *g){ for(u8 p=0;p<g->playerCount;p++)g->strokes[p][g->mapIndex]=0;MgLoadCurrentMap(g); g->state = MG_STATE_AIMING; }
static void MgQuitToMenu(MgGame *g){ if(g->online)MgNetClose();MgChatReset(g);g->online=0;g->playerCount=1;g->state = MG_STATE_START_SCREEN; g->startScreenOptionIdx = 0; }

static u8 MgRectIntersects(const MgRect *a,const MgRect *b)
{
	if((a->x + a->w) <= b->x) return 0;
	if((b->x + b->w) <= a->x) return 0;
	if((a->y + a->h) <= b->y) return 0;
	if((b->y + b->h) <= a->y) return 0;
	return 1;
}
static u8 MgBallInHole(const MgBall *ball,const MgMap *map)
{
	float r = (float)MG_HOLE_RADIUS - 0.5f;
	return (MgDistSq(ball->x,ball->y,(float)map->end.x,(float)map->end.y) <= (r * r)) ? 1u : 0u;
}

static u8 MgIsCollidingWall(const MgBall *ball,const MgWall *wall)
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

static void MgHandleCollisionWall(MgBall *ball,const MgWall *wall)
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

static u8 MgIsCollidingCircle(const MgBall *ball,const MgCircle *circle)
{
	float dx=ball->x-(float)circle->location.x, dy=ball->y-(float)circle->location.y;
	float r=(float)circle->radius+(float)MG_BALL_RADIUS;
	return ((dx*dx + dy*dy) <= (r*r)) ? 1u : 0u;
}

static void MgHandleCollisionCircle(MgBall *ball,const MgCircle *circle)
{
	float dx=ball->x-(float)circle->location.x, dy=ball->y-(float)circle->location.y, distance=MgLength(dx,dy), nx, ny, dotProduct;
	if(distance <= 0.0001f){ nx=1.0f; ny=0.0f; } else { nx=dx/distance; ny=dy/distance; }
	ball->x += nx; ball->y += ny;
	dotProduct = MgDot(ball->velocity.x, ball->velocity.y, nx, ny);
	ball->velocity.x -= 2.0f * dotProduct * nx;
	ball->velocity.y -= 2.0f * dotProduct * ny;
	ball->velocity.x *= 0.96f; ball->velocity.y *= 0.96f;
}

static u8 MgIsCollidingSandTrap(const MgRect *ballRect,const MgSandTrap *sand)
{
	MgRect sandRect;
	sandRect.x=sand->x; sandRect.y=sand->y; sandRect.w=sand->width; sandRect.h=sand->height;
	return MgRectIntersects(ballRect,&sandRect);
}
static void MgHandleCollisionSandTrap(MgBall *ball,float dt){ u8 i; for(i=0;i<6;i++) MgBallApplyFriction(ball,dt); }

static u8 MgIsCollidingTreadmill(const MgRect *ballRect,const MgTreadmill *treadmill)
{
	MgRect treadRect;
	treadRect.x=treadmill->x; treadRect.y=treadmill->y; treadRect.w=treadmill->width; treadRect.h=treadmill->height;
	return MgRectIntersects(ballRect,&treadRect);
}
static void MgHandleCollisionTreadmill(MgBall *ball,const MgTreadmill *t,float dt)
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

/* A three-pixel integer margin conservatively contains the radius-two float
 * contact region, including truncation toward zero. Refresh after responses. */
static u8 MgNearWall(s16 x,s16 y,const MgWall *w){
    s16 lo=w->p1.x<w->p2.x?w->p1.x:w->p2.x,hi=w->p1.x>w->p2.x?w->p1.x:w->p2.x;
    if(x<lo-3 || x>hi+3)return 0;
    lo=w->p1.y<w->p2.y?w->p1.y:w->p2.y;hi=w->p1.y>w->p2.y?w->p1.y:w->p2.y;
    return y>=lo-3 && y<=hi+3;
}
static u8 MgNearCircle(s16 x,s16 y,const MgCircle *c){
    s16 r=(s16)c->radius+3;
    return x>=(s16)c->location.x-r && x<=(s16)c->location.x+r &&
           y>=(s16)c->location.y-r && y<=(s16)c->location.y+r;
}
static void MgHandleAllCollisions(MgBall *ball,const MgMap *map,float secondsDelta)
{
	u8 i;
	if(MgLengthSq(ball->velocity.x,ball->velocity.y) < 0.25f) return;
    s16 bx=(s16)ball->x,by=(s16)ball->y;

	for(i=0;i<MG_MAX_WALLS;i++)
	{
		const MgWall *wall=&map->walls[i];
		if((wall->p1.x==0)&&(wall->p1.y==0)&&(wall->p2.x==0)&&(wall->p2.y==0)) continue;
		if(MgNearWall(bx,by,wall) && MgIsCollidingWall(ball,wall))
		{
			float wallDir1X=(float)wall->p2.x-(float)wall->p1.x;
			float wallDir1Y=(float)wall->p2.y-(float)wall->p1.y;
			float wallDir2X=(float)wall->p1.x-(float)wall->p2.x;
			float wallDir2Y=(float)wall->p1.y-(float)wall->p2.y;
			float dp1=MgDot(ball->velocity.x,ball->velocity.y,wallDir1X,wallDir1Y);
			float dp2=MgDot(ball->velocity.x,ball->velocity.y,wallDir2X,wallDir2Y);
			if(dp1 > 0.0f){ MgCircle c; c.location.x=wall->p1.x; c.location.y=wall->p1.y; c.radius=1; if(MgIsCollidingCircle(ball,&c)) MgHandleCollisionCircle(ball,&c); else MgHandleCollisionWall(ball,wall); }
			else if(dp2 > 0.0f){ MgCircle c; c.location.x=wall->p2.x; c.location.y=wall->p2.y; c.radius=1; if(MgIsCollidingCircle(ball,&c)) MgHandleCollisionCircle(ball,&c); else MgHandleCollisionWall(ball,wall); }
			else MgHandleCollisionWall(ball,wall);
            bx=(s16)ball->x;by=(s16)ball->y;
		}
	}
	for(i=0;i<MG_MAX_CIRCLES;i++){
        const MgCircle *circle=&map->circles[i];
        if(circle->radius && MgNearCircle(bx,by,circle) && MgIsCollidingCircle(ball,circle)){
            MgHandleCollisionCircle(ball,circle);bx=(s16)ball->x;by=(s16)ball->y;
        }
    }
    MgRect hitbox={bx-1,by-1,2,2};
	for(i=0;i<MG_MAX_SANDTRAPS;i++){ const MgSandTrap *sand=&map->sandTraps[i]; if((sand->width||sand->height) && MgIsCollidingSandTrap(&hitbox,sand)) MgHandleCollisionSandTrap(ball,secondsDelta); }
	for(i=0;i<MG_MAX_TREADMILLS;i++){ const MgTreadmill *t=&map->treadmills[i]; if((t->width||t->height) && MgIsCollidingTreadmill(&hitbox,t)) MgHandleCollisionTreadmill(ball,t,secondsDelta); }
}


static u8 MgAllFinished(const MgGame *g){return g->finishedMask==((1u<<g->playerCount)-1u);}
static void MgNextTurn(MgGame *g)
{
    g->shotSequence++;g->syncStage=0;g->motionFrames=0;
    g->remoteValid=0;g->cursorState=255;g->turnTimer=75;
    if(MgAllFinished(g)){
        g->holeScoreDelta=(s8)MgGetCurrentHoleDelta(g);g->state=MG_STATE_MAP_COMPLETE;return;
    }
    do {g->activePlayer=(g->activePlayer+1)%g->playerCount;}while(g->finishedMask&(1u<<g->activePlayer));
    g->state=MG_STATE_AIMING;
    g->input.current=g->input.previous=MgControls_Buttons(g->online?0:g->activePlayer);
    g->holeNameTimer=90;
    MgFocusCamera(&g->cam,(s16)g->balls[g->activePlayer].x,(s16)g->balls[g->activePlayer].y,g->map.width,g->map.height);
}
static void MgNetError(MgGame *g){g->chatEditing=g->chatGuard=0;g->state=MG_STATE_NET_ERROR;}
static void MgPacket(MgGame *g,u8 type)
{
    g->outgoing[0]=type;g->outgoing[1]=(u8)g->shotSequence;g->outgoing[2]=g->shotSequence>>8;
    g->outgoing[3]=g->mapIndex;g->outgoing[4]=g->activePlayer;g->outgoingLength=5;
}
static void MgPut16(u8 *p,s16 v){p[0]=(u8)v;p[1]=(u16)v>>8;}
static s16 MgRead16(const u8 *p){return (s16)((u16)p[0]|((u16)p[1]<<8));}
static void MgRestPacket(MgGame *g)
{
    MgPacket(g,2);
    for(u8 p=0;p<2;p++){
        s16 x=(s16)(g->balls[p].x*64.0f),y=(s16)(g->balls[p].y*64.0f);
        MgPut16(g->outgoing+5+p*4,x);MgPut16(g->outgoing+7+p*4,y);
        g->balls[p].x=(float)x/64.0f;g->balls[p].y=(float)y/64.0f;
    }
    g->outgoing[13]=g->finishedMask;
    g->outgoing[14]=g->strokes[0][g->mapIndex];g->outgoing[15]=g->strokes[1][g->mapIndex];
    g->outgoingLength=16;
}
static void MgLaunchShot(MgGame *g)
{
    MgBall *b=&g->balls[g->activePlayer];
    b->power=(u8)(b->power+0.5f);
    if(g->online){
        MgNetDiscardPreview();
        MgPacket(g,1);g->outgoing[5]=b->direction;g->outgoing[6]=(u8)b->power;g->outgoingLength=7;
    }
    MgBallStartHit(b);g->strokes[g->activePlayer][g->mapIndex]++;
    g->motionFrames=0;g->state=MG_STATE_BALL_IN_MOTION;
}
static void MgStepBalls(MgGame *g)
{
    u8 moving=0;
    /* Substeps avoid tunneling through a two-pixel ball at maximum power. */
    for(u8 sub=0;sub<2;sub++){
        for(u8 p=0;p<g->playerCount;p++){
            MgBall *b=&g->balls[p];
            if((g->finishedMask&(1u<<p)) || !g->strokes[p][g->mapIndex])continue;
            if(b->velocity.x==0 && b->velocity.y==0)continue;
            b->x+=b->velocity.x*g->secondsDelta*0.5f;b->y+=b->velocity.y*g->secondsDelta*0.5f;
            MgHandleAllCollisions(b,&g->map,g->secondsDelta*0.5f);
            MgBallApplyFriction(b,g->secondsDelta*0.5f);
            if(MgBallInHole(b,&g->map)){
                g->finishedMask|=1u<<p;b->x=g->map.end.x;b->y=g->map.end.y;b->velocity.x=b->velocity.y=0;
            }
        }

    }
    for(u8 p=0;p<g->playerCount;p++){
        MgBall *b=&g->balls[p];
        if(MgBallIsStopped(b) || g->motionFrames>=1800)b->velocity.x=b->velocity.y=0;
        if(b->velocity.x!=0 || b->velocity.y!=0)moving=1;
    }
    g->motionFrames++;
    if(!moving){
        if(g->playerCount==2 && g->strokes[g->activePlayer][g->mapIndex]>=12)g->finishedMask|=1u<<g->activePlayer;
        if(g->online){
            g->state=MG_STATE_NET_SYNC;g->syncStarted=GetVsyncCounter();
            if(g->activePlayer==g->localSeat){MgRestPacket(g);g->syncStage=1;}
        }else MgNextTurn(g);
    }
}
/* Ordered reliable messages are additionally bound to hole, turn and owner. */
static void MgAcceptPacket(MgGame *g)
{
    u8 *v=g->incoming,n=g->incomingLength;
    /* Chat is match-scoped, so shots and hole changes do not invalidate it. */
    if(n && v[0]==9){
        if(n<3 || v[1]>35 || n!=v[1]+2)goto bad;
        for(u8 i=2;i<n;i++)if(v[i]<32 || v[i]>126)goto bad;
        MgChatLog(g,g->localSeat^1u,(const char*)v+2,v[1]);goto ignored;
    }
    /* Presentation can outlive its turn in the reliable carrier. Discard it
     * after a shot/turn boundary instead of applying or faulting gameplay. */
    if(n && v[0]==7){
        if(n!=16 || v[5]>2 || v[7]<MG_BALL_MIN_POWER || v[7]>MG_BALL_MAX_POWER ||
           v[8]>1 || v[9]>=MG_SCREEN_W || v[10]>=MG_SCREEN_H || v[11]>1)goto bad;
        if((u16)MgRead16(v+1)!=g->shotSequence || v[3]!=g->mapIndex || v[4]!=g->activePlayer ||
           g->activePlayer==g->localSeat || g->state!=MG_STATE_AIMING)goto ignored;
        s16 x=MgRead16(v+12),y=MgRead16(v+14);
        s16 maxX=g->map.width>MG_SCREEN_W?g->map.width-MG_SCREEN_W+5:0;
        s16 maxY=g->map.height>MG_SCREEN_H?g->map.height-MG_SCREEN_H+5:0;
        if(x<-5 || x>maxX || y<-5 || y>maxY)goto bad;
        MgBall *b=&g->balls[g->activePlayer];b->direction=v[6];b->power=v[7];b->powerIncreasing=v[8];
        g->remoteMode=v[5];g->remoteCursorX=v[9];g->remoteCursorY=v[10];g->remoteCursorVisible=v[11];
        g->remoteCameraX=x;g->remoteCameraY=y;g->remoteValid=1;goto ignored;
    }
    if(n<5 || (u16)MgRead16(v+1)!=g->shotSequence || v[3]!=g->mapIndex || v[4]!=g->activePlayer)goto bad;
    if(v[0]==1){
        if(n!=7 || g->activePlayer==g->localSeat || g->state!=MG_STATE_AIMING ||
           v[6]<MG_BALL_MIN_POWER || v[6]>MG_BALL_MAX_POWER)goto bad;
        g->balls[g->activePlayer].direction=v[5];g->balls[g->activePlayer].power=v[6];
        g->remoteValid=0;
        MgBallStartHit(&g->balls[g->activePlayer]);g->strokes[g->activePlayer][g->mapIndex]++;
        g->motionFrames=0;g->state=MG_STATE_BALL_IN_MOTION;
    }else if(v[0]==2){
        if(n!=16 || g->activePlayer==g->localSeat)goto bad;
        if(g->state==MG_STATE_BALL_IN_MOTION)return; /* peer may finish rendering first */
        if(g->state!=MG_STATE_NET_SYNC || g->outgoingLength || (v[13]&~3u) ||
           (g->finishedMask&~v[13]) || v[14]!=g->strokes[0][g->mapIndex] || v[15]!=g->strokes[1][g->mapIndex])goto bad;
        for(u8 p=0;p<2;p++){
            float x=(float)MgRead16(v+5+p*4)/64.0f,y=(float)MgRead16(v+7+p*4)/64.0f;
            if(x<-32 || x>g->map.width+32 || y<-32 || y>g->map.height+32)goto bad;
            g->balls[p].x=x;g->balls[p].y=y;g->balls[p].velocity.x=g->balls[p].velocity.y=0;
        }
        g->finishedMask=v[13];MgPacket(g,3);MgNextTurn(g);
    }else if(v[0]==3){
        if(n!=5 || g->activePlayer!=g->localSeat || g->state!=MG_STATE_NET_SYNC || g->syncStage!=1)goto bad;
        MgNextTurn(g);
    }else if(v[0]==4){
        if(n!=5 || g->localSeat!=1 || g->state!=MG_STATE_MAP_COMPLETE)goto bad;
        MgAdvanceAfterHole(g);
    }else if(v[0]==5){
        if(n!=5 || g->localSeat!=1 || g->state!=MG_STATE_GAME_SUMMARY)goto bad;
        MgPacket(g,6);g->syncStage=3;g->syncStarted=GetVsyncCounter();
    }else if(v[0]==6){
        if(n!=5 || g->localSeat!=0 || g->state!=MG_STATE_GAME_SUMMARY || g->syncStage!=2)goto bad;
        MgQuitToMenu(g);
    }else if(v[0]==8){
        if(n!=5 || g->state!=MG_STATE_NET_MATCHUP)goto bad;
        g->readyMask|=1u<<(g->localSeat^1u);
    }else goto bad;
ignored:
    g->incomingLength=0;return;
bad:MgNetError(g);g->incomingLength=0;
}
static void MgQueuePreview(MgGame *g)
{
    if(!g->online || g->activePlayer!=g->localSeat || g->outgoingLength ||
       (g->state!=MG_STATE_AIMING && g->state!=MG_STATE_CHOOSING_POWER && g->state!=MG_STATE_MAP_EXPLORER))return;
    const MgBall *b=&g->balls[g->activePlayer];u8 v[16];
    v[0]=7;MgPut16(v+1,g->shotSequence);v[3]=g->mapIndex;v[4]=g->activePlayer;
    v[5]=g->state==MG_STATE_CHOOSING_POWER?1:g->state==MG_STATE_MAP_EXPLORER?2:0;
    v[6]=b->direction;v[7]=(u8)(b->power+0.5f);v[8]=b->powerIncreasing;
    v[9]=g->cursorX[g->input.port];v[10]=g->cursorY[g->input.port];v[11]=g->cursorVisible[g->input.port];
    MgPut16(v+12,g->cam.cameraX);MgPut16(v+14,g->cam.cameraY);MgNetPreview(v,sizeof v);
}
static void MgOnlineTick(MgGame *g)
{
    if(MgNetPhase()==MG_NET_ERROR){if(g->syncStage==3)MgQuitToMenu(g);else MgNetError(g);return;}
    if(g->outgoingLength && MgNetSend(g->outgoing,g->outgoingLength))g->outgoingLength=0;
    if(!g->incomingLength)g->incomingLength=MgNetReceive(g->incoming);
    if(g->incomingLength)MgAcceptPacket(g);
    if(g->state==MG_STATE_NET_SYNC && (u16)(GetVsyncCounter()-g->syncStarted)>1800u)MgNetError(g);
}

static void MgDrawMenuBackground(MgGame *g)
{
	/* Display cleared the framebuffer; the background has no image bits
     * outside its mask. Copying the complete image is exactly equivalent. */
    memcpy_P(sBuffer,mg_start_ground_img,1024);
	MgDrawPackedMaskedFrame(100,11,mg_start_flag_wave_img,mg_start_flag_wave_mask,18,12,g->cam.startFlagFrame);
}

static void MgDrawStartScreen(MgGame *g)
{
	s16 cursorY;

	MgDrawMenuBackground(g);

	MgDrawText4x6P(10,4,PSTR("Play All Holes"),MG_WHITE);
	MgDrawText4x6P(10,12,PSTR("Select Hole"),MG_WHITE);
	MgDrawText4x6P(10,20,PSTR("Multiplayer"),MG_WHITE);
	MgDrawText4x6P(10,28,PSTR("Instructions"),MG_WHITE);

	cursorY = 4 + ((s16)g->startScreenOptionIdx * 8);
	MgRasterLine(2,cursorY + 2,6,cursorY + 2,MG_WHITE);
	MgRasterLine(6,cursorY + 2,4,cursorY + 0,MG_WHITE);
	MgRasterLine(6,cursorY + 2,4,cursorY + 4,MG_WHITE);
}

static void MgDrawHoleSelection(const MgGame *g)
{
	char nameBuf[20];
	const char *p;
	char ch;
	u8 i = 0;

	MgDrawMenuBackground((MgGame *)g);

	MgDrawText4x6P(10,4,PSTR("Select Hole"),MG_WHITE);

	MgDrawText4x6P(10,14,PSTR("Hole"),MG_WHITE);
	MgDrawNumber4x6(34,14,g->holeSelectionIdx + 1,MG_WHITE);

	p = (const char *)pgm_read_word(&mg_map_names[g->holeSelectionIdx]);
	while((ch = pgm_read_byte(p++)) != 0 && i < sizeof(nameBuf) - 1)
		nameBuf[i++] = ch;
	nameBuf[i] = 0;

	MgDrawText4x6(10,24,nameBuf,MG_WHITE);
	MgDrawText4x6P(10,32,PSTR("< Prev"),MG_WHITE);MgDrawText4x6P(72,32,PSTR("Next >"),MG_WHITE);
	MgDrawText4x6P(10,40,PSTR("A=Start"),MG_WHITE);
	MgDrawText4x6P(10,48,PSTR("B=Back"),MG_WHITE);

	/* cursor */
	MgRasterLine(2,14 + 2,6,14 + 2,MG_WHITE);
	MgRasterLine(6,14 + 2,4,14 + 0,MG_WHITE);
	MgRasterLine(6,14 + 2,4,14 + 4,MG_WHITE);
}

static void MgDrawInstructions(const MgGame *g)
{
	MgDrawPackedBitmapFrame(0,0,mg_instructions,128,64,g->instructionsPageIdx,MG_WHITE);
	if(g->cam.textFlashToggle)
	{
		if(g->instructionsPageIdx > 0) MgDrawChar4x6(0,58,'<',MG_WHITE);
		if(g->instructionsPageIdx < 3) MgDrawChar4x6(123,58,'>',MG_WHITE);
	}
}

static void MgDrawMapSummary(const MgGame *g)
{
	char nameBuf[20], ch; const char *p=g->map.name; u8 j=0;
	while((ch = pgm_read_byte(p++)) != 0 && j < sizeof(nameBuf)-1) nameBuf[j++] = ch;
	nameBuf[j]=0;
	MgDrawBox(28,18,72,26);
	MgDrawText4x6P(46,22,PSTR("Hole"),MG_WHITE);
	MgDrawNumber4x6(70,22,g->mapIndex+1,MG_WHITE);
	MgDrawText4x6(32,30,nameBuf,MG_WHITE);
	MgDrawText4x6P(44,38,PSTR("par"),MG_WHITE);
	MgDrawNumber4x6(62,38,g->map.par,MG_WHITE);
}

static void MgDrawMapExplorerIndicator(MgGame *g)
{
	if(g->cam.textFlashToggle){ MgDrawBox(0,56,50,8); MgDrawText4x6P(2,57,PSTR("View Map"),MG_WHITE); }
}

static void MgDrawMatchup(const MgGame *g)
{
    MgDrawText4x6P(4,1,g->localSeat?PSTR("You are P2"):PSTR("You are P1"),MG_WHITE);
    MgDrawText4x6P(4,10,(g->readyMask&1u)?PSTR("P1: Ready"):PSTR("P1: Waiting"),MG_WHITE);
    MgDrawName(4,18,MgPlayerName(g,0),20);
    MgDrawText4x6P(4,29,(g->readyMask&2u)?PSTR("P2: Ready"):PSTR("P2: Waiting"),MG_WHITE);
    MgDrawName(4,37,MgPlayerName(g,1),20);
    MgDrawText4x6P(4,54,PSTR("A: Ready  B: Cancel"),MG_WHITE);
}
static void MgDrawTurnBanner(const MgGame *g)
{
    char text[21];const char *name=MgPlayerName(g,g->activePlayer);u8 n=0;
    while(n<13 && name[n]){text[n]=name[n];n++;}
    if(n==13 && name[n])text[10]=text[11]=text[12]='.';
    memcpy(text+n,"'s Turn",8);
    s16 x=(MG_SCREEN_W-(s16)(n+7)*6)/2;
    MgDrawBox(1,23,126,18);MgDrawName(x,28,text,20);
}

static void MgDrawPauseMenu(const MgGame *g)
{
	MgDrawBox(1,1,30,9);
	MgDrawText4x6P(3,3,PSTR("Paused"),MG_WHITE);
	MgDrawText4x6P(64,1,PSTR("Hole"),MG_WHITE); MgDrawNumber4x6(87,1,g->mapIndex+1,MG_WHITE);
	MgDrawText4x6P(64,9,PSTR("par"),MG_WHITE); MgDrawNumber4x6(87,9,g->map.par,MG_WHITE);
	MgDrawText4x6P(64,17,PSTR("strokes"),MG_WHITE); MgDrawNumber4x6(99,17,g->strokes[g->activePlayer][g->mapIndex],MG_WHITE);
	MgDrawText4x6P(2,48,(g->pauseOptionIdx==0)?PSTR("> Resume"):PSTR("  Resume"),MG_WHITE);
	MgDrawText4x6P(2,56,(g->pauseOptionIdx==1)?PSTR("> Restart"):PSTR("  Restart"),MG_WHITE);
	MgDrawText4x6P(66,56,(g->pauseOptionIdx==2)?PSTR("> Exit"):PSTR("  Exit"),MG_WHITE);
}

static void MgDrawMapCompleteSummary(const MgGame *g)
{

    if(g->playerCount==2){
        MgDrawBox(8,10,112,44);
        MgDrawText4x6P(18,14,PSTR("Hole Complete!"),MG_WHITE);
        MgDrawText4x6P(18,25,PSTR("P1"),MG_WHITE);MgDrawNumber4x6(36,25,g->strokes[0][g->mapIndex],MG_WHITE);
        MgDrawText4x6P(68,25,PSTR("P2"),MG_WHITE);MgDrawNumber4x6(86,25,g->strokes[1][g->mapIndex],MG_WHITE);
        MgDrawText4x6P(18,39,g->online?(g->localSeat?PSTR("Wait for P1"):PSTR("A: Next Hole")):PSTR("A: Next Hole"),MG_WHITE);
        return;
    }
	char deltaBuf[4];
	MgFormatDelta(g->holeScoreDelta,deltaBuf);
	MgDrawBox(16,10,96,42);
	MgDrawText4x6P(28,16,PSTR("Hole Complete!"),MG_WHITE);
	MgDrawText4x6P(24,26,PSTR("par:"),MG_WHITE); MgDrawNumber4x6(50,26,g->map.par,MG_WHITE);
	MgDrawText4x6P(24,34,PSTR("strokes:"),MG_WHITE); MgDrawNumber4x6(64,34,g->strokes[g->activePlayer][g->mapIndex],MG_WHITE);
	if(!g->singleHoleMode){ MgDrawText4x6P(24,42,PSTR("total:"),MG_WHITE); MgDrawText4x6(56,42,deltaBuf,MG_WHITE); }
	MgDrawText4x6P(24,50,PSTR("Press A"),MG_WHITE);
}

static void MgDrawGameSummary(const MgGame *g)
{

    if(g->playerCount==2){
        s16 totals[2]={0,0};
        for(u8 p=0;p<2;p++)for(u8 h=0;h<MG_MAX_MAPS;h++)totals[p]+=g->strokes[p][h];
        MgDrawBox(4,6,120,52);
        MgDrawText4x6P(14,10,PSTR("All Holes Complete!"),MG_WHITE);
        MgDrawText4x6P(14,23,PSTR("P1"),MG_WHITE);MgDrawNumber4x6(32,23,totals[0],MG_WHITE);
        MgDrawText4x6P(68,23,PSTR("P2"),MG_WHITE);MgDrawNumber4x6(86,23,totals[1],MG_WHITE);
        MgDrawText4x6P(24,35,totals[0]==totals[1]?PSTR("Draw!"):(totals[0]<totals[1]?PSTR("P1 Wins!"):PSTR("P2 Wins!")),MG_WHITE);
        MgDrawText4x6P(14,47,(g->online && g->localSeat)?PSTR("Wait for P1"):PSTR("A: Main Menu"),MG_WHITE);return;
    }
	char deltaBuf[4];
	s16 totalStrokes = MgGetTotalStrokes(g);
	MgFormatDelta(g->totalScoreDelta,deltaBuf);
	MgDrawBox(10,8,108,48);
	MgDrawText4x6P(24,14,PSTR("All Holes Complete!"),MG_WHITE);
	MgDrawText4x6P(16,28,PSTR("Par:"),MG_WHITE); MgDrawNumber4x6(40,28,g->totalPar,MG_WHITE);
	MgDrawText4x6P(64,28,PSTR("Strokes:"),MG_WHITE); MgDrawNumber4x6(104,28,totalStrokes,MG_WHITE);
	MgDrawText4x6P(16,40,PSTR("Total:"),MG_WHITE); MgDrawText4x6(46,40,deltaBuf,MG_WHITE);
	MgDrawText4x6P(16,50,PSTR("A/B Menu"),MG_WHITE);
}

static void MgDrawMap(MgGame *g)
{
	u8 i;
	s16 drawX,drawY;
	const MgMap *map=&g->map;
	const MgCameraState *cam=&g->cam;

    /* Iterate only visible grid points; use signed coordinates so wide maps
     * cannot wrap an 8-bit loop counter at the right or bottom edge. */
    s16 firstX=cam->cameraX>8?8+((cam->cameraX+7)/16)*16:8;
    s16 firstY=cam->cameraY>8?8+((cam->cameraY+7)/16)*16:8;
    for(s16 gx=firstX;gx<map->width && gx<cam->cameraX+MG_SCREEN_W;gx+=16)
        for(s16 gy=firstY;gy<map->height && gy<cam->cameraY+MG_SCREEN_H;gy+=16)
            ArduboyDrawPixel(gx-cam->cameraX,gy-cam->cameraY,MG_WHITE);

	for(i=0;i<MG_MAX_TREADMILLS;i++)
	{
		const MgTreadmill *t=&map->treadmills[i];
		const u8 *sprite=mg_treadmill_right;
		if(!t->width && !t->height) continue;
		if(t->direction == MG_DIR_UP) sprite = mg_treadmill_up;
		else if(t->direction == MG_DIR_DOWN) sprite = mg_treadmill_down;
		else if(t->direction == MG_DIR_LEFT) sprite = mg_treadmill_left;
        MgRasterTileRect((s16)t->x-cam->cameraX,(s16)t->y-cam->cameraY,t->width,t->height,sprite+(u16)cam->treadmillFrame*8);
	}

	for(i=0;i<MG_MAX_CIRCLES;i++)
	{
		const MgCircle *c=&map->circles[i];
		if(!c->radius) continue;
		drawX = (s16)c->location.x - cam->cameraX;
		drawY = (s16)c->location.y - cam->cameraY;
		if(drawX + c->radius < 0 || drawX - c->radius >= MG_SCREEN_W || drawY + c->radius < 0 || drawY - c->radius >= MG_SCREEN_H) continue;
		MgRasterCircle(drawX,drawY,c->radius);
	}

	for(i=0;i<MG_MAX_SANDTRAPS;i++)
	{
		const MgSandTrap *s=&map->sandTraps[i];
		if(!s->width && !s->height) continue;
        MgRasterTileRect((s16)s->x-cam->cameraX,(s16)s->y-cam->cameraY,s->width,s->height,mg_sandtrap);
	}

	for(i=0;i<MG_MAX_WALLS;i++)
	{
		const MgWall *w=&map->walls[i];
		if((w->p1.x|w->p1.y|w->p2.x|w->p2.y) == 0) continue;
		MgRasterLine((s16)w->p1.x - cam->cameraX, (s16)w->p1.y - cam->cameraY, (s16)w->p2.x - cam->cameraX, (s16)w->p2.y - cam->cameraY, MG_WHITE);
	}
}

static void MgDrawHole(MgGame *g,u8 x,u8 y,u8 withFlag)
{
	s16 sx=(s16)x - g->cam.cameraX, sy=(s16)y - g->cam.cameraY;
	if(withFlag) MgDrawPackedMaskedFrame(sx - 4, sy - 11, mg_hole_with_flag_img, mg_hole_with_flag_mask, 8, 16, g->cam.holeFrame);
	else MgDrawPackedMaskedFrame(sx - 3, sy - 3, mg_hole_no_flag_img, mg_hole_no_flag_mask, 8, 8, g->cam.holeFrame);
}

static void MgDrawBall(const MgBall *ball,const MgCameraState *cam){ ArduboyFillCircle((s16)ball->x - cam->cameraX,(s16)ball->y - cam->cameraY,MG_BALL_RADIUS,MG_WHITE); }
static void MgDrawPlayers(const MgGame *g)
{
    for(u8 p=0;p<g->playerCount;p++){
        if(g->finishedMask&(1u<<p))continue;
        if(p!=g->activePlayer && !g->strokes[p][g->mapIndex])continue;
        const MgBall *b=&g->balls[p];
        s16 x=(s16)b->x-g->cam.cameraX,y=(s16)b->y-g->cam.cameraY;
        if(p==g->activePlayer)MgDrawBall(b,&g->cam);
        else ArduboyDrawCircle(x,y,MG_BALL_RADIUS,MG_WHITE);
        if(g->playerCount==2)MgDrawChar4x6(x+4,y-3,'1'+p,MG_WHITE);
    }
}

static u8 MgIsBallNearHole(const MgGame *g){ return (MgDistSq(g->balls[g->activePlayer].x,g->balls[g->activePlayer].y,(float)g->map.end.x,(float)g->map.end.y) < 225.0f) ? 1u : 0u; }

static void MgDrawAimHud(const MgBall *ball,const MgCameraState *cam)
{
	s16 sx=(s16)ball->x - cam->cameraX;
	s16 sy=(s16)ball->y - cam->cameraY;
	s8 cx=MgCos8(ball->direction), syv=MgSin8(ball->direction);
	s16 ex = sx + (((s16)cx * 24) / 127);
	s16 ey = sy - (((s16)syv * 24) / 127);
	MgRasterLine(sx,sy,ex,ey,MG_WHITE);
	MgDrawBox(0,0,26,8); MgDrawPowerBar(1,1,24,6,ball->power);

}

void MgInit(MgGame *g,u8 mapIndex)
{
	memset(g,0,sizeof(MgGame));MgChatReset(g);
	(void)mapIndex;
	g->playerCount=1;g->cursorX[0]=g->cursorX[1]=64;g->cursorY[0]=g->cursorY[1]=32;g->cursorState=255;
	g->totalPar = MgGetTotalPar();
	g->secondsDelta = 1.0f / 60.0f;
	g->cam.startFlagDir = 1;
	g->state = MG_STATE_START_SCREEN;
	g->mapIndex = 0;
	MgLoadCurrentMap(g);
}

void MgTick(MgGame *g)
{
	static u8 frame5=0, frame8=0, frame15=0, flash30=0;
	MgPollInput(g);
    for(u8 port=0;port<2;port++)MgChatKey(g,MgKeyboardGet(port));
    if(g->online && g->state!=MG_STATE_NET_CONNECT && g->state!=MG_STATE_NET_ERROR){
        MgOnlineTick(g);
        if((g->input.current&(MG_BTN_START|MG_BTN_SELECT))==(MG_BTN_START|MG_BTN_SELECT)){MgQuitToMenu(g);return;}
        if(g->activePlayer!=g->localSeat && (g->state==MG_STATE_AIMING || g->state==MG_STATE_CHOOSING_POWER)){
            g->input.current=g->input.previous=0;g->input.mouseDx=g->input.mouseDy=0;
        }
    }
    if(g->chatGuard && !g->chatEditing && !g->input.current)g->chatGuard=0;
    if(g->chatEditing || g->chatGuard){
        g->input.current=g->input.previous=0;g->input.mouseDx=g->input.mouseDy=0;
        /* A held mouse putt must not become a release-shot during typing. */
        if(g->state==MG_STATE_CHOOSING_POWER){g->state=MG_STATE_AIMING;g->pointerAction=0;}
    }
    MgUpdatePointer(g);
	g->secondsDelta = 1.0f / 60.0f;
    if(g->turnTimer)g->turnTimer--;
    if(g->online && g->activePlayer!=g->localSeat && g->state==MG_STATE_AIMING && g->remoteValid && g->remoteMode==1){
        MgBall *b=&g->balls[g->activePlayer];
        b->power+=(b->powerIncreasing?1.0f:-1.0f)*MG_POWER_CHANGE_PER_SECOND*g->secondsDelta;
        if(b->power>=MG_BALL_MAX_POWER){b->power=MG_BALL_MAX_POWER;b->powerIncreasing=0;}
        if(b->power<=MG_BALL_MIN_POWER){b->power=MG_BALL_MIN_POWER;b->powerIncreasing=1;}
    }
	if(g->holeNameTimer) g->holeNameTimer--;

	if(g->state == MG_STATE_START_SCREEN)
	{
		if(MgJustPressed(&g->input,MG_BTN_UP) && g->startScreenOptionIdx) g->startScreenOptionIdx--;
		if(MgJustPressed(&g->input,MG_BTN_DOWN) && g->startScreenOptionIdx < 3) g->startScreenOptionIdx++;
		if(MgJustPressed(&g->input,MG_BTN_A))
		{
			if(g->startScreenOptionIdx == 0){ g->playerCount=1;g->online=0;memset(g->strokes,0,sizeof(g->strokes)); MgStartGameAtMap(g,0,0); }
			else if(g->startScreenOptionIdx == 1){g->playerCount=1;g->online=0;g->state = MG_STATE_HOLE_SELECTION;}
			else if(g->startScreenOptionIdx == 2){g->setupOption=0;g->state=MG_STATE_MULTIPLAYER_SETUP;}
			else { g->instructionsPageIdx = 0; g->state = MG_STATE_INSTRUCTIONS; }
		}
	}
    else if(g->state==MG_STATE_MULTIPLAYER_SETUP){
        if(MgJustPressed(&g->input,MG_BTN_UP) && g->setupOption)g->setupOption--;
        if(MgJustPressed(&g->input,MG_BTN_DOWN) && g->setupOption<1)g->setupOption++;
        if(MgJustPressed(&g->input,MG_BTN_B))g->state=MG_STATE_START_SCREEN;
        if(MgJustPressed(&g->input,MG_BTN_A)){
            {
                memset(g->strokes,0,sizeof g->strokes);g->playerCount=2;g->shotSequence=0;
                g->outgoingLength=g->incomingLength=g->syncStage=0;
                g->online=g->setupOption==1;
                if(g->online){MgChatReset(g);MgNetBegin();g->state=MG_STATE_NET_CONNECT;}
                else MgStartGameAtMap(g,0,0);
            }
        }
    }
    else if(g->state==MG_STATE_NET_CONNECT){
        if(MgJustPressed(&g->input,MG_BTN_B)){MgQuitToMenu(g);return;}
        if(MgNetPhase()==MG_NET_ERROR)MgNetError(g);
        else if(MgNetPhase()==MG_NET_PLAY){
            g->localSeat=MgNetSeat();MgStartGameAtMap(g,0,0);
            g->state=MG_STATE_NET_MATCHUP;g->readyMask=0;g->turnTimer=0;
            MgTextPutP(2,0,PSTR("Enter: chat  Esc: cancel  35 chars max"));
        }
    }
    else if(g->state==MG_STATE_NET_MATCHUP){
        if(MgJustPressed(&g->input,MG_BTN_B)){MgQuitToMenu(g);return;}
        if(MgJustPressed(&g->input,MG_BTN_A) && !(g->readyMask&(1u<<g->localSeat)) && !g->outgoingLength){
            g->readyMask|=1u<<g->localSeat;MgPacket(g,8);
        }
        if(g->readyMask==3 && !g->outgoingLength){
            g->state=MG_STATE_AIMING;g->turnTimer=75;g->cursorState=255;
            g->input.current=g->input.previous=MgControls_Buttons(0);
        }
    }
    else if(g->state==MG_STATE_NET_ERROR){
        if(MgJustPressed(&g->input,MG_BTN_A) || MgJustPressed(&g->input,MG_BTN_B))MgQuitToMenu(g);
    }
	else if(g->state == MG_STATE_HOLE_SELECTION)
	{
		if(MgJustPressed(&g->input,MG_BTN_UP) && g->holeSelectionIdx) g->holeSelectionIdx--;
		if(MgJustPressed(&g->input,MG_BTN_DOWN) && g->holeSelectionIdx < (MG_MAX_MAPS-1)) g->holeSelectionIdx++;
		if(MgJustPressed(&g->input,MG_BTN_A)){ memset(g->strokes,0,sizeof(g->strokes)); MgStartGameAtMap(g,g->holeSelectionIdx,1); }
		if(MgJustPressed(&g->input,MG_BTN_B)) g->state = MG_STATE_START_SCREEN;
	}
	else if(g->state == MG_STATE_INSTRUCTIONS)
	{
		if(MgJustPressed(&g->input,MG_BTN_LEFT) && g->instructionsPageIdx > 0) g->instructionsPageIdx--;
		if(MgJustPressed(&g->input,MG_BTN_RIGHT) && g->instructionsPageIdx < 3) g->instructionsPageIdx++;
		if(MgJustPressed(&g->input,MG_BTN_A) || MgJustPressed(&g->input,MG_BTN_B)) g->state = MG_STATE_START_SCREEN;
	}
	else if(g->state == MG_STATE_MAP_SUMMARY)
	{
		if(MgJustPressed(&g->input,MG_BTN_B)) g->state = MG_STATE_START_SCREEN;
		else if(MgJustPressed(&g->input,MG_BTN_A)){ g->state = MG_STATE_AIMING; g->holeNameTimer = 90;g->turnTimer=75; }
	}
	else if(g->state == MG_STATE_AIMING)
	{
		if(!g->online && MgJustPressed(&g->input,MG_BTN_START)){ g->stateBeforePause = g->state; g->pauseOptionIdx = 0; g->state = MG_STATE_PAUSE_MENU; }
		else if(MgPressed(&g->input,MG_BTN_B)){ g->stateBeforePause = g->state; g->state = MG_STATE_MAP_EXPLORER; }
		else
		{
			if(MgPressed(&g->input,MG_BTN_LEFT)) g->balls[g->activePlayer].direction += MG_AIM_STEP;
			if(MgPressed(&g->input,MG_BTN_RIGHT)) g->balls[g->activePlayer].direction -= MG_AIM_STEP;
			if(MgPressed(&g->input,MG_BTN_LEFT|MG_BTN_RIGHT))MgAimCursorFromDirection(g);
			if(MgJustPressed(&g->input,MG_BTN_A)){ g->state = MG_STATE_CHOOSING_POWER; MgBallResetPower(&g->balls[g->activePlayer]); }
		}
	}
	else if(g->state == MG_STATE_CHOOSING_POWER)
	{
		if(!g->online && MgJustPressed(&g->input,MG_BTN_START)){ g->stateBeforePause = g->state; g->pauseOptionIdx = 0; g->state = MG_STATE_PAUSE_MENU; }
		else if(MgJustPressed(&g->input,MG_BTN_B))g->state=MG_STATE_AIMING;
		else
		{
			if(g->balls[g->activePlayer].powerIncreasing)
			{
				g->balls[g->activePlayer].power += MG_POWER_CHANGE_PER_SECOND * g->secondsDelta;
				if(g->balls[g->activePlayer].power >= MG_BALL_MAX_POWER){ g->balls[g->activePlayer].power = MG_BALL_MAX_POWER; g->balls[g->activePlayer].powerIncreasing = 0; }
			}
			else
			{
				g->balls[g->activePlayer].power -= MG_POWER_CHANGE_PER_SECOND * g->secondsDelta;
				if(g->balls[g->activePlayer].power <= MG_BALL_MIN_POWER){ g->balls[g->activePlayer].power = MG_BALL_MIN_POWER; g->balls[g->activePlayer].powerIncreasing = 1; }
			}
			if(MgJustReleased(&g->input,MG_BTN_A))MgLaunchShot(g);
		}
	}
	else if(g->state == MG_STATE_MAP_EXPLORER)
	{
		if(MgPressed(&g->input,MG_BTN_LEFT)) MgMoveCamera(g,-2,0);
		if(MgPressed(&g->input,MG_BTN_RIGHT)) MgMoveCamera(g,2,0);
		if(MgPressed(&g->input,MG_BTN_UP)) MgMoveCamera(g,0,-2);
		if(MgPressed(&g->input,MG_BTN_DOWN)) MgMoveCamera(g,0,2);
        if(g->input.mouseDx || g->input.mouseDy)MgMoveCamera(g,g->input.mouseDx,g->input.mouseDy);
		if(!g->online && MgJustPressed(&g->input,MG_BTN_START)){ g->stateBeforePause = MG_STATE_AIMING; g->pauseOptionIdx = 0; g->state = MG_STATE_PAUSE_MENU; }
		else if(!MgPressed(&g->input,MG_BTN_B)) g->state = MG_STATE_AIMING;
	}
	else if(g->state == MG_STATE_BALL_IN_MOTION)MgStepBalls(g);
	else if(g->state == MG_STATE_MAP_COMPLETE)
	{
		if(!g->online && MgJustPressed(&g->input,MG_BTN_START)){ g->stateBeforePause = g->state; g->pauseOptionIdx = 0; g->state = MG_STATE_PAUSE_MENU; }
		else if(MgJustPressed(&g->input,MG_BTN_A) && (!g->online || g->localSeat==0)){
            if(g->online){if(g->outgoingLength)return;MgPacket(g,4);}
            MgAdvanceAfterHole(g);return;
        }
	}
	else if(g->state == MG_STATE_GAME_SUMMARY)
	{
		if((MgJustPressed(&g->input,MG_BTN_A) || MgJustPressed(&g->input,MG_BTN_B)) && !g->online)MgQuitToMenu(g);
        else if(g->online && g->localSeat==0 && MgJustPressed(&g->input,MG_BTN_A) && !g->outgoingLength){
            MgPacket(g,5);g->syncStage=2;
        }
        if(g->online && g->syncStage==3 && (u16)(GetVsyncCounter()-g->syncStarted)>1800u)MgQuitToMenu(g);
	}
	else if(g->state == MG_STATE_PAUSE_MENU)
	{
		if(MgJustPressed(&g->input,MG_BTN_UP) && g->pauseOptionIdx) g->pauseOptionIdx--;
		if(MgJustPressed(&g->input,MG_BTN_DOWN) && g->pauseOptionIdx < 2) g->pauseOptionIdx++;
		if(MgJustPressed(&g->input,MG_BTN_B) || MgJustPressed(&g->input,MG_BTN_START)) g->state = g->stateBeforePause;
		else if(MgJustPressed(&g->input,MG_BTN_A))
		{
			if(g->pauseOptionIdx == 0) g->state = g->stateBeforePause;
			else if(g->pauseOptionIdx == 1) MgRestartCurrentHole(g);
			else MgQuitToMenu(g);
		}
	}

	if(g->state == MG_STATE_AIMING || g->state == MG_STATE_CHOOSING_POWER || g->state == MG_STATE_BALL_IN_MOTION)
		MgFocusCamera(&g->cam,(s16)g->balls[g->activePlayer].x,(s16)g->balls[g->activePlayer].y,g->map.width,g->map.height);
    if(g->online && g->activePlayer!=g->localSeat && g->state==MG_STATE_AIMING && g->remoteValid){
        g->cam.cameraX=g->remoteCameraX;g->cam.cameraY=g->remoteCameraY;
    }
    MgQueuePreview(g);

	frame5++; frame8++; frame15++; flash30++;
	if(frame5 >= 5){ frame5 = 0; g->cam.treadmillFrame = (g->cam.treadmillFrame + 1) & 7; }
	if(frame8 >= 8)
	{
		frame8 = 0;
		g->cam.startFlagFrame = (u8)(g->cam.startFlagFrame + g->cam.startFlagDir);
		if(g->cam.startFlagFrame >= 5){ g->cam.startFlagFrame = 5; g->cam.startFlagDir = -1; }
		else if(g->cam.startFlagFrame == 0){ g->cam.startFlagDir = 1; }
	}
	if(frame15 >= 15){ frame15 = 0; g->cam.holeFrame = (g->cam.holeFrame + 1) & 3; }
	if(flash30 >= 30){ flash30 = 0; g->cam.textFlashToggle ^= 1; }
}

static void MgDrawTextPanel(const MgGame *g){
    u8 playing=(g->state>=MG_STATE_MAP_SUMMARY && g->state<=MG_STATE_GAME_SUMMARY) || g->state==MG_STATE_NET_SYNC;
    if(!playing && !(g->online && g->state==MG_STATE_NET_MATCHUP)){
        MgTextClear(0,MG_TEXT_ROWS);MgTextCommit();return;
    }
    MgTextClear(0,2);
    u8 col=MgTextPutP(0,0,PSTR("H"));col=MgTextNumber(0,col,g->mapIndex+1);
    col=MgTextPutP(0,col,PSTR("/9 PAR"));col=MgTextNumber(0,col,g->map.par);
    for(u8 p=0;p<g->playerCount;p++){
        col=MgTextPutP(0,col,p?PSTR(" P2:"):PSTR(" P1:"));col=MgTextNumber(0,col,g->strokes[p][g->mapIndex]);
    }
    const MgBall *ball=&g->balls[g->activePlayer];
    col=MgTextPutP(0,col,PSTR(" ANG"));col=MgTextNumber(0,col,MgAngleDeg(ball->direction));
    col=MgTextPutP(0,col,PSTR(" PWR"));MgTextNumber(0,col,(u8)ball->power);
    col=MgTextPut(1,0,MgPlayerName(g,g->activePlayer));
    col=MgTextPutP(1,col,g->state==MG_STATE_NET_MATCHUP?PSTR(" - Ready?"):
        g->state==MG_STATE_BALL_IN_MOTION?PSTR(" is putting"):
        g->state==MG_STATE_NET_SYNC?PSTR(" - syncing"):
        g->state==MG_STATE_MAP_COMPLETE?PSTR(" - hole complete"):PSTR("'s turn"));
    if(g->online && g->state!=MG_STATE_NET_MATCHUP && g->activePlayer==g->localSeat)MgTextPutP(1,col,PSTR(" (you)"));
    if(g->online){
        MgTextClear(5,1);
        if(g->chatEditing){
            MgTextPutP(5,0,PSTR("> "));MgTextPut(5,2,g->chatDraft);
            vm22_text[5*MG_TEXT_COLS+2+g->chatLength]='_';
            if(MgNetChatBusy())MgTextPutP(5,37,PSTR(".."));
        }
    }else MgTextClear(2,4);
    MgTextCommit();
}

void MgDisplay(const MgGame *g)
{
	ArduboyClear();
	if(g->state == MG_STATE_START_SCREEN) MgDrawStartScreen((MgGame*)g);

    else if(g->state==MG_STATE_MULTIPLAYER_SETUP){
        MgDrawText4x6P(10,3,PSTR("Multiplayer"),MG_WHITE);
        MgDrawText4x6P(10,17,PSTR("Two Controllers"),MG_WHITE);
        MgDrawText4x6P(10,27,PSTR("Uzenet Online"),MG_WHITE);
        MgDrawText4x6P(10,39,PSTR("Ghost Balls"),MG_WHITE);
        MgDrawChar4x6(2,17+10*g->setupOption,'>',MG_WHITE);
        MgDrawText4x6P(2,49,PSTR("A: Choose   B: Back"),MG_WHITE);

    }
    else if(g->state==MG_STATE_NET_CONNECT || g->state==MG_STATE_NET_ERROR){
        MgDrawText4x6P(5,5,PSTR("Uzenet MiniGolf"),MG_WHITE);
        if(g->state==MG_STATE_NET_ERROR){
            MgDrawText4x6P(5,20,PSTR("Connection Lost"),MG_WHITE);
            MgDrawText4x6P(5,30,PSTR("A/B: Main Menu"),MG_WHITE);
        }else{
            MgDrawText4x6P(5,20,MgNetPhase()==MG_NET_ENTER?PSTR("Connecting Module..."):MgNetPhase()==MG_NET_NAMES?PSTR("Loading Names..."):PSTR("Finding Player..."),MG_WHITE);
            MgDrawText4x6P(5,30,PSTR("Ghost Balls"),MG_WHITE);
            MgDrawText4x6P(5,43,PSTR("B: Cancel"),MG_WHITE);
        }
    }
	else if(g->state==MG_STATE_NET_MATCHUP)MgDrawMatchup(g);
	else if(g->state == MG_STATE_HOLE_SELECTION) MgDrawHoleSelection((MgGame*)g);
	else if(g->state == MG_STATE_INSTRUCTIONS) MgDrawInstructions(g);
	else if(g->state == MG_STATE_MAP_SUMMARY)
	{
		MgDrawMap((MgGame*)g);
		MgDrawHole((MgGame*)g,g->map.end.x,g->map.end.y,!MgIsBallNearHole(g));
		MgDrawPlayers(g);
		MgDrawMapSummary(g);
	}
	else if(g->state == MG_STATE_GAME_SUMMARY) MgDrawGameSummary(g);
	else
	{
		MgDrawMap((MgGame*)g);
		MgDrawHole((MgGame*)g,g->map.end.x,g->map.end.y,!MgIsBallNearHole(g));
		MgDrawPlayers(g);
		if((g->state == MG_STATE_AIMING || g->state == MG_STATE_CHOOSING_POWER) &&
           !(g->online && g->activePlayer!=g->localSeat && g->remoteValid && g->remoteMode==2))MgDrawAimHud(&g->balls[g->activePlayer],&g->cam);
		if(g->state == MG_STATE_MAP_EXPLORER) MgDrawMapExplorerIndicator((MgGame*)g);
		if(g->state == MG_STATE_PAUSE_MENU) MgDrawPauseMenu(g);
		if(g->state == MG_STATE_MAP_COMPLETE) MgDrawMapCompleteSummary(g);
	}
    u8 p=g->input.port;
    if(g->cursorVisible[p] && g->state!=MG_STATE_BALL_IN_MOTION && g->state!=MG_STATE_NET_SYNC &&
       (!g->online || g->state!=MG_STATE_AIMING || g->activePlayer==g->localSeat)){
        s16 x=g->cursorX[p],y=g->cursorY[p];
        MgRasterLine(x-3,y,x+3,y,MG_INVERT);MgRasterLine(x,y-3,x,y+3,MG_INVERT);
    }
    if(g->online && g->activePlayer!=g->localSeat && g->state==MG_STATE_AIMING && g->remoteValid && g->remoteCursorVisible){
        s16 x=g->remoteCursorX,y=g->remoteCursorY;
        MgRasterLine(x-3,y,x+3,y,MG_INVERT);MgRasterLine(x,y-3,x,y+3,MG_INVERT);
    }
    if(g->playerCount==2 && g->turnTimer && g->state==MG_STATE_AIMING &&
       !(g->online && g->activePlayer!=g->localSeat && g->remoteValid && g->remoteMode!=0))MgDrawTurnBanner(g);
	MgDrawTextPanel(g);
	ArduboyDisplay();
}

MgGame mg_game;
int main(void)
{
	MgGame *game=&mg_game;
	MgControls_Init();MgInit(game,0);
	UZENET_ROM_IDENTITY_KEEP(mg_identity);
    u16 tick=GetVsyncCounter();
    while(1){
        MgNetWaitVsync();MgNetPoll();MgControls_Poll();
        u16 frame=GetVsyncCounter(),elapsed=(u16)(frame-tick);
        /* Full text scanout can make one course redraw span two fields.
         * Preserve 60 Hz physics/input steps without repeating mouse motion.
         * Bound recovery after a blocking reconnect/cancel or long stall. */
        if(elapsed>4){elapsed=4;tick=frame-4;}
        while(elapsed--){MgTick(game);tick++;MgNetPoll();}
        MgDisplay(game);
    }
	return 0;
}
