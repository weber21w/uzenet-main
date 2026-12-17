#include <stdint.h>
#include <string.h>
#include "Engine.h"
#include "Renderer.h"
#include "MathsFunctions.h"
#ifdef UZEBOX
#include "Controls.h"
#endif
#ifdef UZEBOX
#include "../Uzebox/Generated/ColourAssets.inc.h"
#else
#include "Generated/Pitch.inc.h"
#endif

const Font smallFont PROGMEM = { smallFontData, 5, 8, 6, 6 };
const Font largeFont PROGMEM = { largeFontData, 15, 16, 15, 6 };

Renderer::Renderer() 
{
    largeMessage = nullptr;
    largeMessageCounter = 0;
    largeMessageX = 0;
	for (int n = 0; n < NUM_DRAWABLES; n++)
	{
		drawOrder[n] = n;
	}
}

void Renderer::draw()
{
#ifdef UZEBOX
    setGrassScroll(engine.camera.y);
#endif
	int tileX = engine.camera.x / TILE_SIZE;
	int tileY = engine.camera.y / TILE_SIZE;
	int offsetX = engine.camera.x & (TILE_SIZE - 1);
	int offsetY = engine.camera.y & (TILE_SIZE - 1);
	int outY = -offsetY;
#ifdef UZEBOX
    uint8_t bannerHalf=largeMessageCounter<=0?0:largeMessageCounter<9?largeMessageCounter:
        largeMessageCounter>51?60-largeMessageCounter:9;
#endif

	for (int y = 0; y < (DISPLAYHEIGHT / TILE_SIZE) + 1; y++)
	{
		int outX = -offsetX;
		for (int x = 0; x < (DISPLAYWIDTH / TILE_SIZE) + 1; x++)
		{
			int tile = pgm_read_byte(&bgTileMap[(tileY + y) * (256 / 8) + tileX + x]);

			#ifdef UZEBOX
            if(tile && !(bannerHalf && outY>=HALF_DISPLAYHEIGHT-bannerHalf && outY+8<=HALF_DISPLAYHEIGHT+bannerHalf))
#endif
            drawBitmap(outX, outY, bgTiles + (TILE_SIZE_BYTES * tile), TILE_SIZE, TILE_SIZE, 1);
			outX += TILE_SIZE;
		}
		outY += TILE_SIZE;
	}

	for (int n = 0; n < NUM_DRAWABLES; n++)
	{
		uint8_t index = drawOrder[n];

		// Sort
		if (n < NUM_DRAWABLES - 1)
		{
			uint8_t next = drawOrder[n + 1];

			if (getSortPosition(index) > getSortPosition(next))
			{
				drawOrder[n] = next;
				drawOrder[n + 1] = index;
				index = next;
			}
		}

		switch (index)
		{
		default:
			drawPerson(index);
			break;
		case BALL_DRAWABLE:
#ifndef UZEBOX
			drawBall();
#endif
			break;
		case BALL_SHADOW_DRAWABLE:
			drawBallShadow();
			break;
		case LOWER_GOAL_DRAWABLE:
			drawLowerGoal();
			break;
		case UPPER_GOAL_DRAWABLE:
			drawUpperGoal();
			break;
		}
	}

#ifdef UZEBOX
    // The ball and its landing guide stay visible above crowded kits.
    if(!engine.ball.owner && engine.ball.z>=6){
        static const uint8_t edge[] PROGMEM={0x10,0x38,0x7c,0xfe,0x7c,0x38,0x10};
        static const uint8_t ink[] PROGMEM={0x20,0x50,0x88,0x50,0x20};
        int16_t lx,ly;engine.ball.landingPoint(lx,ly);
        lx-=engine.camera.x;ly-=engine.camera.y;
        drawBitmap(lx-3,ly-3,edge,7,7,0);drawBitmap(lx-2,ly-2,ink,5,5,1);
    }
    drawPassTargets();
    drawBall();
    drawPlayerIndicators();
#else
    if (engine.match.shouldAllowKicking()) {
        drawOffScreenArrow(&engine.teams[WHITE_TEAM]);
        drawOffScreenArrow(&engine.teams[BLACK_TEAM]);
    }
#endif

	if (Platform.readInputDown() & Input_Btn_A)
	{
		//showLargeMessage(PSTR("GOAL!"));
	}

	if (largeMessageCounter > 0)
	{
		int largeMessageHeight = 18;
		int transitionSize = largeMessageHeight / 2;
		bool showText = false;

		if (largeMessageCounter < transitionSize)
		{
			fillRect(0, DISPLAYHEIGHT / 2 - largeMessageCounter, DISPLAYWIDTH, largeMessageCounter * 2, 0);
			showText = largeMessageCounter >= transitionSize - 2;
		}
		else if (largeMessageCounter > 60 - transitionSize)
		{
			int y = (60 - largeMessageCounter);
			fillRect(0, DISPLAYHEIGHT / 2 - y, DISPLAYWIDTH, y * 2, 0);
			showText = y >= transitionSize - 2;
		}
		else
		{
			fillRect(0, DISPLAYHEIGHT / 2 - largeMessageHeight / 2, DISPLAYWIDTH, largeMessageHeight, 0);
			showText = true;
		}

		if (showText)
		{
			if (largeMessage)
			{
				drawText(largeFont, largeMessage, largeMessageX, DISPLAYHEIGHT / 2 - 7, 1);
			}
			else
			{
				drawText(largeFont, engine.match.scoreText, largeMessageX, DISPLAYHEIGHT / 2 - 7, 1, true);
			}
		}

		largeMessageCounter--;
	}

#ifdef UZEBOX
    drawHudText(engine.match.scoreText,0);
    hudTiles[9]=35;hudTiles[10]=40+engine.match.matchHalf; // W and its attack arrow
    hudTiles[17]=30;hudTiles[18]=41-engine.match.matchHalf; // R and its attack arrow
    if (Platform.mode == UzeboxPlatform::OnlineFour || Platform.mode == UzeboxPlatform::LinkHost || Platform.mode == UzeboxPlatform::LinkJoin) {
        char seat[3]={'P',(char)('1'+Platform.localSeat),0};drawHudText(seat,13);
    }
    static const uint8_t restartTags[] PROGMEM={15,23,32,21,19,23}; // CK, TI, GK
    uint8_t restart=(engine.match.state==Match::Queued?engine.match.queuedState:engine.match.state)-Match::Corner;
    if(restart<3){
        hudTiles[20]=pgm_read_byte(restartTags+restart*2);
        hudTiles[21]=pgm_read_byte(restartTags+restart*2+1);
    }
    if(engine.match.state==Match::Scored){
        if(engine.ball.lastOwner && !engine.match.electedKicker){hudTiles[20]=27;hudTiles[21]=19;} // OG
        uint8_t votes=engine.readyMask,count=0;
        while(votes){count+=votes&1;votes>>=1;}
        hudTiles[5]=14;hudTiles[6]=3+count;hudTiles[7]=2;hudTiles[8]=3+engine.sessionPlayers; // Bn:N
    }
    const char* timer=engine.match.getMatchTimeString();
    drawHudText(timer,28-strlen(timer));
#else
	fillRect(0, 0, (strlen(engine.match.scoreText) + 1) * 6, 8, 0);
	drawText(smallFont, engine.match.scoreText, 3, 0, 1, true);

#ifdef UZEBOX
    if (Platform.mode == UzeboxPlatform::OnlineFour || Platform.mode == UzeboxPlatform::LinkHost || Platform.mode == UzeboxPlatform::LinkJoin) {
        char seat[3]={'P',(char)('1'+Platform.localSeat),0};
        fillRect(58,0,12,8,0);
        drawText(smallFont,seat,58,0,1,true);
    }
#endif

	char* matchTimerText = engine.match.getMatchTimeString();
	int matchTimerTextWidth = (strlen(matchTimerText) + 1) * 6;
	fillRect(DISPLAYWIDTH - matchTimerTextWidth, 0, matchTimerTextWidth, 8, 0);
	drawText(smallFont, matchTimerText, DISPLAYWIDTH - matchTimerTextWidth + 3, 0, 1, true);
#endif
#ifdef UZEBOX
    drawRadar();
#endif
}

void Renderer::showLargeMessage(const char* message)
{
	int messageLength = 0;

	const char* ptr = message;

	if (ptr)
	{
		while (1)
		{
			char c = pgm_read_byte(ptr);
			ptr++;
			if (!c)
				break;
			if (c == ' ')
				messageLength += pgm_read_byte(&largeFont.spaceWidth);
			else
				messageLength += pgm_read_byte(&largeFont.spacing);
		}
	}
	else
	{
		// Showing score
		ptr = engine.match.scoreText;
		while (*ptr++)
		{
			messageLength += pgm_read_byte(&largeFont.spacing);
		}
	}

	largeMessageX = HALF_DISPLAYWIDTH - messageLength / 2;
	largeMessage = message;
	largeMessageCounter = 60;
}

void Renderer::drawLowerGoal()
{
	int goalWidth = 52;
	int goalHeight = 32;
	int outX = 102 - engine.camera.x;
	int outY = 263 - engine.camera.y;

	if (outX >= DISPLAYWIDTH)
		return;
	if (outY >= DISPLAYHEIGHT)
		return;
	if (outX <= -goalWidth)
		return;
	if (outY <= -goalHeight)
		return;

	drawBitmap(outX, outY, lowerGoalSpriteMask, goalWidth, goalHeight, 0);
	drawBitmap(outX, outY, lowerGoalSprite, goalWidth, goalHeight, 1);
}

void Renderer::drawUpperGoal()
{
	int goalWidth = 52;
	int goalHeight = 32;
	int outX = 102 - engine.camera.x;
	int outY = 2 - engine.camera.y;

	if (outX >= DISPLAYWIDTH)
		return;
	if (outY >= DISPLAYHEIGHT)
		return;
	if (outX <= -goalWidth)
		return;
	if (outY <= -goalHeight)
		return;

	drawBitmap(outX, outY, upperGoalSpriteMask, goalWidth, goalHeight, 0);
	drawBitmap(outX, outY, upperGoalSprite, goalWidth, goalHeight, 1);
}



#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
int Renderer::getSortPosition(uint8_t drawable)
{
	switch (drawable)
	{
	default:
		return engine.people[drawable].y;
	case BALL_DRAWABLE:
		return engine.ball.y;
	case BALL_SHADOW_DRAWABLE:
		return engine.ball.y - 1;
	case LOWER_GOAL_DRAWABLE:
		return 295;
	case UPPER_GOAL_DRAWABLE:
		return 27;
	}
}

#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
void Renderer::drawBall()
{
	int outX = engine.ball.x - engine.camera.x - 4;
	int outY = engine.ball.y - engine.ball.z - engine.camera.y - 5;

	if (outX >= DISPLAYWIDTH)
		return;
	if (outY >= DISPLAYHEIGHT)
		return;
	if (outX <= -8)
		return;
	if (outY <= -8)
		return;

#ifdef UZEBOX
    if(!engine.ball.owner && estimateMagnitude(engine.ball.velocityX,engine.ball.velocityY)>=72){
        int16_t tx=outX+3-(engine.ball.velocityX>>4);
        int16_t ty=outY+3-((engine.ball.velocityY-engine.ball.velocityZ)>>4);
        fillRect(tx-1,ty-1,4,3,0);fillRect(tx,ty,2,1,1);
    }
#endif
	drawBitmap(outX, outY, ballSpriteMask, 8, 8, 0);
#ifdef UZEBOX
    uint8_t pose=(engine.ball.rollX&0xe0)>>2 | (engine.ball.rollY>>5);
    uint8_t frame=pgm_read_byte(ballFrameMap+pose);
    drawBitmap(outX,outY+1,ballSprite+frame*5,8,5,1);
#else
	drawBitmap(outX, outY, ballSprite, 8, 8, 1);
#endif
}

#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
void Renderer::drawBallShadow()
{
	int outX = engine.ball.x - engine.camera.x - 4;
	int outY = engine.ball.y - engine.camera.y - 5;

	if (outX >= DISPLAYWIDTH)
		return;
	if (outY >= DISPLAYHEIGHT)
		return;
	if (outX <= -8)
		return;
	if (outY <= -8)
		return;

	drawBitmap(outX, outY, ballSpriteMask + 8, 8, 8, 0);
}

void Renderer::drawPerson(int index)
{
	Person& person = engine.people[index];
	int outX = person.x - engine.camera.x - 8;
	int outY = person.y - engine.camera.y - 14 - person.z;

	if (outX >= DISPLAYWIDTH)
		return;
	if (outY >= DISPLAYHEIGHT)
		return;
	if (outX <= -16)
		return;
	if (outY <= -16)
		return;

#ifdef UZEBOX
    const uint8_t* crop=playerCrop+person.displayFrame*6;
    uint16_t offset=pgm_read_word(crop);
    outX+=pgm_read_byte(crop+2);outY+=pgm_read_byte(crop+3);
    uint8_t width=pgm_read_byte(crop+4),height=pgm_read_byte(crop+5);
    const uint8_t* sprite=playerSprites;
    // The message panel is opaque and spans the view. Avoid compositing the
    // rows it will cover, especially when both teams crowd the goal mouth.
    if(largeMessageCounter>0) {
        uint8_t half=largeMessageCounter<9?largeMessageCounter:
            largeMessageCounter>51?60-largeMessageCounter:9;
        if(half) {
            int16_t top=HALF_DISPLAYHEIGHT-half-outY;
            int16_t bottom=HALF_DISPLAYHEIGHT+half-outY;
            if(top<0)top=0;if(top>height)top=height;
            if(bottom<0)bottom=0;if(bottom>height)bottom=height;
            if(top)drawColourSprite(outX,outY,sprite+offset*5,width,top,person.team);
            if(bottom<height)drawColourSprite(outX,outY+bottom,sprite+(offset+bottom*((width+7)/8))*5,width,height-bottom,person.team);
            return;
        }
    }
    drawColourSprite(outX,outY,sprite+offset*5,width,height,person.team);
#else
    const uint8_t* sprite=person.team==WHITE_TEAM?whitePlayerSprite:person.team==BLACK_TEAM?blackPlayerSprite:refereeSprite;
    drawBitmap(outX,outY,playerSpriteMask+person.displayFrame*32,16,16,0);
    drawBitmap(outX,outY,sprite+person.displayFrame*32,16,16,1);
#endif

 #ifndef UZEBOX
	if (person.isSelectedPlayer() && (person.getTeam()->controllerType != Team::ComputerPlayer) && engine.match.shouldAllowKicking())
	{
		drawBitmap(outX + 5, outY - 8, selectionArrowSpriteMask, 8, 8, 0);
		drawBitmap(outX + 5, outY - 8, selectionArrowSprite, 8, 8, 1);
        if (person.getTeam()->cooperative
#ifdef UZEBOX
            || Platform.mode != UzeboxPlatform::Solo
#endif
        ) {
            char label[2]={(char)('1'+person.getTeam()->inputSlot(&person)),0};
            fillRect(outX+6,outY-15,5,8,0);
            drawText(smallFont,label,outX+6,outY-15,1,true);
        }
	}
#endif
}

// Keep one compact text path; pixel compositing still uses the fast blitters.
#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
void Renderer::drawText(const Font& font, const char* text, int16_t x, int16_t y, uint8_t colour, bool isRAMString)
{
	const uint8_t* fontData = (const uint8_t*) pgm_read_ptr(&font.fontData);
	uint8_t glyphWidth = pgm_read_byte(&font.width);
	uint8_t glyphHeight = pgm_read_byte(&font.height);
	uint8_t spaceWidth = pgm_read_byte(&font.spaceWidth);
	uint8_t spacing = pgm_read_byte(&font.spacing);
	#ifdef UZEBOX
    int pitch=((glyphWidth+7)/8)*glyphHeight;
#else
    int pitch = (glyphWidth * glyphHeight) >> 3;
#endif

	while (1)
	{
		char c;
		
		if (isRAMString)
			c = *text;
		else
			c = pgm_read_byte(text);

		if (!c)
			break;
		text++;

		if (c == ' ')
		{
			x += spaceWidth;
		}
		else
		{
			int index = 0;

			if (c == '!')
				index = 0;
			else if (c == '-')
				index = 1;
			else if (c == ':')
				index = 2;
			else if (c >= '0' && c <= '9')
				index = 3 + (c - '0');
			else if (c >= 'A' && c <= 'Z')
				index = 13 + (c - 'A');

#ifdef UZEBOX
            if(glyphWidth==15)index=pgm_read_byte(largeFontMap+index);
#endif
			const uint8_t* data = fontData + (pitch * index);
			drawBitmap(x, y, data, glyphWidth, glyphHeight, colour);
			x += spacing;
		}
	}
}

void Renderer::drawOffScreenArrow(Team* team)
{
	if (team->controllerType != Team::ComputerPlayer && team->selectedPlayer && !team->selectedPlayer->isOnScreen())
	{
		int offset = 0;
		int outX = team->selectedPlayer->x - engine.camera.x - 4;
		int outY = team->selectedPlayer->y - engine.camera.y - 10;

		if (outX < 0)
		{
			outX = 0;
			offset = 8 * 4;
		}
		if (outX > DISPLAYWIDTH - 8)
		{
			outX = DISPLAYWIDTH - 8;
			offset = 8 * 2;
		}
		if (outY < 0)
		{
			outY = 0;
			offset = 8 * 1;
		}
		if (outY > DISPLAYHEIGHT - 8)
		{
			outY = DISPLAYHEIGHT - 8;
			offset = 8 * 3;
		}

		drawBitmap(outX, outY, selectionArrowSpriteMask + offset, 8, 8, 0);
		drawBitmap(outX, outY, selectionArrowSprite + offset, 8, 8, 1);
	}
}

#ifdef UZEBOX
// Indicators are a final pass, so neighbouring sprites cannot cover a badge.
// Each canonical seat owns a lane on each edge; four offscreen players remain
// distinguishable even when they are all beyond the same corner.
__attribute__((optimize("Os"),noinline,noclone))
void Renderer::drawPlayerIndicators()
{
    for(uint8_t t=0;t<2;t++) {
        Team& team=engine.teams[t];
        if(team.controllerType==Team::ComputerPlayer)continue;
        for(uint8_t teammate=0;teammate<(team.cooperative?2:1);teammate++) {
            Person* person=teammate?team.secondSelectedPlayer:team.selectedPlayer;
            if(!person)continue;
            Person* owner=engine.ball.owner;
            if(owner && owner!=person && owner->team==t && owner->isSelectedPlayer() && (Platform.readInput(team.inputSlot(owner))&Input_Btn_L))continue;
            uint8_t slot=team.inputSlot(person);
            int16_t x=person->x-engine.camera.x;
            int16_t y=person->y-engine.camera.y-person->z;
            bool offscreen=x<0 || x>=DISPLAYWIDTH || y<0 || y>=DISPLAYHEIGHT;
            bool local=Platform.mode==UzeboxPlatform::OnlineFour || Platform.mode==UzeboxPlatform::LinkHost || Platform.mode==UzeboxPlatform::LinkJoin;
            local=local && slot==Platform.localSeat;
            char label[2]={(char)('1'+slot),0};
            if(offscreen) {
                uint8_t arrow;
                if(y<0) { x=4+slot*28;y=0;arrow=1; }
                else if(y>=DISPLAYHEIGHT) { x=4+slot*22;y=DISPLAYHEIGHT-10;arrow=3; }
                else if(x<0) { x=0;y=12+slot*9;arrow=4; }
                else { x=DISPLAYWIDTH-14;y=12+slot*9;arrow=2; }
                fillRect(x,y,14,9,0);
                drawBitmap(x+6,y,selectionArrowSprite+arrow*8,8,8,1);
                drawText(smallFont,label,x+1,y,1,true);
                if(local)fillRect(x,y+8,6,1,1);
            } else {
                x-=3;y-=28;
                if(x<0)x=0;if(x>DISPLAYWIDTH-7)x=DISPLAYWIDTH-7;
                if(y<0)y=0;
                fillRect(x,y,7,9,local?1:0);
                drawText(smallFont,label,x+1,y,local?0:1,true);
                drawBitmap(x-1,y+8,selectionArrowSprite,8,8,1);
            }
            uint16_t queued=queuedActions[slot];
            if(queued && ((queued>>7)&15)==person->index)
                fillRect(x+1,y+7,5,1,local?0:1);
        }
    }
}

// Exact floor(position/12) for the clamped 0..319 pitch coordinates. The
// 16-bit product fits and avoids a division helper for every radar marker.
static inline uint8_t radarPosition(uint16_t position) {
    uint16_t scaled=position*171u;
    return scaled>>11;
}

static void radarPixel(uint8_t x,uint8_t y,uint8_t colour) {
    uint8_t*dest=radarPixels+y*6+(x/8)*2,bit=128u>>(x&7);
    if(colour&1)dest[0]|=bit;else dest[0]&=~bit;
    if(colour&2)dest[1]|=bit;else dest[1]&=~bit;
}
static void radarRect(uint8_t x,uint8_t y,uint8_t w,uint8_t h,uint8_t colour) {
    for(uint8_t r=0;r<h;r++)for(uint8_t c=0;c<w;c++)radarPixel(x+c,y+r,colour);
}
__attribute__((optimize("Os"),noinline,noclone))
void Renderer::drawRadar()
{
    // Constant pitch markings avoid rebuilding the same border every tick.
    static const uint8_t base[186] PROGMEM={
        0,255,0,255,0,255,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,164,0,146,0,73,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,128,0,0,0,1,
        0,255,0,255,0,255,
        0,0,0,0,0,0,
    };
    memcpy_P(radarPixels,base,sizeof base);
    for(uint8_t i=0;i<PLAYERS_PER_TEAM*2;i++) {
        Person& person=engine.people[i];
        int16_t px=person.x,py=person.y;
        if(px<0)px=0;if(px>255)px=255;
        if(py<0)py=0;if(py>319)py=319;
        uint8_t dx=1+radarPosition(px),dy=1+radarPosition(py);
        if(person.team==WHITE_TEAM)radarRect(dx,dy,2,2,2);
        else radarPixel(dx,dy,3);
        if(person.isSelectedPlayer() && ((uint16_t)engine.frameCount&8)) {
            radarPixel(dx-1,dy,2);radarPixel(dx,dy-1,2);radarPixel(dx+1,dy+1,2);
        }
    }
    int16_t bx=engine.ball.x,by=engine.ball.y;
    if(bx<0)bx=0;if(bx>255)bx=255;if(by<0)by=0;if(by>319)by=319;
    uint8_t dx=1+radarPosition(bx),dy=1+radarPosition(by);
    radarRect(dx-1,dy-1,3,3,0);
    radarRect(dx-1,dy,3,1,2);radarRect(dx,dy-1,1,3,2);
    radarMode=Platform.radarBlend?2:1;
}
#endif

#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
void Renderer::drawPassTargets()
{
    Person* owner=engine.ball.owner;
    if(!owner)return;
    int16_t feetX=owner->x-engine.camera.x,feetY=owner->y-engine.camera.y-owner->z;
    fillRect(feetX-3,feetY+1,7,3,0);fillRect(feetX-2,feetY+2,5,1,1);
    if(!owner->isSelectedPlayer() || !engine.match.shouldAllowKicking())return;
    uint8_t slot=owner->getTeam()->inputSlot(owner);
    uint16_t input=Platform.readInput(slot);
    uint8_t direction=pgm_read_byte(inputToDirection+(input&15));
    if(direction==NoDirection)direction=owner->direction;
    if(engine.match.state!=Match::Playing && !(input&Input_Btn_L)){
        int8_t dx,dy;Person::getDirectionOffset(direction,dx,dy);
        for(uint8_t n=7;n<14;n+=3)
            fillRect(engine.ball.x-engine.camera.x+dx*n,engine.ball.y-engine.camera.y+dy*n,2,2,1);
    }
    if(input&Input_Btn_L) {
        for(uint8_t icon=0;icon<4;icon++) {
            Person* target=owner->iconTarget(icon);
            if(!target)continue;
            int16_t x=target->x-engine.camera.x-3;
            int16_t y=target->y-engine.camera.y-target->z-22;
            if(y<0){x=4+icon*28;y=0;}
            else if(y>DISPLAYHEIGHT-10){x=4+icon*22;y=DISPLAYHEIGHT-10;}
            else if(x<0){x=0;y=12+icon*9;}
            else if(x>DISPLAYWIDTH-7){x=DISPLAYWIDTH-7;y=12+icon*9;}
            const char labels[]="ABXY";
            char label[2]={labels[icon],0};
            fillRect(x,y,7,9,1);drawText(smallFont,label,x+1,y,0,true);
        }
    } else if(engine.settings.flags&Engine::AimAssist) {
        Person* target=owner->passTarget(direction);
        if(target && target->isOnScreen()) {
            int16_t x=target->x-engine.camera.x,y=target->y-engine.camera.y;
            fillRect(x-3,y+1,7,1,1);fillRect(x-3,y-1,1,3,1);fillRect(x+3,y-1,1,3,1);
        }
    }
    if(owner->shotCharge) {
        int16_t x=owner->x-engine.camera.x-8,y=owner->y-engine.camera.y+3;
        fillRect(x,y,17,3,0);
        if(owner->shotCharge<30 || !(engine.frameCount&4))fillRect(x,y,owner->shotCharge/2+1,2,1);
    }
}
#endif
