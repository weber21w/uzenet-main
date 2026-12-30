#include <avr/pgmspace.h>
#include <uzebox.h>
#include "TennisRender.h"
#include "TennisData.h"
#include "TennisProfiles.h"
#include "TennisInput.h"
#include "data/court.inc"
#include "data/perspective.inc"
#include "data/sprites.inc"

#define SPR_P1      0
#define SPR_P2      6
#define SPR_BALL    12
#define SPR_SHADOW  13

static u8 depthIndexFromZ(s16 z){
    s32 n=(s32)z+COURT_HALF_L_Q3;
    s32 d=(s32)COURT_HALF_L_Q3*2;
    if(n<=0) return 0;
    if(n>=d) return 255;
    return (u8)((n*255L)/d);
}

static void projectGround(s16 x,s16 z,u8 *sx,u8 *sy,u8 *depth){
    u8 di=depthIndexFromZ(z);
    u8 halfw=pgm_read_byte(&persp_halfw[di]);
    s16 px=120+(s16)(((s32)x*halfw)/COURT_HALF_W_Q3);
    if(px<0) px=0;
    if(px>239) px=239;
    *sx=(u8)px;
    *sy=pgm_read_byte(&persp_y[di]);
    *depth=di;
}

static void hideSprites(u8 first,u8 count){
    while(count--){ sprites[first].x=248; sprites[first].y=248; first++; }
}

enum {
    POSE_IDLE=0,
    POSE_MOVE0,
    POSE_MOVE1,
    POSE_PREP_FORE,
    POSE_PREP_BACK,
    POSE_HIT_FORE,
    POSE_HIT_BACK,
    POSE_VOLLEY_FORE,
    POSE_VOLLEY_BACK,
    POSE_SERVE_TROPHY,
    POSE_SERVE_HIT,
    POSE_SMASH,
    POSE_STRETCH_FORE,
    POSE_STRETCH_BACK
};

/* The camera is fixed behind P1. P1 can never cross the net, so its useful
 * source art is always the original Free Tennis B/back-facing set. P2 is
 * always on the far half and uses the A/front-facing set. Avoiding unused
 * near/far duplicates saves a large amount of flash and lets the far player
 * use a clearer 16x16 (2x2 tile) silhouette. */
static void mapStandingPose(u8 first,u8 player,u8 pose){
    if(player==0){
        switch(pose){
            default:
            case POSE_IDLE: MapSprite(first,map_player1_near_idle); break;
            case POSE_MOVE0: MapSprite(first,map_player1_near_move0); break;
            case POSE_MOVE1: MapSprite(first,map_player1_near_move1); break;
            case POSE_PREP_FORE: MapSprite(first,map_player1_near_prep_fore); break;
            case POSE_PREP_BACK: MapSprite(first,map_player1_near_prep_back); break;
            case POSE_HIT_FORE: MapSprite(first,map_player1_near_hit_fore); break;
            case POSE_HIT_BACK: MapSprite(first,map_player1_near_hit_back); break;
            case POSE_VOLLEY_FORE: MapSprite(first,map_player1_near_volley_fore); break;
            case POSE_VOLLEY_BACK: MapSprite(first,map_player1_near_volley_back); break;
            case POSE_SERVE_TROPHY: MapSprite(first,map_player1_near_serve_trophy); break;
            case POSE_SERVE_HIT: MapSprite(first,map_player1_near_serve_hit); break;
            case POSE_SMASH: MapSprite(first,map_player1_near_smash); break;
            case POSE_STRETCH_FORE: MapSprite(first,map_player1_near_stretch_fore); break;
            case POSE_STRETCH_BACK: MapSprite(first,map_player1_near_stretch_back); break;
        }
    }else{
        switch(pose){
            default:
            case POSE_IDLE: MapSprite(first,map_player2_far_idle); break;
            case POSE_MOVE0: MapSprite(first,map_player2_far_move0); break;
            case POSE_MOVE1: MapSprite(first,map_player2_far_move1); break;
            case POSE_PREP_FORE: MapSprite(first,map_player2_far_prep_fore); break;
            case POSE_PREP_BACK: MapSprite(first,map_player2_far_prep_back); break;
            case POSE_HIT_FORE: MapSprite(first,map_player2_far_hit_fore); break;
            case POSE_HIT_BACK: MapSprite(first,map_player2_far_hit_back); break;
            case POSE_VOLLEY_FORE: MapSprite(first,map_player2_far_volley_fore); break;
            case POSE_VOLLEY_BACK: MapSprite(first,map_player2_far_volley_back); break;
            case POSE_SERVE_TROPHY: MapSprite(first,map_player2_far_serve_trophy); break;
            case POSE_SERVE_HIT: MapSprite(first,map_player2_far_serve_hit); break;
            case POSE_SMASH: MapSprite(first,map_player2_far_smash); break;
            case POSE_STRETCH_FORE: MapSprite(first,map_player2_far_stretch_fore); break;
            case POSE_STRETCH_BACK: MapSprite(first,map_player2_far_stretch_back); break;
        }
    }
}

static void drawPlayer(const TennisPlayer *p,const TennisStrokeState *stroke,
                       const TennisPlayState *play,u8 first){
    u8 x,y,depth,pose=POSE_IDLE;
    u8 back=(u8)(!stroke->forehand);
    u8 stretch=(u8)(stroke->reach_kind==TENNIS_REACH_STRETCH && stroke->anim_frames);
    u8 dive=(u8)(stroke->reach_kind==TENNIS_REACH_DIVE && stroke->recovery_frames>12);
    projectGround(p->pos.x,p->pos.z,&x,&y,&depth);
    (void)depth;
    hideSprites(first,6);

    if(dive){
        if(p->player_no==0){
            MapSprite(first,back?map_player1_near_dive_back:map_player1_near_dive_fore);
            MoveSprite(first,(u8)(x-12),(u8)(y-16),3,2);
        }else{
            MapSprite(first,back?map_player2_far_dive_back:map_player2_far_dive_fore);
            MoveSprite(first,(u8)(x-8),(u8)(y-16),2,2);
        }
        return;
    }

    if(play->phase==TENNIS_PHASE_SERVE_TOSS && play->score.server==p->player_no){
        pose=(play->serve_timer>=18)?POSE_SERVE_HIT:POSE_SERVE_TROPHY;
    }else if(stretch){
        pose=back?POSE_STRETCH_BACK:POSE_STRETCH_FORE;
    }else if(stroke->anim_frames){
        if(stroke->shot_kind==TENNIS_SHOT_SMASH)
            pose=POSE_SMASH;
        else if(stroke->shot_kind==TENNIS_SHOT_VOLLEY)
            pose=back?POSE_VOLLEY_BACK:POSE_VOLLEY_FORE;
        else
            pose=back?POSE_HIT_BACK:POSE_HIT_FORE;
    }else if(stroke->arm_frames){
        pose=back?POSE_PREP_BACK:POSE_PREP_FORE;
    }else if(p->vel_x || p->vel_z){
        pose=((p->point_distance_cm/22u)&1u)?POSE_MOVE1:POSE_MOVE0;
    }

    mapStandingPose(first,p->player_no,pose);
    if(p->player_no==0) MoveSprite(first,(u8)(x-8),(u8)(y-24),2,3);
    else MoveSprite(first,(u8)(x-8),(u8)(y-16),2,2);
}

static void drawBall(const TennisBall *b){
    u8 x,y,depth;
    u8 hs;
    s16 lift;
    projectGround(b->pos.x,b->pos.z,&x,&y,&depth);
    hs=pgm_read_byte(&persp_hscale[depth]);
    lift=(s16)(((s32)b->pos.y*hs)>>10);
    if(lift>80) lift=80;
    MapSprite(SPR_SHADOW,map_shadow);
    MoveSprite(SPR_SHADOW,(u8)(x-4),(u8)(y-4),1,1);
    MapSprite(SPR_BALL,map_ball);
    MoveSprite(SPR_BALL,(u8)(x-4),(u8)((s16)y-4-lift),1,1);
}

static u8 digitTile(u8 n){
    static const u8 digits[10] PROGMEM={
        HUD_TILE_0,HUD_TILE_1,HUD_TILE_2,HUD_TILE_3,HUD_TILE_4,
        HUD_TILE_5,HUD_TILE_6,HUD_TILE_7,HUD_TILE_8,HUD_TILE_9
    };
    if(n>9) n=9;
    return pgm_read_byte(&digits[n]);
}

static u8 profileTile(u8 profile){
    if(profile==TENNIS_PLAYER_IVAN) return HUD_TILE_I;
    if(profile==TENNIS_PLAYER_PETE) return HUD_TILE_P;
    return HUD_TILE_M;
}

static void drawPointValue(u8 x,u8 player,const TennisScore *s){
    u8 v;
    if(s->flags&TENNIS_SCORE_TIEBREAK){
        v=s->tie_points[player];
        SetTile(x,0,digitTile((u8)((v/10)%10)));
        SetTile((u8)(x+1),0,digitTile((u8)(v%10)));
        return;
    }
    v=s->points[player];
    switch(v){
        default:
        case 0: SetTile(x,0,HUD_TILE_0); SetTile((u8)(x+1),0,HUD_TILE_0); break;
        case 1: SetTile(x,0,HUD_TILE_1); SetTile((u8)(x+1),0,HUD_TILE_5); break;
        case 2: SetTile(x,0,HUD_TILE_3); SetTile((u8)(x+1),0,HUD_TILE_0); break;
        case 3: SetTile(x,0,HUD_TILE_4); SetTile((u8)(x+1),0,HUD_TILE_0); break;
        case 4: SetTile(x,0,HUD_TILE_A); SetTile((u8)(x+1),0,HUD_TILE_D); break;
    }
}

static void drawStamina(u8 x,const TennisPlayer *p,u8 reverse){
    u8 seg=(u8)((p->sprint_left_cm+199u)/200u);
    u8 i;
    if(seg>4) seg=4;
    for(i=0;i<4;i++){
        u8 on=(u8)(i<seg);
        u8 px=reverse?(u8)(x+3-i):(u8)(x+i);
        SetTile(px,0,on?HUD_TILE_STAMINA:0);
    }
}

static void drawHud(const TennisPlayState *play,const TennisPlayer players[2]){
    const TennisScore *s=&play->score;
    /* Left: P1 [server] sets games points. Right mirrors P2. */
    SetTile(0,0,play->cpu_p1?HUD_TILE_A:0);
    SetTile(1,0,HUD_TILE_P); SetTile(2,0,HUD_TILE_1);
    SetTile(3,0,s->server==0?HUD_TILE_S:0);
    SetTile(4,0,digitTile(s->sets[0]));
    SetTile(5,0,digitTile(s->games[0]));
    drawPointValue(6,0,s);
    SetTile(9,0,profileTile(players[0].profile));

    SetTile(20,0,profileTile(players[1].profile));
    SetTile(21,0,play->cpu_p2?HUD_TILE_A:0);
    SetTile(22,0,HUD_TILE_P); SetTile(23,0,HUD_TILE_2);
    SetTile(24,0,s->server==1?HUD_TILE_S:0);
    SetTile(25,0,digitTile(s->sets[1]));
    SetTile(26,0,digitTile(s->games[1]));
    drawPointValue(27,1,s);

    /* Free Tennis's yellow sprint-energy bars, quantized to four segments. */
    drawStamina(10,&players[0],0);
    drawStamina(16,&players[1],1);
    SetTile(14,0,(s->flags&TENNIS_SCORE_MATCH_OVER)?HUD_TILE_M:0);
}

void TennisRender_Init(void){
    u8 x,y;
    SetTileTable(court_tiles);
    SetSpritesTileTable(tennis_sprite_tiles);
    ClearVram();
    for(y=0;y<28;y++){
        for(x=0;x<30;x++) SetTile(x,y,pgm_read_byte(&court_map[(u16)y*30+x]));
    }
    hideSprites(0,14);
}

void TennisRender_Frame(const TennisPlayer players[2],const TennisBall *ball,
                        const TennisPlayState *play){
    drawPlayer(&players[0],&play->strokes[0],play,SPR_P1);
    drawPlayer(&players[1],&play->strokes[1],play,SPR_P2);
    drawBall(ball);
    drawHud(play,players);
}
