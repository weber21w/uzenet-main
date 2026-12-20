"""Exercise production seen-wall marking, clearing and snapshot invalidation."""
from pathlib import Path
import json, os, re, subprocess

root=Path(__file__).resolve().parents[1]; out=root/'build/seen-cache-test';out.mkdir(exist_ok=True)
text=(root/'Game/Map.c').read_text()
def function(name):
    start=re.search(r'(?m)^(?:static )?(?:void|uint16_t|bool) '+name+r'\(',text).start()
    brace=text.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]+'\n'
start=text.index('#if WOLF3D_SEEN_WALL_BITSET &&')
globals=text[start:text.index('#endif',start)+6]
prefix=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define MAP_SIZE 64
#define MAP_BUFFER_SIZE 16
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define WOLF3D_SEEN_WALL_BITSET 1
#define WOLF3D_SEEN_WALL_SPI 1
#define WOLF3D_SEEN_WALL_GRANULARITY 2
#define WOLF3D_SEEN_WALL_DIM 32
#define WOLF3D_SEEN_WALL_BYTES 128
#define WOLF3D_RENDER_BATCHING 1
#define WOLF_SPI_BANK_LEVEL 0
#define WOLF_SPI_SEEN_WALL_ADDR 0x9c00
#define WOLF_SPI_MAP_WINDOW_ADDR 0x9800
#define WOLF_SPI_PVS_BANK 8
#define WOLF_SPI_USER_SECTION_MAP_SEEN_CLEAR 0
#define WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_RD 1
#define WOLF_SPI_USER_SECTION_MAP_SEEN_MARK_WR 2
#define WOLF_SPI_USER_SECTION_MAP_SEEN_QUERY 3
#define WORLD_TO_CELL(x) ((x)>>5)
typedef struct {int8_t bufferZ;} Map;
static struct {struct {int16_t x,z;} player;Map map;} engine;
static uint8_t sBuffer[1024], Map_renderSnapshotActive;
static uint8_t ram[65536], expected[65536];
static unsigned reads,writes,cases;
static void WolfSpi_readEx(unsigned section,unsigned bank,unsigned address,void*dst,unsigned size){
 assert(address>=WOLF_SPI_SEEN_WALL_ADDR && address+size<=WOLF_SPI_SEEN_WALL_ADDR+128);
 assert(size==1);memcpy(dst,ram+address,size);if(section==1)reads++;
}
static void WolfSpi_writeEx(unsigned section,unsigned bank,unsigned address,const void*src,unsigned size){
 assert(address>=WOLF_SPI_SEEN_WALL_ADDR && address+size<=WOLF_SPI_SEEN_WALL_ADDR+128);
 assert(size==1);memcpy(ram+address,src,size);writes++;
}
static void WolfSpi_fillEx(unsigned section,unsigned bank,unsigned address,unsigned value,unsigned size){
 assert(address==WOLF_SPI_SEEN_WALL_ADDR && size==128);memset(ram+address,value,size);
}
/* Snapshot transfers are independent of the seen bitmap. Execute the actual
 * production entry point to test its cache invalidation, without PVS fixtures. */
static void WolfSpi_read(unsigned bank,unsigned address,void*dst,unsigned size){assert(size<=64);}
'''
names=('Map_seenWallBitIndex','Map_seenWallSpiAddr','Map_clearSeenWalls','Map_markSeenWall','Map_isWallSeen','Map_beginRenderSnapshot')
code=prefix+globals+'\n'+'\n'.join(function(n) for n in names)
code+=r'''
static void mark(Map *m,int x,int z){
 if(x>=0 && z>=0 && x<64 && z<64){
  unsigned bit=(z/2)*32+x/2;
  expected[WOLF_SPI_SEEN_WALL_ADDR+bit/8]|=1u<<(bit%8);
 }
 Map_markSeenWall(m,x,z);
 assert(!memcmp(ram,expected,sizeof(ram)));cases++;
}
static void clear(Map*m){
 Map_clearSeenWalls(m);memset(expected+WOLF_SPI_SEEN_WALL_ADDR,0,128);
 assert(!memcmp(ram,expected,sizeof(ram)));
}
static uint32_t seed=0x5319;
static uint32_t random32(void){seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed;}
int main(void){
 Map m={0};memset(ram,0xa5,sizeof(ram));memcpy(expected,ram,sizeof(ram));clear(&m);
 /* Both traversal orders, every map cell and repeated marks of one byte. */
 for(int order=0;order<2;order++){
  clear(&m);Map_beginRenderSnapshot();
  for(int outer=0;outer<64;outer++)for(int inner=0;inner<64;inner++){
   int x=order?outer:inner,z=order?inner:outer;
   mark(&m,x,z);unsigned before=reads;
   for(int repeat=0;repeat<4;repeat++)mark(&m,x,z);
   assert(reads-before==(MAP_SEEN_BYTE_CACHE?0:4));
   assert(Map_isWallSeen(&m,x,z));
  }
  for(unsigned i=0;i<128;i++)assert(ram[WOLF_SPI_SEEN_WALL_ADDR+i]==255);
 }
 for(unsigned step=0;step<10000;step++){
  if(step%97==0)clear(&m);
  if(step%31==0){
   /* Debug fixtures may restore the SPI bitmap between draws. */
   for(unsigned i=0;i<128;i++)ram[WOLF_SPI_SEEN_WALL_ADDR+i]=expected[WOLF_SPI_SEEN_WALL_ADDR+i]=(uint8_t)random32();
   Map_beginRenderSnapshot();
  }
  int x=(int)(random32()%96)-16,z=(int)(random32()%96)-16;
  mark(&m,x,z);
  if(x>=0 && z>=0 && x<64 && z<64){
   unsigned before=reads;mark(&m,x,z);assert(reads-before==(MAP_SEEN_BYTE_CACHE?0:1));
   assert(Map_isWallSeen(&m,x,z));
  }else assert(!Map_isWallSeen(&m,x,z));
 }
 /* Clear must invalidate a cached set bit, including the highest byte. */
 mark(&m,63,63);clear(&m);mark(&m,63,63);assert(Map_isWallSeen(&m,63,63));
 printf("{\"passed\":true,\"cache\":%u,\"cases\":%u,\"mark_reads\":%u,\"writes\":%u}\n",MAP_SEEN_BYTE_CACHE,cases,reads,writes);
 return 0;
}
'''
source=out/'seen.c';source.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
reports=[]
for reference in (False,True):
    exe=out/('reference.exe' if reference else 'cached.exe')
    flags=['-DWOLF3D_REFERENCE_SEEN_CACHE=1'] if reference else []
    subprocess.run([cc,'-std=c99','-O2',*flags,str(source),'-o',str(exe)],check=True)
    reports.append(json.loads(subprocess.check_output([str(exe)],text=True)))
assert reports[0]['cases']==reports[1]['cases'] and reports[0]['writes']==reports[1]['writes']
assert reports[0]['mark_reads']<reports[1]['mark_reads']
report=dict(passed=True,cached=reports[0],reference=reports[1])
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
