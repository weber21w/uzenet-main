#include "render.h"
#include "swos.h"
#include "framebuffer.h"
#ifdef UZESWOS_HOST
#include "pitch_assets.h"
#else
#include "teamdb.h"
#endif
#include "player_sprites.h"
#include "goalkeeper_sprites.h"
#include "hud.h"
#ifndef UZESWOS_HOST
#include <avr/pgmspace.h>
#define RD8(p) pgm_read_byte(p)
#define RD16(p) pgm_read_word(p)
#else
#define RD8(p) (*(const u8 *)(p))
#define RD16(p) (*(const u16 *)(p))
#endif
#if !defined(UZESWOS_HOST) && UZESWOS_ASSET_STAGE == 1
extern void dbgEepromMark(u8 code);
#define RENDER_MARK(v) dbgEepromMark((u8)(v))
#else
#define RENDER_MARK(v) ((void)0)
#endif

#define C_BLACK 0u
#define C_WHITE 11u
#define C_BLUE 12u
#define C_RED 13u
#define C_YELLOW 14u
#define C_SKIN 15u
#define C_KEEPER2 9u
#define FIELD_T 64
#define FIELD_B 384
#define GOAL_L 151
#define GOAL_R 184
#define GOAL_DEPTH 10

static s16 renderCoord(s16 v){return (s16)(((s16)(v*3)+2)>>2);}

/* Host regression renders from the source map/metatiles. AVR Pass 23G uses a
 * pre-rendered packed pitch in SPI RAM, eliminating the 6180-byte pitch asset
 * bank from flash and replacing per-pixel metatile decoding with 64 row reads. */
#ifdef UZESWOS_HOST
static void drawPitchRows(u8 firstRow,u8 rowCount){
    u16 camx=(u16)swosMatch.cameraX,camy=(u16)swosMatch.cameraY;u8 last=(u8)(firstRow+rowCount);if(last>FB_HEIGHT)last=FB_HEIGHT;
    for(u8 sy0=firstRow;sy0<last;sy0++){
        u16 wy=(u16)(camy+sy0);
        u8 tileRow=(u8)(wy/6u),localY=(u8)(wy-(u16)tileRow*6u);
        u8 tileCol=(u8)(camx/6u),localX=(u8)(camx-(u16)tileCol*6u);
        const u8 *mapRow=&swosPitchMap[(u16)tileRow*SWOS_PITCH_COLS];
        u8 id=RD8(&mapRow[tileCol]);u8 *dst=&displayBuffer[(u16)sy0*FB_STRIDE];
        for(u8 pair=0;pair<FB_STRIDE;pair++){
            const u8 *row=&swosPitchTiles[(u16)id*SWOS_PITCH_TILE_BYTES+(u16)localY*3u];
            u8 b=RD8(&row[localX>>1]);u8 hi=(localX&1u)?(u8)(b&15u):(u8)(b>>4);
            localX++;if(localX==6u){localX=0;tileCol++;id=RD8(&mapRow[tileCol]);}
            row=&swosPitchTiles[(u16)id*SWOS_PITCH_TILE_BYTES+(u16)localY*3u];b=RD8(&row[localX>>1]);
            *dst++=(u8)((hi<<4)|((localX&1u)?(b&15u):(b>>4)));
            localX++;if(localX==6u&&pair+1u<FB_STRIDE){localX=0;tileCol++;id=RD8(&mapRow[tileCol]);}
        }
    }
}
#else
static void drawPitchRows(u8 firstRow,u8 rowCount){
#if UZESWOS_ASSET_STAGE == 1
    /* Pass 24K diagnostic safety: Stage 1 must never touch foreground SPI,
     * even if a corrupted TeamDb ready flag becomes nonzero. */
    u8 last=(u8)(firstRow+rowCount);if(last>FB_HEIGHT)last=FB_HEIGHT;
    for(u8 y=firstRow;y<last;y++)for(u8 x=0;x<FB_STRIDE;x++)displayBuffer[(u16)y*FB_STRIDE+x]=0x44u;
#else
    if(!TeamDb_DrawPitchRows((u16)swosMatch.cameraX,(u16)swosMatch.cameraY,firstRow,rowCount)){
        u8 last=(u8)(firstRow+rowCount);if(last>FB_HEIGHT)last=FB_HEIGHT;
        for(u8 y=firstRow;y<last;y++)for(u8 x=0;x<FB_STRIDE;x++)displayBuffer[(u16)y*FB_STRIDE+x]=0x44u;
    }
#endif
}
#endif

static s16 sx(s16 wx){return (s16)(renderCoord(wx)-swosMatch.cameraX);}
static s16 sy(s16 wy){return (s16)(renderCoord(wy)-swosMatch.cameraY);}

static u8 playerFrame(const SwosPlayer *p){
    u8 dir=(u8)(p->dir&7u);
    if(swosMatch.restartType==SWOS_RESTART_THROW &&
       swosMatch.restartPlayer<SWOS_PLAYER_COUNT && p==&swosMatch.players[swosMatch.restartPlayer]){
        if(swosMatch.restartTimer<4u)return RD8(&swosPlayerThrowReadyFrame[dir]);
        if(swosMatch.restartTimer<8u)return RD8(&swosPlayerThrowWindupFrame[dir]);
        return RD8(&swosPlayerThrowReadyFrame[dir]);
    }
    if(p->phase&SWOS_PHASE_HEADER){
        u8 type=(u8)(p->phase&SWOS_AIR_TYPE_MASK),step;
        if(type==SWOS_AIR_VOLLEY){
            /* No dedicated volley bank is kept in flash yet: the extended-leg
             * tackle silhouette reads much more clearly as an airborne kick
             * than a standing sprite, while costing zero additional graphics. */
            if(p->timer>=4u)return RD8(&swosPlayerStandingFrame[dir]);
            return RD8(&swosPlayerTackleFrame[dir]);
        }
        if(type==SWOS_AIR_FLYING&&p->timer<=2u)return RD8(&swosPlayerTackledFrame[dir]);
        if(type==SWOS_AIR_STATIC)step=(p->timer>=4u)?0u:((p->timer>=2u)?1u:2u);
        else step=(p->timer>=6u)?0u:((p->timer>=3u)?1u:2u);
        return RD8(&swosPlayerHeaderFrame[dir][step]);
    }
    if(p->phase&SWOS_PHASE_DOWN){
        if(p->flags&SWOS_PLAYER_INJURED){
            u8 left=(u8)(dir>=SWOS_DIR_DOWN_LEFT && dir<=SWOS_DIR_UP_LEFT);
            return RD8(&swosPlayerInjuredFrame[(u8)((left?2u:0u)+(p->phase&1u))]);
        }
        return RD8(&swosPlayerTackledFrame[dir]);
    }
    if(p->state==SWOS_PSTATE_THROW)return RD8(&swosPlayerThrowReleaseFrame[dir]);
    if(p->state==SWOS_PSTATE_TACKLE)return RD8(&swosPlayerTackleFrame[dir]);
    if(p->vx||p->vy)return RD8(&swosPlayerRunningFrame[dir][(p->phase>>1)&3u]);
    return RD8(&swosPlayerStandingFrame[dir]);
}

static u8 playerColor(const SwosPlayer *p,u8 symbol){
    u8 team=(p->flags&SWOS_TEAM_BIT)?1u:0u,role=(u8)(p->flags&SWOS_ROLE_MASK);
    if(symbol==SWOS_PLAYER_SPRITE_BLACK||symbol==SWOS_PLAYER_SPRITE_HAIR)return C_BLACK;
    if(symbol==SWOS_PLAYER_SPRITE_SKIN)return C_SKIN;
    if(symbol==SWOS_PLAYER_SPRITE_SHIRT){if(role==0u)return team?C_KEEPER2:C_YELLOW;return team?C_RED:C_BLUE;}
    if(symbol==SWOS_PLAYER_SPRITE_SHORTS)return role==0u?C_BLACK:(team?C_BLACK:C_WHITE);
    if(symbol==SWOS_PLAYER_SPRITE_SOCKS)return team?C_RED:C_WHITE;
    if(symbol==7u)return C_WHITE;
    return C_BLACK;
}

#ifndef UZESWOS_HOST
static void drawPackedSprite(const SwosPlayer *p,const u8 *rec){
    u8 w=rec[0],h=rec[1],bpr=rec[2];s8 cx=(s8)rec[3],cy=(s8)rec[4];
    const u8 *pixels=rec+5;s16 left=(s16)(sx(p->x)-cx),top=(s16)(sy(p->y)-cy);
    if(left>=(s16)FB_WIDTH||top>=(s16)FB_HEIGHT||left+(s16)w<=0||top+(s16)h<=0)return;
    for(u8 yy=0;yy<h;yy++){
        s16 py=(s16)(top+yy);const u8 *row=pixels+(u16)yy*bpr;
        if(py<0||py>=FB_HEIGHT)continue;
        for(u8 xx=0;xx<w;xx++){
            s16 px=(s16)(left+xx);u8 packed,symbol;
            if(px<0||px>=FB_WIDTH)continue;
            packed=row[xx>>1];symbol=(xx&1u)?(u8)(packed&15u):(u8)(packed>>4);
            if(symbol)FB_Pixel(px,py,playerColor(p,symbol));
        }
    }
}
#endif

static void drawNativePlayerSprite(const SwosPlayer *p,u8 frame){
#ifdef UZESWOS_HOST
    u16 off=RD16(&swosPlayerFrameOffset[frame]);
    u8 w=RD8(&swosPlayerFrameWidth[frame]),h=RD8(&swosPlayerFrameHeight[frame]);
    u8 bpr=RD8(&swosPlayerFrameBpr[frame]);
    s8 cx=(s8)RD8((const u8 *)&swosPlayerFrameCenterX[frame]);
    s8 cy=(s8)RD8((const u8 *)&swosPlayerFrameCenterY[frame]);
    s16 left=(s16)(sx(p->x)-cx),top=(s16)(sy(p->y)-cy);
    if(left>=(s16)FB_WIDTH||top>=(s16)FB_HEIGHT||left+(s16)w<=0||top+(s16)h<=0)return;
    for(u8 yy=0;yy<h;yy++){
        s16 py=(s16)(top+yy);const u8 *row=&swosPlayerSpriteData[off+(u16)yy*bpr];
        if(py<0||py>=FB_HEIGHT)continue;
        for(u8 xx=0;xx<w;xx++){
            s16 px=(s16)(left+xx);u8 packed,symbol;
            if(px<0||px>=FB_WIDTH)continue;
            packed=RD8(&row[xx>>1]);symbol=(xx&1u)?(u8)(packed&15u):(u8)(packed>>4);
            if(symbol)FB_Pixel(px,py,playerColor(p,symbol));
        }
    }
#else
#if UZESWOS_ASSET_STAGE == 1
    /* No TeamDb/SPI access in the diagnostic control. Draw a recognizable
     * three-pixel player marker directly into the framebuffer instead. */
    (void)frame;
    {s16 x=sx(p->x),y=sy(p->y);FB_Pixel(x,(s16)(y-2),C_SKIN);FB_Pixel(x,(s16)(y-1),playerColor(p,SWOS_PLAYER_SPRITE_SHIRT));FB_Pixel(x,y,C_BLACK);}
#else
    u8 *rec=HUD_Scratch();if(TeamDb_ReadPlayerSpriteFrame(frame,rec))drawPackedSprite(p,rec);
#endif
#endif
}

static u8 goalkeeperFrame(const SwosPlayer *p){
    u8 team=(p->flags&SWOS_TEAM_BIT)?1u:0u,action=swosMatch.keeperAction[team],t=swosMatch.keeperTimer[team];
    if(action==1u){
        if(t>=5u)return (p->vx<0)?30u:44u;
        if(t>=3u)return (p->vx<0)?31u:45u;
        return (p->vx<0)?32u:46u;
    }
    if(action==2u){
        if(t>=5u)return (p->vx<0)?28u:42u;
        if(t>=3u)return (p->vx<0)?29u:43u;
        return (p->vx<0)?30u:44u;
    }
    if(action==3u){
        if(t>5u)return 54u;
        if(t>2u)return 55u;
    }
    if(action==5u){
        if(t>4u)return 56u;
        if(t>1u)return 57u;
    }
    return (u8)(((p->dir&7u)*3u)+((p->vx||p->vy)?((p->phase>>1)%3u):0u));
}

static void drawGoalkeeperSprite(const SwosPlayer *p,u8 frame){
#ifdef UZESWOS_HOST
    u16 off=RD16(&swosGoalkeeperFrameOffset[frame]);
    u8 w=RD8(&swosGoalkeeperFrameWidth[frame]),h=RD8(&swosGoalkeeperFrameHeight[frame]);
    u8 bpr=RD8(&swosGoalkeeperFrameBpr[frame]);
    s8 cx=(s8)RD8((const u8 *)&swosGoalkeeperFrameCenterX[frame]);
    s8 cy=(s8)RD8((const u8 *)&swosGoalkeeperFrameCenterY[frame]);
    s16 left=(s16)(sx(p->x)-cx),top=(s16)(sy(p->y)-cy);
    if(left>=(s16)FB_WIDTH||top>=(s16)FB_HEIGHT||left+(s16)w<=0||top+(s16)h<=0)return;
    for(u8 yy=0;yy<h;yy++){
        s16 py=(s16)(top+yy);const u8 *row=&swosGoalkeeperSpriteData[off+(u16)yy*bpr];
        if(py<0||py>=FB_HEIGHT)continue;
        for(u8 xx=0;xx<w;xx++){
            s16 px=(s16)(left+xx);u8 packed,symbol;
            if(px<0||px>=FB_WIDTH)continue;
            packed=RD8(&row[xx>>1]);symbol=(xx&1u)?(u8)(packed&15u):(u8)(packed>>4);
            if(symbol)FB_Pixel(px,py,playerColor(p,symbol));
        }
    }
#else
#if UZESWOS_ASSET_STAGE == 1
    (void)frame;
    {s16 x=sx(p->x),y=sy(p->y);FB_Pixel(x,(s16)(y-2),C_SKIN);FB_Pixel(x,(s16)(y-1),C_YELLOW);FB_Pixel(x,y,C_BLACK);}
#else
    u8 *rec=HUD_Scratch();if(TeamDb_ReadGoalkeeperSpriteFrame(frame,rec))drawPackedSprite(p,rec);
#endif
#endif
}

static void drawPlayer(u8 i){
    const SwosPlayer *p=&swosMatch.players[i];s16 x=sx(p->x),y=sy(p->y);
    if(p->flags&SWOS_PLAYER_SENTOFF)return;
    if(x<-10||x>FB_WIDTH+10||y<-12||y>FB_HEIGHT+6)return;
    if((p->flags&SWOS_ROLE_MASK)==0u)drawGoalkeeperSprite(p,goalkeeperFrame(p));
    else drawNativePlayerSprite(p,playerFrame(p));
    if(i==swosMatch.controlled){FB_Pixel(x,(s16)(y-5),C_YELLOW);FB_HLine((s16)(x-1),(s16)(y-4),3,C_YELLOW);}
}

static void drawPlayersSorted(void){
    u8 order[SWOS_PLAYER_COUNT];
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++)order[i]=i;
    for(u8 i=1;i<SWOS_PLAYER_COUNT;i++){
        u8 v=order[i],j=i;
        while(j&&swosMatch.players[order[j-1]].y>swosMatch.players[v].y){order[j]=order[j-1];j--;}
        order[j]=v;
    }
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++)drawPlayer(order[i]);
}

static void drawReferee(void){
    s16 x,y;if(swosMatch.refereeState==SWOS_REF_OFF)return;
    x=sx(swosMatch.refereeX);y=sy(swosMatch.refereeY);if(x<-4||x>FB_WIDTH+4||y<-7||y>FB_HEIGHT+4)return;
    FB_Pixel(x,(s16)(y-5),C_SKIN);FB_HLine((s16)(x-1),(s16)(y-4),3,C_BLACK);
    FB_HLine((s16)(x-1),(s16)(y-3),3,C_BLACK);FB_Pixel(x,(s16)(y-2),C_BLACK);
    FB_Pixel((s16)(x-1),(s16)(y-1),C_BLACK);FB_Pixel((s16)(x+1),(s16)(y-1),C_BLACK);
}

static void drawInjuries(void){
    for(u8 i=0;i<SWOS_PLAYER_COUNT;i++){const SwosPlayer *p=&swosMatch.players[i];s16 x,y;
        if(!(p->flags&SWOS_PLAYER_INJURED)||(p->flags&SWOS_PLAYER_SENTOFF)||swosMatch.cardType!=SWOS_CARD_NONE)continue;
        x=sx(p->x);y=(s16)(sy(p->y)-8);FB_HLine((s16)(x-1),y,3,C_RED);FB_Pixel(x,(s16)(y-1),C_RED);FB_Pixel(x,(s16)(y+1),C_RED);
    }
}

static void drawCardIndicator(void){
    s16 x,y;u8 c;if(swosMatch.cardType==SWOS_CARD_NONE||swosMatch.cardPlayer>=SWOS_PLAYER_COUNT||swosMatch.refereeState!=SWOS_REF_BOOKING)return;
    c=(swosMatch.cardType==SWOS_CARD_YELLOW)?C_YELLOW:C_RED;
    x=sx(swosMatch.refereeX);y=(s16)(sy(swosMatch.refereeY)-10);
    FB_FillRect((s16)(x-1),y,3,4,c);
}

static void drawGoalBack(u8 bottom){
    s16 x0=sx(GOAL_L),x1=sx(GOAL_R);
    s16 lineY=sy(bottom?FIELD_B:FIELD_T);
    s16 backY=sy(bottom?(FIELD_B+GOAL_DEPTH):(FIELD_T-GOAL_DEPTH));
    s16 lo=x0<x1?x0:x1,hi=x0<x1?x1:x0;
    if(swosMatch.goalNetTimer && (swosMatch.goalNetEnd&SWOS_GOAL_END_MASK)==bottom){
        /* During the longer Pass-14 goal sequence only the opening part is a
         * physical net wobble; the rest is celebration/restart staging. */
        u8 wobbleActive=(u8)(!(swosMatch.goalNetEnd&SWOS_GOAL_SEQUENCE_FLAG)||swosMatch.goalNetTimer>(u8)(SWOS_GOAL_SEQUENCE_TICKS-SWOS_GOAL_NET_WOBBLE_TICKS));
        if(wobbleActive){s16 wobble=(swosMatch.goalNetTimer&2u)?1:-1;backY=(s16)(backY+wobble);}
    }
    if(hi<0||lo>=FB_WIDTH)return;
    FB_HLine(lo,backY,(s16)(hi-lo+1),C_WHITE);
    FB_Line(x0,lineY,x0,backY,C_WHITE);FB_Line(x1,lineY,x1,backY,C_WHITE);
    /* Sparse checker net stays behind players/ball; only the frame is redrawn
     * in front later. */
    for(s16 x=(s16)(lo+3);x<hi;x=(s16)(x+4)){
        s16 mid=(s16)((lineY+backY)/2);FB_Pixel(x,mid,C_WHITE);
        if(((x-lo)&4)==0)FB_Pixel(x,(s16)((mid+backY)/2),C_WHITE);
    }
}

static void drawGoalFront(u8 bottom){
    s16 x0=sx(GOAL_L),x1=sx(GOAL_R),y=sy(bottom?FIELD_B:FIELD_T);
    FB_Pixel(x0,y,C_WHITE);FB_Pixel(x1,y,C_WHITE);
    /* Bright front posts stay in front of players just like the original goal
     * frame while the netting remains a background layer. */
    FB_Pixel(x0,(s16)(y+(bottom?-1:1)),C_WHITE);
    FB_Pixel(x1,(s16)(y+(bottom?-1:1)),C_WHITE);
}

static void drawBall(void){
    s16 x=sx(swosMatch.ball.x),y=(s16)(sy(swosMatch.ball.y)-(swosMatch.ball.z>>1));
    if(x<-2||x>=FB_WIDTH+2||y<-2||y>=FB_HEIGHT+2)return;
    FB_Pixel((s16)(x+1),(s16)(y+1),C_BLACK);FB_Pixel(x,y,C_WHITE);FB_Pixel((s16)(x+1),y,C_WHITE);FB_Pixel(x,(s16)(y+1),C_WHITE);
}

void SWOS_DrawBackgroundRows(u8 firstRow,u8 rowCount){drawPitchRows(firstRow,rowCount);}
void SWOS_DrawForeground(void){
    RENDER_MARK(0xe2u);drawGoalBack(0u);
    RENDER_MARK(0xe3u);drawGoalBack(1u);
    RENDER_MARK(0xe4u);drawPlayersSorted();
    RENDER_MARK(0xe5u);drawInjuries();
    RENDER_MARK(0xe6u);drawReferee();
    RENDER_MARK(0xe7u);drawCardIndicator();
    RENDER_MARK(0xe8u);drawBall();
    RENDER_MARK(0xe9u);drawGoalFront(0u);
    RENDER_MARK(0xeau);drawGoalFront(1u);
    RENDER_MARK(0xebu);HUD_Status(swosMatch.score[0],swosMatch.score[1],swosMatch.seconds,swosMatch.paused,swosMatch.restartType,swosMatch.restartTeam,swosMatch.cardType,swosMatch.cardPlayer,swosMatch.matchPhase,swosMatch.pendingSubPlayer);
    RENDER_MARK(0xecu);
}
void SWOS_Draw(void){
    RENDER_MARK(0xe0u);
    SWOS_DrawBackgroundRows(0u,FB_HEIGHT);
    RENDER_MARK(0xe1u);
    SWOS_DrawForeground();
    RENDER_MARK(0xedu);
}
