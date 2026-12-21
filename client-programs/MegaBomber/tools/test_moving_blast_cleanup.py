#!/usr/bin/env python3
"""Execute the game's actual blast/overlay code against moving blockers."""
from pathlib import Path
import subprocess
import tempfile

R = Path(__file__).resolve().parents[1]
logic = (R/'logic.h').read_text()
misc = (R/'rendermisc.h').read_text()
defs = (R/'gamedefines.h').read_text()

def function(source, signature):
    start = source.index(signature)
    brace = source.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        depth += (source[end] == '{') - (source[end] == '}')
        end += 1
    return source[start:end] + '\n'

common = r'''
#include <cstdint>
#include <cassert>
#include <cstring>
#include <cstdio>
using u8=uint8_t; using s8=int8_t; using u16=uint16_t;
#define RAM_TILES_COUNT 36
#define VRAM_TILES_H 30
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define ARENA_END_X 28
#define ARENA_END_Y 20
#define MAX_PLAYERS 4
#define MAX_BOMBS 16
#define EXPLODETIME 30
#define UP 1
#define DOWN 2
#define LEFT 4
#define RIGHT 8
#define MOVE 32
#define THROWN 16
#define CARRIED 64
#define EXPLODE 128
#define EX_SFX_NR(...)
#define CT (SPECIAL_START+20)
#define SANDMAN_W 6
#define SANDMAN_H 6
#define SANDMAN_DIR_UP 0
#define SANDMAN_DIR_DOWN 1
#define SANDMAN_DIR_LEFT 2
#define SANDMAN_DIR_MASK 3
#define SANDMAN_UNIQUE_TILES 20
#define pgm_read_byte(p) (*(p))
struct Bomb {u8 x,y,offset,state,timer,throw_mid,owner;};
Bomb mb_bm[MAX_BOMBS];
u8 vram[660],sandman_under[36],sandman_x,sandman_y,sandman_dir;
bool sandman_overlay_active;
u8 sand_portal_frame=1,player_range=6,frame=0;
u8 SandManMap[36];
int destroyed=0,queued=0;
void BotDangerQueueBomb(u8){++queued;}
void SetTile(u8 x,u8 y,u8 t){assert(x<30&&y<22);vram[y*30+x]=t+36;}
void Map4SandManDrawFrame(u8){for(u8 y=0;y<6;y++)for(u8 x=0;x<6;x++)SetTile(sandman_x+x,sandman_y+y,SANDMAN_TILE_START);}
void Map4SandManKillPlayersAt(u8,u8){}
u8 GetPlayerRange(u8){return player_range;}
u8 bomb_frame(u8){return 0;}
u8 fire_frame(u8){return frame;}
u8 prand(){return 0;}
bool Map4PortalContains(u8 x,u8 y){return x>=16&&x<18&&y>=8&&y<10;}
u8 Map4PortalFlashTile(u8 x,u8 y,u8 f){return MAP4_PORTAL0+4*f+(x&1)+((y&1)<<1);}
u8 Map3UnderTile(u8,u8){return FLOOR_START;}
void SetMapTile(u8,u8,u8);
void RestoreMapTile(u8,u8);
void DestroyBlock(u8 x,u8 y){++destroyed;RestoreMapTile(x,y);}
'''
code = function(defs,'static inline void StartBombExplosion')
for sig in ('static inline bool Map4SandManContains', 'static inline u8 Map4SandManIndex',
            'static inline void Map4SetLogicalSubTile(u8 x,u8 y,u8 t){',
            'static inline void Map4RestoreSubTile', 'static void Map4SandManRestore',
            'static void Map4SandManPlace', 'static inline u8 Map4SandManLogicalTile',
            'static bool Map4SandManAreaClear', 'static void Map4SandManDetonateBomb',
            'static bool Map4SandManStep'):
    code += function(logic, sig)
code += function(misc,'void SetMapTile') + function(misc,'inline u8 GetMapTile')
code += '#if MAP == 4\n' + function(logic,'static inline bool IsCartTile') + '#endif\n'
for sig in ('bool IsWall(', 'bool IsSolidForFire(', 'bool IsFire(',
            'bool IsHorizontalFire(', 'bool IsVerticalFire(', 'bool IsCenterFire(',
            'bool IsTipFire(', 'inline bool IsBlock(', 'void RestoreMapTile(', 'void ExplodeBomb('):
    code += function(logic,sig)

checks = r'''
void reset(){
 memset(vram,36,sizeof vram);memset(mb_bm,255,sizeof mb_bm);
 sandman_overlay_active=false;player_range=6;frame=0;destroyed=queued=0;
}
void start(){mb_bm[0]={4,8,0,0,29,0,0};StartBombExplosion(0);ExplodeBomb(0);}
void finish(){mb_bm[0].timer=0;ExplodeBomb(0);}
void nofire(){for(u8 t:vram)assert(!IsFire(t-36));}
int main(){
 reset();start();assert(IsFire(GetMapTile(16,8)));
#if MAP == 5
 Map4SandManPlace(8,7,0); // one-subtile alignment: fire straddles the edge
 mb_bm[0].timer=20;frame=1;ExplodeBomb(0);finish();
 assert(vram[8*30+8]-36==SANDMAN_TILE_START);
 Map4SandManRestore();nofire();
 // The portal's cleanup must update underlay and keep the opaque artwork.
 reset();start();Map4SandManPlace(14,7,0);finish();
 assert(vram[8*30+16]-36==SANDMAN_TILE_START);
 Map4SandManRestore();nofire();assert(GetMapTile(16,8)<=FLOOR_END);
 // A blocker present when ignition starts never lets the blast grow past it.
 reset();Map4SandManPlace(8,7,0);start();Map4SandManRestore();
#else
 SetMapTile(8,8,CT);mb_bm[0].timer=20;frame=1;ExplodeBomb(0);finish();
 assert(GetMapTile(8,8)==CT);nofire();
 reset();start();SetMapTile(4,8,CT);mb_bm[0].timer=20;frame=1;ExplodeBomb(0);finish();
 assert(GetMapTile(4,8)==CT);nofire();
 reset();SetMapTile(8,8,CT);start();SetMapTile(8,8,FLOOR_START);
#endif
 SetMapTile(12,8,BLOCK_START);mb_bm[0].timer=20;frame=1;ExplodeBomb(0);finish();
 assert(GetMapTile(12,8)==BLOCK_START&&destroyed==0);nofire();
 // Soft blocks touched at ignition still dissolve and terminate the ray.
 reset();SetMapTile(8,8,BLOCK_START);start();finish();assert(destroyed==1);nofire();
 // Saved reach survives changes to player range, including max-fire lengths.
 reset();player_range=13;start();player_range=3;finish();nofire();
 // Cart/chain-reaction timer entry differs from natural-fuse ignition.
 reset();mb_bm[0]={4,8,0,0,28,0,0};StartBombExplosion(0);ExplodeBomb(0);finish();nofire();
#if MAP == 5
 reset();Map4SandManPlace(8,7,0);sandman_dir=3;
 mb_bm[0]={14,8,0,0,100,0,0};SetMapTile(14,8,BOMB_START);
 assert(Map4SandManStep(true));assert(sandman_x==9);
 assert(mb_bm[0].state==EXPLODE&&mb_bm[0].offset==255&&queued==1);
 mb_bm[0].timer--;ExplodeBomb(0);finish();Map4SandManRestore();nofire();
 // Ground bombs entering between steps detonate; airborne/carried ones wait.
 reset();Map4SandManPlace(8,7,0);
 mb_bm[0]={9,8,3,MOVE,100,0,0};Map4SandManDetonateBomb(0);
 assert(mb_bm[0].state==EXPLODE&&queued==1);
 mb_bm[1]={9,8,0,THROWN,100,0,0};Map4SandManDetonateBomb(1);
 mb_bm[2]={9,8,0,CARRIED,100,0,0};Map4SandManDetonateBomb(2);
 assert(mb_bm[1].state==THROWN&&mb_bm[2].state==CARRIED&&queued==1);
 // Adjacent soft/hard blocks still prevent movement.
 reset();Map4SandManPlace(8,7,0);sandman_dir=3;SetMapTile(14,8,BLOCK_START);
 assert(!Map4SandManStep(true));SetMapTile(14,8,WALL_START);assert(!Map4SandManStep(true));
#endif
 puts("PASS: original blast reach, moving-blocker cleanup, actor art, timer entry and Sandman bomb crossing");
}
'''
with tempfile.TemporaryDirectory(prefix='mb-blast-test-') as temp:
    temp=Path(temp)
    for stage in (4,5):
        offsets=(R/f'data/graphics/map{stage}/tileoffsets.inc').read_text()
        # Test-only portal IDs are needed by unused Sandman helpers in MAP4.
        prefix='#define MAP4_PORTAL0 170\n#define MAP4_PORTAL_LAST 181\n#define SANDMAN_TILE_START 182\n' if stage==4 else ''
        source=temp/'test.cpp'; binary=temp/'test'
        source.write_text(f'#define MAP {stage}\n'+prefix+offsets+'\n'+common+code+checks)
        subprocess.run(['g++','-std=c++11','-O2',str(source),'-o',str(binary)],check=True)
        subprocess.run([str(binary)],check=True)
