#!/usr/bin/env python3
"""Execute real collision, rock lifecycle and paused player drawing code."""
from pathlib import Path
import re, subprocess, tempfile
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
header=(root/'dd_defines.h').read_text()
def function(name):
    match=re.search(r'^(?:static )?(?:inline )?(?:uint8_t|bool|void) '+name+r'\([^\n]*\)\{',source,re.M)
    assert match,name
    brace=source.index('{',match.start()); end=brace+1; depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}'); end+=1
    return source[match.start():end]
macros='\n'.join(line for line in header.splitlines() if re.match(r'#define (PLAYER_|ENEMY_|ROCK_|MAP_|MAX_ENEMIES|MAX_ACTIVE_ROCKS|HARPOON_TARGET|SET_HARPOON_TARGET)',line))+'\n'
table_start=source.index('#define ROCK_FRAME_COUNT')
tables=source[table_start:source.index('static uint8_t CountRockSquished',table_start)]
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_V 26
#define FIRST_ROCK_FRAME 100
#define FIRST_PLAYER_DEATH_FRAME 8
#define SPRITE_HORIZONTAL_LIMIT 240
#define ROCK_FLEE_TIME 64
#define SFX_SQUISH_ENEMY 0
#define SFX_ROCK_LAND 1
#define SFX_ROCK_DROP 2
uint8_t r_x[2],r_y[2],r_state[2],r_fell,p_x,p_y,p_frame,p_ftime,p_last_dir,p_flee_timer,global_frame;
uint8_t e_x[8],e_y[8],e_state[8],e_attrb[8],map[26][30],last_pose;
uint16_t p_state,score;
unsigned starts,pump_cancels,song_stops;
uint8_t GetTile(uint8_t x,uint8_t y){assert(x<30 && y<26);return map[y][x];}
uint8_t GetTileTerrain(uint8_t t){return t;}
uint8_t GameplayTerrainAt(uint8_t x,uint8_t y){return GetTileTerrain(GetTile(x>>3,y>>3));}
uint8_t GetMapTileType(uint8_t x,uint8_t y){return map[2+y*2][x*2]==2?16:0;}
void DrawMetaTileMap(uint8_t x,uint8_t y,uint8_t t){assert(!t);map[y][x]=0;}
void DrawMetaSprite(uint8_t x,uint8_t y,uint8_t f){(void)x;(void)y;last_pose=f;}
void SetSprite(uint8_t x,uint8_t y,uint8_t t,uint8_t f){(void)x;(void)y;(void)t;(void)f;}
void DrawBonus(void){}
void CancelPlayerPump(void){pump_cancels++;p_state&=~(32u|256u|2048u);}
void DDStopSong(void){song_stops++;}
void CancelEnemyAttack(uint8_t e){(void)e;}
bool EnemyStateIsDead(uint8_t state){return state==255;}
void DDTriggerFx(uint8_t s){if(s==SFX_ROCK_DROP)starts++;}
void AddScore(uint16_t n){score+=n;}
void SpawnBonus(void){}
#define ROCKS_FELL() (r_fell&15u)
'''+macros+tables+function('CanSupportRock')+function('CheckSolidity')+function('CountRockSquished')+function('DrawRockScore')+function('AdvanceFallingRock')+function('FollowCrushingRock')+function('CheckPostRockHazards')+function('UpdateRocks')+function('DrawStaticPlayer')+r'''
int main(void){
    for(uint8_t rock=0;rock<2;rock++)for(unsigned y=16;y<=192;y++){
        r_y[rock]=y;FollowCrushingRock(rock);
        assert(p_y==(y+8>192?192:y+8));
    }
    /* A creature must reach the 16px decision point, including all seven
       sub-tile offsets, before the dirt beyond the tunnel blocks it. */
    memset(map,0,sizeof map);
    map[3][4]=1; map[4][3]=1;
    for(uint8_t d=1;d<8;d++){
        assert(!(CheckSolidity(32,32+d)&0xc0));
        assert(!(CheckSolidity(32+d,32)&0x0c));
    }
    assert((CheckSolidity(32,32)&0xcc)==0x44);

    /* Hold an undermined rock for 120 ticks. It must not wobble until the
       player's 16px footprint has left, even if terrain no longer changes. */
    memset(map,0,sizeof map);memset(e_state,255,sizeof e_state);
    map[4][4]=2; p_x=32;p_y=48;p_state=PLAYER_CHECK_ROCKS;
    for(unsigned t=0;t<120;t++){UpdateRocks(false);assert(!r_state[0]&&!r_state[1]);}
    p_x=47;UpdateRocks(false);assert(!r_state[0]);
    p_x=48;UpdateRocks(false);assert(r_state[0]==0x18&&!r_state[1]);
    /* A crushed player never supports another rock, and active animation
       never writes a static rock back into terrain or activates twice. */
    p_state|=PLAYER_ROCK_DEATH_PENDING;
    for(unsigned t=0;t<300;t++){
        p_state|=PLAYER_CHECK_ROCKS;
        UpdateRocks(false);global_frame++;
        assert(!r_state[1]);
    }
    assert(!r_state[0] && r_fell==1 && starts==1 && map[4][4]==0);
    for(unsigned direction=0;direction<6;direction++){
        unsigned bases[]={0,13,26,39,52,65};
        unsigned states[]={PLAYER_UP|PLAYER_FEET_RIGHT,PLAYER_UP,PLAYER_DOWN|PLAYER_FEET_RIGHT,PLAYER_DOWN,PLAYER_LEFT,PLAYER_RIGHT};
        p_state=states[direction]|PLAYER_ROCK_DEATH_PENDING;p_frame=0;
        DrawStaticPlayer();assert(last_pose==bases[direction]+7);
        p_state=states[direction]|PLAYER_DYING;p_frame=2;
        DrawStaticPlayer();assert(last_pose==bases[direction]+10);
        p_state=states[direction]|PLAYER_PUMPING;p_frame=5;
        DrawStaticPlayer();assert(last_pose==bases[direction]+5);
    }
    /* The last falling step is still a collision, even though it lands on
       support. Once landed, redraws and later crumble ticks are harmless. */
    for(uint8_t rock=0;rock<2;rock++)for(uint8_t phase=0;phase<7;phase++)
    for(uint8_t x=0;x<16;x++)for(uint8_t y=45;y<48;y++){
        memset(map,0,sizeof map);map[6][0]=1;
        memset(r_state,0,sizeof r_state);memset(e_state,255,sizeof e_state);
        r_state[rock]=(ROCK_FALL_FRAME<<4)|phase;r_x[rock]=0;r_y[rock]=31;
        p_x=x;p_y=y;p_frame=5;p_ftime=99;
        p_state=PLAYER_RIGHT|PLAYER_PUMPING|PLAYER_ATTACKING|PLAYER_DIGGING;
        pump_cancels=song_stops=0;
        UpdateRocks(false);
        bool hit=x<=14 && y<=46;
        assert(r_y[rock]==32 && (r_state[rock]>>4)==ROCK_LANDED_FRAME);
        assert(!!(p_state&PLAYER_ROCK_DEATH_PENDING)==hit);
        assert(pump_cancels==hit && song_stops==hit);
        if(hit)assert(p_ftime==rock && p_frame==0 && p_y==40 && !(p_state&PLAYER_PUMPING));
        p_state=PLAYER_RIGHT;p_x=0;p_y=46;
        unsigned before=pump_cancels;
        UpdateRocks(true);UpdateRocks(false);
        assert(!(p_state&PLAYER_ROCK_DEATH_PENDING) && pump_cancels==before);
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'live.c';exe=Path(folder)/'live';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Live gameplay states: PASS (subtile movement, rock support/release/cleanup, paused poses)')
