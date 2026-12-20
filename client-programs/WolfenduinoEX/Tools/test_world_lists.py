"""Compare production combined scans with independent full-map list selection."""
from pathlib import Path
import os, re, subprocess
R=Path(__file__).resolve().parents[1]; O=R/'build/adpcm'
s=(R/'Game/World.c').read_text()
def function(name):
    a=s.index(name+'('); a=s.rfind('\n',0,a)+1
    b=s.index('{',a); i=b+1; depth=1
    while depth:
        depth+=(s[i]=='{')-(s[i]=='}');i+=1
    return s[a:i]+'\n'
h=(R/'Game/World.h').read_text()
code=r'''
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#define MAP_SIZE 64
#define WORLD_TO_CELL(x) ((x)/32)
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
#define WOLF_SPI_WORLD_ACTOR_CELL_ADDR 0
#define WOLF_SPI_WORLD_ITEM_CELL_ADDR 4096
#define WOLF_SPI_WORLD_DOOR_CELL_ADDR 8192
#define WOLF_SPI_USER_SECTION_WORLD_SCAN 0
#define WOLF_SPI_BANK_LEVEL 0
#define WOLF_SPI_WORLD_ROWS_ADDR 12288
#define WOLF_SPI_USER_SECTION_WORLD_CELL_WRITE 0
'''
code+='\n'.join(line for line in h.splitlines() if line.startswith('#define WORLD_'))+'\n'
code+=h[h.index('typedef struct World'):h.index('void World_init')]
code+=r'''
struct { World world; struct {int16_t x,z;} player,remotePlayer; uint8_t playerCount,remotePlayerActive; } engine;
uint8_t cells[12288+192]; unsigned bytes,reads;
void WolfSpi_readEx(int section,int bank,uint16_t addr,uint8_t* out,int len) {
 assert(addr+len<=sizeof(cells));memcpy(out,cells+addr,len);bytes+=len;++reads;
}
'''
code+='void WolfSpi_writeEx(int section,int bank,uint16_t addr,const uint8_t* in,int len) { assert(addr+len<=sizeof(cells));memcpy(cells+addr,in,len); }\n'
for name in ('World_cellOffset','World_rowFlagsAddr','World_validCell','World_writeCellMap','World_addUniqueSorted','World_scanSquareToList','World_buildFrameLists'):
    code+=function(name)
code+=r'''
void reference(uint8_t* out,uint8_t* count,int base,int radius,bool remote) {
 bool selected[256]={0};
 for(int z=0;z<64;++z) for(int x=0;x<64;++x) {
  bool near=abs(x-engine.player.x/32)<=radius && abs(z-engine.player.z/32)<=radius;
  if(remote && engine.playerCount>1 && engine.remotePlayerActive)
   near |= abs(x-engine.remotePlayer.x/32)<=radius && abs(z-engine.remotePlayer.z/32)<=radius;
  if(near) selected[cells[base+z*64+x]]=true;
 }
 if(base==8192) for(int i=0;i<engine.world.movingDoorCount;++i) selected[engine.world.movingDoorIds[i]]=true;
 *count=0;
 for(int id=0;id<255 && *count<32;++id) if(selected[id]) out[(*count)++]=id;
}
int main(void) {
 srand(721);
 for(int trial=0;trial<1000;++trial) {
  memset(&engine,0,sizeof(engine));
  memset(cells,255,12288);memset(cells+12288,0,192);
  for(unsigned i=0;i<12288;++i) if(rand()%8==0)
   World_writeCellMap((i/4096)*4096,i%64,(i%4096)/64,rand()%192);
  /* Remove/replace/move occupancy without clearing conservative row flags. */
  for(int i=0;i<100;++i)
   World_writeCellMap((rand()%3)*4096,rand()%64,rand()%64,(i%2)?255:rand()%192);
  engine.player.x=(rand()%64)*32;engine.player.z=(rand()%64)*32;
  engine.remotePlayer.x=(rand()%64)*32;engine.remotePlayer.z=(rand()%64)*32;
  engine.playerCount=1+trial%2;engine.remotePlayerActive=trial%3!=0;
  engine.world.movingDoorCount=trial%33;
  for(int i=0;i<engine.world.movingDoorCount;++i) engine.world.movingDoorIds[i]=rand()%64;
  World_buildFrameLists(&engine.world);
  uint8_t ids[32],count;
  reference(ids,&count,0,10,true);
  assert(count==engine.world.activeActorCount && !memcmp(ids,engine.world.activeActorIds,count));
  reference(ids,&count,0,14,false);
  assert(count==engine.world.renderActorCount && !memcmp(ids,engine.world.renderActorIds,count));
  reference(ids,&count,4096,14,false);
  assert(count==engine.world.activeItemCount && !memcmp(ids,engine.world.activeItemIds,count));
  reference(ids,&count,8192,14,false);
  assert(count==engine.world.activeDoorCount && !memcmp(ids,engine.world.activeDoorIds,count));
 }
 memset(&engine,0,sizeof(engine));engine.player.x=engine.player.z=32*32;
 engine.playerCount=1;reads=bytes=0;World_buildFrameLists(&engine.world);
 assert(reads<=90 && bytes<=2610);
 memset(cells,255,12288);memset(cells+12288,0,192);
 reads=bytes=0;World_buildFrameLists(&engine.world);
 assert(reads==3 && bytes==87);
 World_writeCellMap(0,32,32,7);
 World_buildFrameLists(&engine.world);assert(engine.world.activeActorCount==1);
 World_writeCellMap(0,32,32,255);
 World_writeCellMap(0,33,33,7); /* Move into a previously unmarked row. */
 assert(cells[12288+33]==1);
 World_writeCellMap(0,33,33,255);
 uint8_t saved[sizeof(cells)];memcpy(saved,cells,sizeof(cells));
 World_writeCellMap(0,-1,0,8);World_writeCellMap(8192,64,63,8);
 assert(!memcmp(saved,cells,sizeof(cells)));
 assert(cells[12288+32]==1); /* Stale presence is safe, not a false empty row. */
 World_buildFrameLists(&engine.world);assert(engine.world.activeActorCount==0);
 puts("PASS: 1000 world layouts, clipped map edges, overflow, duplicate IDs, moving doors and both players");
}
'''
p=O/'test_world_lists.c';p.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe' if os.name=='nt' else 'cc')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=O/'test_world_lists.exe'
subprocess.run([cc,'-std=c99','-O2',str(p),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
