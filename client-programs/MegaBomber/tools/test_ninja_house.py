#!/usr/bin/env python3
"""Validate NINJA's source bank/layout and execute its shared travel logic.

Requires g++. The host harness extracts the actual trap/hop functions and
supplies a logical tile-grid model for deterministic stage-state tests.
"""
from pathlib import Path
from PIL import Image
import re, subprocess, tempfile, sys
R=Path(__file__).resolve().parents[1]
logic=(R/'logic.h').read_text()
trap=logic[logic.index('#if MAP == 3 || MAP == 7\n/* TRAPDOOR'):logic.index('#if MAP == 26\n/* ANCIENT CASTLE')]
hop=logic[logic.index('#if MAP == 3 || MAP == 8\n/* FUNGII'):logic.index('void Map8HopRender(u8 p)')]+ '\n#endif\n'
off=(R/'data/graphics/map3/tileoffsets.inc').read_text()
special=[int(x,16) for x in re.findall(r'0x([0-9A-Fa-f]{2})',(R/'data/graphics/map3/specialtiles.inc').read_text())]
with Image.open(R/'data/graphics/map3/leveltiles.png') as image:
    source=image.convert('RGB')
    rgb_to_byte={(round((v&7)*255/7),round(((v>>3)&7)*255/7),round(((v>>6)&3)*255/3)):v for v in range(256)}
    expected=[]
    for slot in range(144,156):
        expected.extend(rgb_to_byte[source.getpixel(((slot&1)*8+x,(slot//2)*8+y))] for y in range(8) for x in range(8))
assert special==expected, 'Trampoline/closed/open must match exact source slots 144..155'
body=(R/'data/graphics/map3/map.inc').read_text().split('const char GameMaps[] PROGMEM = {',1)[1].split('};',1)[0]
cells=[x.strip() for x in body.replace('\n','').split(',') if x.strip()]
assert len(cells)==165 and cells.count('Q')==4 and cells.count('T')==1
assert [i for i,c in enumerate(cells) if c=='Q']==[2*15+2,2*15+12,8*15+2,8*15+12]
assert cells[5*15+7]=='T'
if '--assets-only' in sys.argv:
    print('PASS: exact NINJA source bank and symmetric trap/trampoline layout')
    sys.exit(0)
harness=r'''
#include <cstdint>
#include <cassert>
#include <cstring>
#include <cstdio>
using u8=uint8_t; using s8=int8_t; using u16=uint16_t; using s16=int16_t;
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#define MAX_PLAYERS 4
#define ARENA_START_X 0
#define ARENA_START_Y 0
#define ARENA_END_X 28
#define ARENA_END_Y 20
#define VRAM_TILES_H 30
#define RAM_TILES_COUNT 36
#define UP 1
#define DOWN 2
#define LEFT 4
#define RIGHT 8
#define MOVE 16
#define DYING 64
#define GHOST 128
#define PLAYER_SPEED_MASK 7
#define PLAYER_SPEED_MAX 5
#define PLAYER_BOMB_MASK 24
#define PLAYER_BOMB_SHIFT 3
#define PLAYER_BOMB_BONUS_MAX 3
#define BOOT 8
#define GLOVE 16
#define EX_SFX(...)
#define EX_SFX_NR(...)
#define TriggerFx(...)
struct Player {u8 x,y,state,attrb,attrb2,offset,frame,ftime,wait;};
Player mb_pl[MAX_PLAYERS]; u8 vram[660];
static u8 prand(){return 0;}
u8 GetMapTile(u8,u8);
void RestoreMapTile(u8,u8);
static bool IsSolid(u8 t){return t==BLOCK_START || t==WALL_START || (t>=BOMB_START && t<=BOMB_END);}
static bool IsBlock(u8 t){return t==BLOCK_START;}
static void SetTile(u8 x,u8 y,u8 t){assert(x<30 && y<22);vram[y*30+x]=t+36;}
static void SetMapTile(u8 x,u8 y,u8 t){for(u8 yy=0;yy<2;yy++) for(u8 xx=0;xx<2;xx++) SetTile(x+xx,y+yy,t+xx+yy*2);}
void Map8HopReset(void);
'''
checks=r'''
u8 GetMapTile(u8 x,u8 y){
    assert(x<30 && y<22); u8 t=vram[y*30+x]-36;
    if(Map6TrapRawTile(t) && Map6TrapContains(x,y)) return Map6TrapFloorSubTile(x,y);
    if(t>=NINJA_TRAMPOLINE_START && t<NINJA_TRAMPOLINE_START+4) return Map6TrapFloorSubTile(x,y);
    return t;
}
void RestoreMapTile(u8 x,u8 y){
    for(u8 yy=0;yy<2;yy++) for(u8 xx=0;xx<2;xx++) SetTile(x+xx,y+yy,Map6TrapUnderSubTile(x+xx,y+yy));
}
static void reset(){
    memset(mb_pl,0,sizeof mb_pl); memset(vram,36,sizeof vram);
    for(u8 p=0;p<4;p++){ mb_pl[p].x=0;mb_pl[p].y=0; trapdoor_phase[p]=0; trapdoor_frame[p]=0; }
    trapdoor_lock=0; Map8HopReset();
    for(u8 i=0;i<4;i++) SetMapTile(Map6TrapCoordX(i),Map6TrapCoordY(i),TRAPDOOR_CLOSED_START);
    SetMapTile(14,10,NINJA_TRAMPOLINE_START);
}
int main(){
    reset();
    // Closed/open frames stay inside the two authored door frames.
    for(u8 f=0;f<3;f++) assert(Map6TrapFrameBase(f)==(f?TRAPDOOR_OPEN1_START:TRAPDOOR_CLOSED_START));
    for(u8 i=0;i<4;i++){
        u8 x=Map6TrapCoordX(i),y=Map6TrapCoordY(i);
        assert(Map6TrapIndexAt(x,y)==i && Map6TrapIndexAt(x+1,y)==-1);
        for(u8 yy=0;yy<2;yy++) for(u8 xx=0;xx<2;xx++) assert(GetMapTile(x+xx,y+yy)<=FLOOR_END);
    }
    // Door artwork survives dynamic bomb/fire cleanup.
    SetMapTile(4,4,BOMB_START); Map6TrapDrawFrame(0,1);
    assert(GetMapTile(4,4)==BOMB_START);
    RestoreMapTile(4,4); assert(vram[4*30+4]-36==TRAPDOOR_OPEN1_START);
    SetMapTile(14,10,FIRE_START); RestoreMapTile(14,10);
    for(u8 q=0;q<4;q++) assert(vram[(10+q/2)*30+14+q%2]-36==NINJA_TRAMPOLINE_START+q);
    reset(); mb_pl[0].x=4;mb_pl[0].y=4; Map6TrapStart(0);
    assert(mb_pl[0].x==255 && Map6TrapPlayerActive(0));
    for(unsigned tick=0;tick<40 && Map6TrapPlayerActive(0);tick++) Map6TrapTickPlayer(0);
    assert(!Map6TrapPlayerActive(0) && Map6TrapIndexAt(mb_pl[0].x,mb_pl[0].y)>0);
    // All exits blocked: stay hidden, then finish once a destination clears.
    reset(); mb_pl[0].x=4;mb_pl[0].y=4; Map6TrapStart(0);
    for(u8 i=1;i<4;i++) SetMapTile(Map6TrapCoordX(i),Map6TrapCoordY(i),BOMB_START);
    for(unsigned tick=0;tick<40;tick++) Map6TrapTickPlayer(0);
    assert(Map6TrapPlayerActive(0) && mb_pl[0].x==255);
    RestoreMapTile(Map6TrapCoordX(1),Map6TrapCoordY(1));
    for(unsigned tick=0;tick<40 && Map6TrapPlayerActive(0);tick++) Map6TrapTickPlayer(0);
    assert(!Map6TrapPlayerActive(0) && mb_pl[0].x==Map6TrapCoordX(1));
    // Center trampoline automatically hops toward a clear landing.
    reset(); mb_pl[0].x=14;mb_pl[0].y=10;mb_pl[0].state=DOWN;
    assert(Map8HopTryStart(0) && Map8HopActive(0));
    for(unsigned tick=0;tick<FUNGUS_HOP_FRAMES;tick++) Map8HopTick(0);
    assert(!Map8HopActive(0) && mb_pl[0].x==14 && mb_pl[0].y==12);
    reset(); mb_pl[0].x=14;mb_pl[0].y=10;mb_pl[0].state=DOWN;
    SetMapTile(14,10,BOMB_START); assert(!Map8HopTryStart(0));
    RestoreMapTile(14,10); SetMapTile(14,12,WALL_START);
    assert(Map8HopTryStart(0));
    for(unsigned tick=0;tick<FUNGUS_HOP_FRAMES+FUNGUS_HOP_FAST_FRAMES;tick++) Map8HopTick(0);
    assert(!Map8HopActive(0) && mb_pl[0].y==14);
    reset(); mb_pl[0].x=14;mb_pl[0].y=10;mb_pl[0].state=DOWN;
    for(u8 y=12;y<=20;y+=2) SetMapTile(14,y,WALL_START);
    assert(!Map8HopTryStart(0));
    puts("PASS: exact NINJA source bank/layout; trap animation, teleport/blocked exits, underlays, trampoline takeoff/rebound/edge guards");
}
'''
with tempfile.TemporaryDirectory(prefix='mb-ninja-test-') as temp:
    temp=Path(temp); source_file=temp/'test.cpp'; binary=temp/'test'
    source_file.write_text('#define MAP 3\n'+off+'\n'+harness+'\n'+trap+'\n'+hop+'\n'+checks)
    subprocess.run(['g++','-std=c++11','-O2','-Wall','-Wextra',str(source_file),'-o',str(binary)],check=True)
    subprocess.run([str(binary)],check=True)
