"""Compare production cached lists with unconditional rebuilds after mutations."""
from pathlib import Path
import os,subprocess

root=Path(__file__).resolve().parents[1];out=root/'build/adpcm'
world=(root/'Game/World.c').read_text()
def function(name):
    start=world.index(name+'(');start=world.rfind('\n',0,start)+1
    brace=world.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(world[end]=='{')-(world[end]=='}');end+=1
    return world[start:end]+'\n'
header=(root/'Game/World.h').read_text()
structure=header[header.index('typedef struct World'):header.index('} World;')+len('} World;')]
prefix=r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include "WorldFrameCache.h"
#define MAP_SIZE 64
#define WORLD_TO_CELL(x) ((x)>>5)
#define WORLD_NONE_ID 255
#define WORLD_ACTIVE_RADIUS 10
#define WORLD_RENDER_RADIUS 14
#define WORLD_ACTIVE_ACTORS 32
#define WORLD_ACTIVE_ITEMS 32
#define WORLD_ACTIVE_DOORS 32
#define WOLF_SPI_BANK_LEVEL 0
#define WOLF_SPI_WORLD_ACTOR_CELL_ADDR 0x6000
#define WOLF_SPI_WORLD_ITEM_CELL_ADDR 0x7000
#define WOLF_SPI_WORLD_DOOR_CELL_ADDR 0x8000
#define WOLF_SPI_WORLD_ROWS_ADDR 0xb000
#define WOLF_SPI_USER_SECTION_WORLD_CELL_WRITE 0
#define WOLF_SPI_USER_SECTION_WORLD_SCAN 0
WORLD_STRUCT
static struct {
 World world;
 struct {int16_t x,z;} player,remotePlayer;
 uint8_t playerCount,remotePlayerActive;
} engine;
static WorldFrameCache World_frameCache;
static uint8_t ram[65536];
static unsigned reads;
static void WolfSpi_readEx(unsigned section,unsigned bank,unsigned address,void*data,unsigned size){
 assert(address+size<=sizeof(ram));memcpy(data,ram+address,size);reads++;
}
static void WolfSpi_writeEx(unsigned section,unsigned bank,unsigned address,const void*data,unsigned size){
 assert(address+size<=sizeof(ram));memcpy(ram+address,data,size);
}
typedef struct {uint8_t x,z,originX,originZ,open,state,type,texture;} Door;
#define DoorType_None 0
#define DoorState_Idle 0
static Door doors[64];
static void World_readDoor(uint8_t id,Door*door){*door=doors[id&63];}
static void World_writeDoor(uint8_t id,const Door*door){doors[id&63]=*door;}
static void Door_update(Door*door){
 if(door->state==2 && door->x<63)door->x++;
 if(++door->open>=3)door->state=DoorState_Idle;
}
'''.replace('WORLD_STRUCT',structure)
names=('World_invalidateFrameLists','World_cellOffset','World_validCell','World_rowFlagsAddr',
       'World_writeCellMap','World_addUniqueSorted','World_addMovingDoor','World_scanSquareToList',
       'World_init','World_updateDoors')
code=prefix+'\n'.join(function(name) for name in names)
build=function('World_buildFrameLists')
code+='\n#define WOLF3D_REFERENCE_WORLD_CACHE 1\n#define World_buildFrameLists World_rebuildReference\n'+build
code+='\n#undef World_buildFrameLists\n#undef WOLF3D_REFERENCE_WORLD_CACHE\n'+build
code+=r'''
static uint32_t randomState=7;
static unsigned comparisons;
static unsigned nextRandom(void){randomState=randomState*1664525u+1013904223u;return randomState>>16;}
static void compare(void){
 World before=engine.world;
 WorldFrameCache cache=World_frameCache;
 World_rebuildReference(&engine.world);
 World expected=engine.world;
 engine.world=before;World_frameCache=cache;
 World_buildFrameLists(&engine.world);
 assert(!memcmp(&engine.world,&expected,sizeof(World)));
 reads=0;World_buildFrameLists(&engine.world);
 assert(reads==0);assert(!memcmp(&engine.world,&expected,sizeof(World)));
 comparisons++;
}
int main(void){
 memset(ram,255,sizeof(ram));memset(ram+WOLF_SPI_WORLD_ROWS_ADDR,0,192);
 World_init(&engine.world);engine.playerCount=1;
 engine.player.x=engine.player.z=32*32;
 assert(sizeof(WorldFrameCache)==5);
 compare();
 // An idle moving door outside P1's view must disappear from the union.
 doors[63]=(Door){0,0,0,0,0,DoorState_Idle,1,0};
 World_addMovingDoor(&engine.world,63);compare();
 World_updateDoors(&engine.world);compare();
 // P2 activation changes the active union without changing P1's camera.
 World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR,0,0,5);compare();
 engine.playerCount=2;engine.remotePlayerActive=1;compare();
 engine.remotePlayerActive=0;compare();
 for(unsigned step=0;step<10000;step++){
  unsigned x=nextRandom()%64,z=nextRandom()%64,id=nextRandom()%256;
  switch(step%13){
   case 0:break;
   case 1:World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR,x,z,id);break;
   case 2:World_writeCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR,x,z,id);break;
   case 3:World_writeCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR,x,z,id);break;
   case 4:engine.player.x=(engine.player.x&~31)|(nextRandom()&31);break;
   case 5:engine.player.x=x*32;engine.player.z=z*32;break;
   case 6:engine.playerCount=2;engine.remotePlayerActive^=1;break;
   case 7:engine.remotePlayer.x=x*32;engine.remotePlayer.z=z*32;break;
   case 8:
    id%=64;doors[id]=(Door){x,z,x,z,0,(nextRandom()%2)+1,1,0};
    World_addMovingDoor(&engine.world,id);break;
   case 9:World_updateDoors(&engine.world);break;
   case 10:World_init(&engine.world);break;
   case 11:
    for(unsigned n=0;n<64;n++){
     World_writeCellMap(WOLF_SPI_WORLD_ACTOR_CELL_ADDR,n,engine.player.z>>5,(n*7+step)%255);
     World_writeCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR,n,engine.player.z>>5,(n*11+step)%255);
    }break;
   case 12:
    World_writeCellMap(WOLF_SPI_WORLD_ITEM_CELL_ADDR,x,z,255);
    World_writeCellMap(WOLF_SPI_WORLD_DOOR_CELL_ADDR,-1,z,id);break;
  }
  compare();
 }
 printf("{\"passed\":true,\"comparisons\":%u,\"mutation_steps\":10000,\"unchanged_reuses\":%u}\n",comparisons,comparisons);
}
'''
source=out/'test_world_cache.c';source.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=out/'test_world_cache.exe'
subprocess.run([cc,'-std=c99','-O2','-Wall','-I'+str(root/'Game'),str(source),'-o',str(exe)],check=True)
result=subprocess.run([str(exe)],check=True,text=True,capture_output=True)
(out/'world-cache-unit-checks.json').write_text(result.stdout)
print(result.stdout,end='')
