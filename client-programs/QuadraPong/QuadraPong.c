#include "QuadraPong.h"
#include "Sound.h"
#include "data/graphics.inc"
#include <spiram.h>
#include <mmc.h>
extern u8 ram_tiles[];
static u16 GameRandom(void){
    random_state=random_state*1664525UL+1013904223UL;
    return (u16)(random_state>>16);
}
static u8 AabbOverlapPx(s16 ax,s16 ay,u8 aw,u8 ah,s16 bx,s16 by,u8 bw,u8 bh){
    return ax<bx+bw && ax+aw>bx && ay<by+bh && ay+ah>by;
}
static inline s16 AbsS16(s16 v){
	return (v < 0) ? (s16)(-v) : v;
}

static inline s16 ClampS16(s16 v, s16 lo, s16 hi){
	if(v < lo) return lo;
	if(v > hi) return hi;
	return v;
}

static inline s16 RandJitterPx(void){
	//returns [-AI_AIM_JITTER_PX .. +AI_AIM_JITTER_PX]
	u8 r = (u8)(GameRandom() % (AI_AIM_JITTER_PX*2 + 1));
	return (s16)r - (s16)AI_AIM_JITTER_PX;
}


/*
	Pick the most dangerous ball for player p.
	Returns index, or 0xFF if none.
	Danger = smallest time to cross that player's scoring boundary, only if moving toward that side.
	Time computed in frames using coarse integer px/frame velocity (cheap).
*/
static u8 AiPickThreatBall(u8 p){
	u8 best = 0xff;
	u16 best_t = 0xffff;

	for(u8 i=0; i<MAX_BALLS; i++){
		if(balls[i].timer != 1)
			continue;

		s16 x = (s16)(balls[i].x >> 8);
		s16 y = (s16)(balls[i].y >> 8);
		s16 vx = balls[i].vx;
		s16 vy = balls[i].vy;

		//px/frame approx (can be 0 at low speeds; treat as not threatening)
		s16 vxp = (s16)(vx >> 8);
		s16 vyp = (s16)(vy >> 8);

		u16 t = 0xffff;

		if(p == 0){
			//P1 scores when x <= 0, threat if moving left
			if(vxp >= 0) continue;
			t = (u16)((x - 0) / (u16)(-vxp));
		}else if(p == 1){
			//P2 scores when x >= SCORE_X_RIGHT, threat if moving right
			if(vxp <= 0) continue;
			t = (u16)((SCORE_X_RIGHT - x) / (u16)(vxp));
		}else if(p == 2){
			//P3 scores when y <= 0, threat if moving up
			if(vyp >= 0) continue;
			t = (u16)((y - 0) / (u16)(-vyp));
		}else{
			//P4 scores when y >= SCORE_Y_BOTTOM, threat if moving down
			if(vyp <= 0) continue;
			t = (u16)((SCORE_Y_BOTTOM - y) / (u16)(vyp));
		}

		if(t < best_t){
			best_t = t;
			best = i;
		}
	}

	return best;
}

u16 CpuGetPad(u8 p){
    if(players[p].type==TYPE_DISABLED)return 0;
    ai_t *a=&ai[p];
    s16 position=(p<2?players[p].y:players[p].x)>>8;
    if(a->hold){a->hold--;if(a->react)a->react--;return 0;}
    if(a->react)a->react--;
    else{
        a->react=AI_REACT_MIN_FRAMES+GameRandom()%AI_REACT_RAND_FRAMES;
        u8 b=AiPickThreatBall(p);
        if(b==255){a->ball=0;a->target=position;}
        else{
            /* Keep one aiming error through an approach, even if another
             * incoming ball takes priority. Re-rolling it causes dithering. */
            u8 first=!a->ball;
            if(first)a->aim=RandJitterPx();
            a->ball=b+1;
            s16 target=((p<2?balls[b].y:balls[b].x)>>8)+BALL_W/2-PADDLE_LENGTH/2+a->aim;
            target=ClampS16(target,p<2?P12_MIN_Y:P34_MIN_X,p<2?P12_MAX_Y:P34_MAX_X);
            if(first || AbsS16(target-a->target)>=AI_RETARGET_PX)a->target=target;
        }
    }
    s16 delta=(s16)a->target-position;
    u8 direction=delta>AI_DEADZONE_PX?2:delta< -AI_DEADZONE_PX?1:0;
    if(!direction){
        if(a->direction){a->direction=0;a->hold=AI_SETTLE_FRAMES;}
        return 0;
    }
    /* Release the pad after arriving, or before changing direction. This
     * lets a bot make a later correction without rapid back-and-forth taps. */
    if(a->direction && direction!=a->direction){a->direction=0;a->hold=AI_SETTLE_FRAMES;return 0;}
    a->direction=direction;
    return direction==1?(p<2?BTN_UP:BTN_LEFT):(p<2?BTN_DOWN:BTN_RIGHT);
}

/* Simulation never runs in the video callback: refresh jitter and WAITs must
 * not advance AI timers, PRNG, edge detection, spawns or physics. */
static void HideSprites(void){
    for(u8 i=0;i<MAX_SPRITES;i++)sprites[i].flags=SPRITE_OFF;
    sprite_num=0;
}
static void DrawSprite(u8 x,u8 y,u8 tile,u8 flags){
    if(sprite_num==MAX_SPRITES)return;
    sprites[sprite_num].x=x;sprites[sprite_num].y=y;
    sprites[sprite_num].tileIndex=tile;sprites[sprite_num++].flags=flags;
}
static void DrawSquare(u8 x,u8 y,u8 w,u8 h,u8 tile){
    for(u8 j=y;j<y+h;j++)for(u8 i=x;i<x+w;i++)SetTile(i,j,tile);
}
/* Collision uses the arena geometry, independent of sprite-modified VRAM. */
static u8 SolidPixel(s16 x,s16 y){
    if(x<0 || y<0 || x>=256 || y>=192)return 0;
    if(x<16 && (y<QP_GOAL_Y_MIN || y>=QP_GOAL_Y_END || players[0].type==TYPE_DISABLED))return 1;
    if(x>=240 && (y<QP_GOAL_Y_MIN || y>=QP_GOAL_Y_END || players[1].type==TYPE_DISABLED))return 1;
    if(y<16 && (x<QP_GOAL_X_MIN || x>=QP_GOAL_X_END || players[2].type==TYPE_DISABLED))return 1;
    if(y>=176 && (x<QP_GOAL_X_MIN || x>=QP_GOAL_X_END || players[3].type==TYPE_DISABLED))return 1;
    return 0;
}
static u8 AabbSolid(s16 x,s16 y,u8 w,u8 h){
    return SolidPixel(x,y)||SolidPixel(x+w-1,y)||SolidPixel(x,y+h-1)||SolidPixel(x+w-1,y+h-1);
}
static void FillGoalWall(u8 p){
    if(p==0)DrawSquare(0,QP_GOAL_Y_MIN/8,2,QP_GOAL_SPAN/8,WALL_TILE);
    else if(p==1)DrawSquare(30,QP_GOAL_Y_MIN/8,2,QP_GOAL_SPAN/8,WALL_TILE);
    else if(p==2)DrawSquare(QP_GOAL_X_MIN/8,0,QP_GOAL_SPAN/8,2,WALL_TILE);
    else DrawSquare(QP_GOAL_X_MIN/8,22,QP_GOAL_SPAN/8,2,WALL_TILE);
}
static void DrawLives(void){
    static const u8 tile[4] PROGMEM={105,125,165,145};
    static const u8 x[4] PROGMEM={2,28,28,2},y[4] PROGMEM={0,22,0,22};
    for(u8 p=0;p<4;p++)for(u8 digit=0;digit<2;digit++){
        u8 n=digit?players[p].lives%10:players[p].lives/10;
        SetTile(pgm_read_byte(x+p)+digit,pgm_read_byte(y+p),pgm_read_byte(tile+p)+n);
        SetTile(pgm_read_byte(x+p)+digit,pgm_read_byte(y+p)+1,pgm_read_byte(tile+p)+10+n);
    }
}
/* Two reusable end-cap RAM tiles per paddle plus a solid flash middle keep
 * all four 16-pixel paddles inside the 24-tile budget. The remaining
 * 16 tiles cover four balls, even at fractional tile offsets. */
static __attribute__((noinline)) void DrawPaddles(void){
    static const u8 colors[4] PROGMEM={0x07,0x38,0xc0,0x37};
    for(u8 p=0;p<4;p++)if(players[p].type){
        u8 x=players[p].x>>11,y=players[p].y>>11;
        u8 shift=((p<2?players[p].y:players[p].x)>>8)&7;
        u8 tile=FIRST_PLAYER_SPRITE+p*2;
        if(!shift){SetTile(x,y,tile);SetTile(x+(p>=2),y+(p<2),tile);continue;}
        u8 *head=ram_tiles+(u16)p*128,*tail=head+64;
        u8 color=pgm_read_byte(colors+p);
        for(u8 i=0;i<64;i++){
            u8 at=p<2?i>>3:i&7;
            head[i]=at>=shift?color:0;tail[i]=at<shift?color:0;
        }
        SetRamTile(x,y,p*2);
        SetTile(x+(p>=2),y+(p<2),tile);
        SetRamTile(x+(p>=2)*2,y+(p<2)*2,p*2+1);
    }
}
/* Rebuild the inexpensive static arena before each sprite pass. This saves
 * the 120-byte restoration table, including while a network reply is late. */
static void PrepareField(void){
    if(!playing || replaying)return;
    ClearVram();
    DrawSquare(0,0,32,2,WALL_TILE);DrawSquare(0,22,32,2,WALL_TILE);
    DrawSquare(0,2,2,20,WALL_TILE);DrawSquare(30,2,2,20,WALL_TILE);
    DrawSquare(0,QP_GOAL_Y_MIN/8,2,QP_GOAL_SPAN/8,0);DrawSquare(30,QP_GOAL_Y_MIN/8,2,QP_GOAL_SPAN/8,0);
    DrawSquare(QP_GOAL_X_MIN/8,0,QP_GOAL_SPAN/8,2,0);DrawSquare(QP_GOAL_X_MIN/8,22,QP_GOAL_SPAN/8,2,0);
    for(u8 p=0;p<4;p++)if(!players[p].type)FillGoalWall(p);
    DrawLives();DrawPaddles();
}
static void BeginGame(u32 seed){
    SetUserRamTilesCount(8);Sound_Reset();
    u8 types[4];for(u8 p=0;p<4;p++)types[p]=players[p].type;
    memset(&game,0,sizeof game);random_state=seed;
    for(u8 p=0;p<4;p++)players[p].type=types[p];
    memset(ai,0,sizeof ai);memset(pad,0,sizeof pad);memset(oldPad,0,sizeof oldPad);
    for(u8 p=0;p<4;p++){
        players[p].x=(u16)(p==0?16:p==1?232:P34_START_X)*256u;
        players[p].y=(u16)(p==2?16:p==3?168:P12_START_Y)*256u;
        players[p].lives=players[p].type?lives:0;
        if(!players[p].type)FillGoalWall(p);
    }
    memset(balls,0,sizeof balls);
    /* 0 means unscheduled, 1 active, >=2 countdown. Only one new ball is
     * scheduled at a time; scored balls respawn without rescheduling others. */
    balls[0].x=CENTER_BALL_X_PX*256u;balls[0].y=CENTER_BALL_Y_PX*256u;balls[0].timer=SERVE_DELAY;
    next_ball_to_spawn=0;
    playing=1;PrepareField();
}
static u8 CountAlivePlayers(void){u8 n=0;for(u8 p=0;p<4;p++)n+=players[p].type!=0;return n;}
static void OnScore(u8 p,u8 b){
    if(!players[p].type)return;
    if(--players[p].lives==0){players[p].type=0;if(!replaying)FillGoalWall(p);}
    balls[b].x=CENTER_BALL_X_PX*256u;balls[b].y=CENTER_BALL_Y_PX*256u;
    balls[b].vx=balls[b].vy=0;balls[b].timer=SERVE_DELAY;
    if(!replaying){DrawLives();Sound_Emit(players[p].lives?SFX_GOAL:SFX_ELIMINATION);}
    if(!net_game && CountAlivePlayers()<=1){game_over=1;game.end_tick=frame;for(u8 i=0;i<4;i++)if(players[i].type)winner_player=i;if(!replaying)Sound_Emit(SFX_WINNER);}
}
#include "Authority.inc"
static void UpdatePaddles(void){
    for(u8 p=0;p<4;p++){
        if(!players[p].type)continue;
        s16 position=(p<2?players[p].y:players[p].x)>>8;
        if(pad[p]&(p<2?BTN_UP:BTN_LEFT))position-=QP_PADDLE_SPEED;
        if(pad[p]&(p<2?BTN_DOWN:BTN_RIGHT))position+=QP_PADDLE_SPEED;
        position=ClampS16(position,p<2?P12_MIN_Y:P34_MIN_X,p<2?P12_MAX_Y:P34_MAX_X);
        if(p<2)players[p].y=(u16)position*256u;else players[p].x=(u16)position*256u;
    }
}
static u8 BallNearPlane(u8 b,u8 p){
    ball_t *ball=&balls[b];s16 x=ball->x>>8,y=ball->y>>8;
    if(p<2?(y+8<=QP_GOAL_Y_MIN || y>=QP_GOAL_Y_END):(x+8<=QP_GOAL_X_MIN || x>=QP_GOAL_X_END))return 0;
    return p==0?(ball->vx<0 && x<=24 && x+8>=16):
        p==1?(ball->vx>0 && x+8>=232 && x<=240):
        p==2?(ball->vy<0 && y<=24 && y+8>=16):
              (ball->vy>0 && y+8>=168 && y<=176);
}
static __attribute__((noinline)) void BallContact(u8 b){
    for(u8 p=0;p<4;p++){
        if(!players[p].type || !Authority_Local(p) || !BallNearPlane(b,p) || !Authority_Contact(b,p))continue;
        ball_t *ball=&balls[b];
        if(p<2){
            s16 speed=AbsS16(ball->vx);if(speed<512)speed=512;
            ball->vx=p==0?speed:-speed;ball->x=(p==0?24u:224u)*256u;
            ball->vy=ClampS16(ball->vy+((s16)(ball->y>>8)+BALL_H/2-(s16)(players[p].y>>8)-PADDLE_LENGTH/2)*64,-BALL_VMAX_88,BALL_VMAX_88);
        }else{
            s16 speed=AbsS16(ball->vy);if(speed<512)speed=512;
            ball->vy=p==2?speed:-speed;ball->y=(p==2?24u:160u)*256u;
            ball->vx=ClampS16(ball->vx+((s16)(ball->x>>8)+BALL_W/2-(s16)(players[p].x>>8)-PADDLE_LENGTH/2)*64,-BALL_VMAX_88,BALL_VMAX_88);
        }
        if(!replaying)Sound_Emit(SFX_PADDLE);
    }
}
static void AdvanceBall(u8 b,u8 authoritative){
    ball_t *ball=&balls[b];
    if(ball->timer!=1)return;
    if(net_game){
        if(authoritative && Authority_Guard(b))return;
        if(!authoritative){
            /* Remote contact is visual-only. Hold before a contact whose
             * authoritative outcome has not arrived; never predict a goal. */
            for(u8 p=0;p<4;p++)if(players[p].type && BallNearPlane(b,p))return;
        }
    }
    for(u8 step=0;step<4;step++){
        s32 nx=(s32)ball->x+ball->vx/4,ny=(s32)ball->y+ball->vy/4;
        if(AabbSolid(nx>>8,ball->y>>8,8,8)){ball->vx=-ball->vx;nx=ball->x;if(authoritative && !replaying)Sound_Emit(SFX_WALL);}
        if(AabbSolid(nx>>8,ny>>8,8,8)){ball->vy=-ball->vy;ny=ball->y;if(authoritative && !replaying)Sound_Emit(SFX_WALL);}
        if(authoritative){
            if(nx<=0 && players[0].type && Authority_Local(0)){OnScore(0,b);break;}
            if(nx>=SCORE_X_RIGHT*256L && players[1].type && Authority_Local(1)){OnScore(1,b);break;}
            if(ny<=0 && players[2].type && Authority_Local(2)){OnScore(2,b);break;}
            if(ny>=SCORE_Y_BOTTOM*256L && players[3].type && Authority_Local(3)){OnScore(3,b);break;}
        }
        if(nx<0 || ny<0 || nx>248*256L || ny>184*256L)break;
        ball->x=nx;ball->y=ny;
        if(authoritative)BallContact(b);
    }
}
static void UpdateBalls(void){
    for(u8 b=0;b<4 && !game_over;b++){
        ball_t *ball=&balls[b];
        if(!Authority_Ready(b)){
            /* Every pending ball still receives its ordinary flight step.
             * The separate four-step budget is EXTRA catch-up, so four
             * simultaneous stale balls cannot permanently retain their debt. */
            AdvanceBall(b,0);
            u16 at=QA_BASE+b*sizeof(QBallMeta)+offsetof(QBallMeta,state_tick);
            SpiRamWriteU16(0,at,SpiRamReadU16(0,at)+1);continue;
        }
        u8 owned=Authority_Owns(b);
        if(!owned){if(ball->timer==1)AdvanceBall(b,0);continue;}
        if(ball->timer>=2){
            if(--ball->timer!=1)continue;
            u8 free=1;
            for(u8 i=0;i<4;i++)if(i!=b && balls[i].timer==1 && AabbOverlapPx(CENTER_BALL_X_PX,CENTER_BALL_Y_PX,8,8,balls[i].x>>8,balls[i].y>>8,8,8))free=0;
            if(!free){ball->timer=2;continue;}
            ball->x=CENTER_BALL_X_PX*256u;ball->y=CENTER_BALL_Y_PX*256u;
            u8 target=GameRandom()&3;while(!players[target].type)target=(target+1)&3;
            s16 tangent=(s16)(GameRandom()%257)-128;
            if(target<2){ball->vx=-ForwardX(target)*512;ball->vy=tangent;}
            else{ball->vx=tangent;ball->vy=-ForwardY(target)*512;}
            if(!replaying)Sound_Emit(SFX_SERVE);
            if(b==next_ball_to_spawn && ++next_ball_to_spawn<4){
                ball_t *next=&balls[next_ball_to_spawn];
                next->x=CENTER_BALL_X_PX*256u;next->y=CENTER_BALL_Y_PX*256u;
                next->timer=next_ball_to_spawn==MAX_BALLS-1?FINAL_BALL_DELAY:MULTIBALL_DELAY;
            }
        }
        AdvanceBall(b,1);
    }
}
static void DrawGame(void){
    HideSprites();
    /* Paddles are drawn in PrepareField. Rotate ball priority only on
     * simulation ticks so every peer presents the same scene. */
    for(u8 i=0;i<4;i++){
        u8 p=(i+frame)%4;
        if(balls[p].timer==1 || (balls[p].timer>=2 && balls[p].timer<=SERVE_DELAY && (frame&8)))DrawSprite(balls[p].x>>8,balls[p].y>>8,BALL_TILE,0);
    }
}
static void Simulate(const u16 inputs[4]){
    for(u8 i=0;i<4;i++){oldPad[i]=pad[i];pad[i]=inputs[i];}
    if(!game_over){UpdatePaddles();UpdateBalls();}
    frame++;Sound_Field();
}
/* Sixteen pre-step slots cover the eight-frame repair window. A power-of-two
 * ring also preserves history when the local 16-bit tick wraps. */
static __attribute__((unused)) void SaveState(void){SpiRamWriteFrom(0,(frame&15u)*sizeof game,&game,sizeof game);}
static __attribute__((unused)) u8 RestoreState(u16 tick){
    u16 address=(tick&15u)*sizeof game;
    if(SpiRamReadU16(0,address)!=tick)return 0;
    SpiRamReadInto(0,address,&game,sizeof game);return 1;
}
static u16 MenuPad(void){return Controls_Menu();}
static u8 Pressed(u16 p,u16 old,u16 key){return (p&key)&&!(old&key);}
static void TextScreen(void){playing=0;HideSprites();WaitVsync(1);Sound_Field();ClearVram();SetTileTable(tile_data);}
static void Message(PGM_P message,u8 code){
    TextScreen();Print(2,9,message);
    if(code){Print(2,11,PSTR("ERR "));PrintByte(8,11,code,1);}
    Print(2,13,PSTR("START / CLICK TO RETURN"));
    while(MenuPad()&BTN_START){WaitVsync(1);Sound_Field();}
    while(!(MenuPad()&BTN_START)){WaitVsync(1);Sound_Field();}
}
static u8 LocalGame(void){
    TextScreen();Print(9,2,PSTR("LOCAL GAME"));
    for(u8 i=0;i<4;i++){players[i].type=i?TYPE_CPU:TYPE_HUMAN;PrintChar(3,5+i*2,'1'+i);}
    Print(4,14,PSTR("LIVES"));Print(4,17,PSTR("START BATTLE"));Print(2,21,PSTR("B BACK  START CONFIRM"));
    u8 cursor=0;u16 old=MenuPad();
    for(;;){
        WaitVsync(1);Sound_Field();u16 p=MenuPad();
        if(Pressed(p,old,BTN_B))return 0;
        if(Pressed(p,old,BTN_UP))cursor=cursor?cursor-1:5;
        if(Pressed(p,old,BTN_DOWN))cursor=(cursor+1)%6;
        if(Pressed(p,old,BTN_LEFT|BTN_RIGHT)){
            if(cursor<4){u8 max=TYPE_CPU;
                if(p&BTN_RIGHT)players[cursor].type=(players[cursor].type+1)%(max+1);
                else players[cursor].type=players[cursor].type?players[cursor].type-1:max;
                /* Only two physical controller ports exist. */
                if(cursor>=2 && players[cursor].type==TYPE_HUMAN)players[cursor].type=(p&BTN_RIGHT)?TYPE_CPU:TYPE_DISABLED;
            }else if(cursor==4)lives=(p&BTN_RIGHT)?(lives%22)+1:(lives==1?22:lives-1);
        }
        if(Pressed(p,old,BTN_START) && cursor==5 && CountAlivePlayers()>=2)return 1;
        for(u8 i=0;i<4;i++){
            Print(6,5+i*2,players[i].type==TYPE_CPU?PSTR("CPU     "):players[i].type==TYPE_HUMAN?PSTR("HUMAN   "):PSTR("DISABLED"));
            PrintChar(2,5+i*2,cursor==i?'>':' ');
        }
        PrintByte(16,14,lives,1);PrintChar(2,14,cursor==4?'>':' ');PrintChar(2,17,cursor==5?'>':' ');old=p;
    }
}
static u8 NetGame(u8 count){
    TextScreen();Print(2,7,PSTR("WAITING FOR FOUR PLAYERS"));Print(2,11,PSTR("START + SELECT TO CANCEL"));Print(2,13,PSTR("MOUSE: BOTH BUTTONS"));
    /* SD initialization borrows inactive sprite scratch, then SPI RAM holds
     * the rollback ring. It never opens or requires a separate SD data file. */
    if(mmc_init(ram_tiles) || !SpiRamInit()){
        Message(PSTR("SD / SPI RAM REQUIRED"),0);return 0;
    }
    Uzenet_Begin(count);net_game=1;
    while(Uzenet_Phase()!=QN_ROOM && Uzenet_Phase()!=QN_FAILED){
        Sound_Service();Uzenet_Poll();if((MenuPad()&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT))break;
    }
    if(Uzenet_Phase()!=QN_ROOM){
        u8 error=Uzenet_Error();Uzenet_Close();net_game=0;
        if(error)Message(PSTR("NETWORK CONNECTION FAILED"),error);return 0;
    }
    for(u8 p=0;p<4;p++)players[p].type=TYPE_NETWORK;
    lives=11;return 1;
}
static u8 TitleScreen(void){
    TextScreen();Print(10,3,PSTR("QUADRAPONG"));Print(6,6,PSTR("FOUR SIDES. ONE WINNER."));
    Print(6,10,PSTR("LOCAL GAME"));Print(6,13,PSTR("UZENET - 1 LOCAL"));Print(6,16,PSTR("UZENET - 2 LOCAL"));
    Print(3,20,PSTR("PAD OR MOUSE / AUTO SERVE"));
    Print(3,22,PSTR("START / L-CLICK: SELECT"));
    u8 cursor=0;u16 old=MenuPad();
    for(;;){
        WaitVsync(1);Sound_Field();u16 p=MenuPad();
        if(Pressed(p,old,BTN_UP))cursor=cursor?cursor-1:2;
        if(Pressed(p,old,BTN_DOWN|BTN_SELECT))cursor=(cursor+1)%3;
        for(u8 i=0;i<3;i++)PrintChar(4,10+i*3,cursor==i?'>':' ');
        if(Pressed(p,old,BTN_START))return cursor;old=p;
    }
}
/* The kernel reads the 16-bit field counter as two separate bytes. An IRQ
 * between those loads can fabricate a backward/extra tick at byte rollover.
 * Two equal reads are stable without masking the video interrupt. */
static u16 VideoFields(void){
    u16 before,after;do{before=GetVsyncCounter();after=GetVsyncCounter();}while(before!=after);
    return after;
}
int main(void){
    Sound_Reset();Uzenet_Init();Controls_Init();SetUserPostVsyncCallback(Controls_Vsync);SetUserPreVsyncCallback(PrepareField);SetFontTilesIndex(0);SetTileTable(tile_data);SetSpritesTileTable(tile_data);FadeIn(1,true);
    HideSprites();
    for(;;){
        u8 choice=TitleScreen();
        if(choice?!NetGame(choice):!LocalGame())continue;
        BeginGame(net_game?Uzenet_Seed():(u32)VideoFields());
        DrawGame();
        u8 stopped=0;
        if(net_game){
            Authority_Reset();Uzenet_Play();online_overruns=0;u16 field=VideoFields();
            for(;;){
                /* Sample the local field before transport/audio housekeeping.
                 * Neither a received capsule nor PCM refill gates local input. */
                u16 current=VideoFields();
                if(current!=field){
                    if((u16)(current-field)>1)online_overruns+=(u16)(current-field)-1;
                    field=current;Authority_Tick();DrawGame();
                    if(game_over && (authority_mask&1) && authority_confirmed==15)Uzenet_Finish();
                }
                Sound_Service();Uzenet_Poll();
                if(Uzenet_Phase()==QN_FAILED || authority_bad){stopped=!game_over;break;}
                if(Uzenet_Phase()==QN_FINISHED)break;
                if((Controls_Buttons(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){stopped=1;break;}
            }
        }else{
            while(!game_over){
                WaitVsync(1);Sound_Field();
                if((Controls_Buttons(0)&(BTN_START|BTN_SELECT))==(BTN_START|BTN_SELECT)){stopped=1;break;}
                u16 inputs[4];
                for(u8 i=0;i<4;i++)inputs[i]=players[i].type==TYPE_CPU?CpuGetPad(i):i<2?(Controls_Buttons(i)):0;
                /* Local analog movement is consumed once in the same update
                 * as joypad movement, with the identical speed limit. */
                for(u8 p=0;p<2;p++)if(players[p].type==TYPE_HUMAN && Controls_Mouse(p)){
                    s16 at=(players[p].y>>8)+Controls_Move(p,0);
                    players[p].y=(u16)ClampS16(at,P12_MIN_Y,P12_MAX_Y)*256u;
                }
                Simulate(inputs);DrawGame();
            }
        }
        playing=0;
        if(net_game){Uzenet_Close();net_game=0;}
        if(stopped)Message(PSTR("MATCH ENDED"),0);
        else{TextScreen();if(winner_player==255)Print(12,9,PSTR("DRAW"));else{Print(8,9,PSTR("WINNER: PLAYER"));PrintByte(23,9,winner_player+1,1);}
            Print(3,13,PSTR("START / CLICK FOR NEW MATCH"));
            while(MenuPad()&BTN_START){WaitVsync(1);Sound_Field();}while(!(MenuPad()&BTN_START)){WaitVsync(1);Sound_Field();}
        }
    }
}
