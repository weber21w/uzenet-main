"""Check partial PVS transfers, actual traversal coverage and tile wrapping."""
from pathlib import Path
import json, os, re, subprocess

root=Path(__file__).resolve().parents[1];out=root/'build/map-access-test';out.mkdir(exist_ok=True)
mapcode=(root/'Game/Map.c').read_text();rendercode=(root/'Game/Renderer.c').read_text()
def function(text,name):
    start=re.search(r'(?m)^(?:static )?(?:void|uint8_t) '+name+r'\(',text).start()
    brace=text.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(text[end]=='{')-(text[end]=='}');end+=1
    return text[start:end]+'\n'
prefix=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define MAP_SIZE 64
#define MAP_BUFFER_SIZE 16
#define CELL_SIZE 32
#define DISPLAYWIDTH 128
#define WORLD_TO_CELL(x) ((x)>>5)
#define CELL_TO_WORLD(x) ((x)*32)
#define min(a,b) ((a)<(b)?(a):(b))
#define max(a,b) ((a)>(b)?(a):(b))
#define mabs(a) ((a)<0?-(a):(a))
#define WOLF3D_RENDER_BATCHING 1
#define MAP_SEEN_BYTE_CACHE 0
#define WOLF_SPI_BANK_LEVEL 0
#define WOLF_SPI_MAP_WINDOW_ADDR 0x9800
#define WOLF_SPI_PVS_BANK 32
#define MapRead_Horizontal 0
typedef struct {int8_t bufferX,bufferZ;uint8_t m_streamBuffer[32];} Map;
typedef struct {struct{int16_t x,z,rotCos,rotSin;}view;uint8_t wbuffer[128];} Renderer;
static struct {struct{int16_t x,z;}player;Map map;}engine;
static uint8_t ram[64][65536],sBuffer[1024],loaded[64],Map_renderSnapshotActive;
static unsigned reads,pvsBytes,visited,scenes;
static uint64_t digest=0;
static int16_t FixedMath_height(int16_t d){assert(d>0);return 3552/d;}
static void WolfMusic_serviceFrame(void){}
static void WolfSpi_read(unsigned bank,unsigned address,void* dst,unsigned size){
 assert(bank<64 && address+size<=65536 && size>0 && size<=64);reads++;
 memcpy(dst,ram[bank]+address,size);
 uintptr_t offset=(uintptr_t)dst-(uintptr_t)sBuffer;
 if(offset>=512 && offset<1024){
  assert(offset+size<=1024 && offset%8==0 && size%8==0);pvsBytes+=size;
  for(unsigned z=(offset-512)/8;z<(offset+size-512)/8;z++)loaded[z]=1;
 }
}
static uint8_t Renderer_potentiallyVisible(int8_t x,int8_t z){
 assert(x>=0 && x<64 && z>=0 && z<64 && loaded[(unsigned)z]);visited++;return 1;
}
static void Renderer_drawCell(Renderer*s,int8_t x,int8_t z){Renderer_potentiallyVisible(x,z);}
static void Renderer_drawTileCell(Renderer*s,int8_t x,int8_t z,uint8_t tile){assert(loaded[(unsigned)z]);}
static void Map_streamData(Map*m,uint8_t*dst,unsigned orientation,int8_t x,int8_t z,unsigned count){
 assert(x>=0 && x+count<=64 && z>=0 && z<64 && loaded[(unsigned)z] && count<=16);memset(dst,0,count*2);
}
'''
code=prefix+'\n'.join(function(mapcode,n) for n in ('Map_beginRenderSnapshot','Map_endRenderSnapshot','Map_getTileFast'))
code+=function(rendercode,'Renderer_drawBufferedCells')
code+=r'''
static void snapshot(unsigned region,unsigned bz){
 engine.player.x=(region%32)*64+16;engine.player.z=(region/32)*64+16;engine.map.bufferZ=bz;
 memset(sBuffer,0xa5,sizeof(sBuffer));memset(loaded,0,sizeof(loaded));reads=pvsBytes=0;
 Map_beginRenderSnapshot();assert(Map_renderSnapshotActive);
 unsigned top=bz<4?0:bz-4,bottom=bz+20>64?64:bz+20;
 unsigned bank=32+region/128,base=(region%128)*512;
#ifdef WOLF3D_REFERENCE_MAP_ACCESS
 assert(reads==12 && pvsBytes==512);
#else
 assert(reads==7 && pvsBytes==(bottom-top)*8);
#endif
 assert(!memcmp(sBuffer,ram[0]+0x9800,256));
 for(unsigned i=256;i<512;i++)assert(sBuffer[i]==0xa5);
 for(unsigned z=0;z<64;z++)for(unsigned x=0;x<8;x++){
  if(z>=top && z<bottom){
   assert(loaded[z] && sBuffer[512+z*8+x]==ram[bank][base+z*8+x]);
   digest=digest*33+sBuffer[512+z*8+x];
  }
#ifndef WOLF3D_REFERENCE_MAP_ACCESS
  else assert(!loaded[z] && sBuffer[512+z*8+x]==0xa5);
#endif
 }
}
int main(void){
 for(unsigned b=0;b<64;b++)for(unsigned a=0;a<65536;a++)ram[b][a]=(uint8_t)(a*17+(a>>8)*29+b*53);
 for(unsigned bz=0;bz<=48;bz++)for(unsigned region=0;region<1024;region++)snapshot(region,bz);
 uint64_t snapshotDigest=digest;
 /* Execute the production traversal. The read stub, rather than a copied
  * bounds formula, records which rows actually arrived from SPI. */
 const int16_t rotations[8][2]={{128,0},{90,90},{0,128},{-90,90},{-128,0},{-90,-90},{0,-128},{90,-90}};
 Renderer r;memset(&r,0,sizeof(r));
 for(unsigned bz=0;bz<=48;bz++)for(unsigned bx=0;bx<=48;bx++){
  snapshot(0,bz);engine.map.bufferX=bx;r.view.x=(bx+8)*32+16;r.view.z=(bz+8)*32+16;
  for(unsigned angle=0;angle<8;angle++){
   r.view.rotCos=rotations[angle][0];r.view.rotSin=rotations[angle][1];
   Renderer_drawBufferedCells(&r);scenes++;
  }
 }
 unsigned tiles=0;
 for(unsigned active=0;active<2;active++){
  Map_renderSnapshotActive=active;
  for(unsigned i=0;i<256;i++)sBuffer[i]=(uint8_t)(i*13+17);
  for(int z=-128;z<128;z++)for(int x=-128;x<128;x++){
   unsigned offset=(z&15)*16+(x&15);reads=0;
   uint8_t expected=active?sBuffer[offset]:ram[0][0x9800+offset];
   assert(Map_getTileFast(&engine.map,x,z)==expected && reads==(active?0:1));tiles++;
  }
 }
 Map_endRenderSnapshot();assert(!Map_renderSnapshotActive);
 printf("{\"passed\":true,\"snapshots\":50176,\"snapshot_digest\":\"%llu\",\"traversal_scenes\":%u,\"pvs_lookups_checked\":%u,\"tile_lookups\":%u}\n",(unsigned long long)snapshotDigest,scenes,visited,tiles);
 return 0;
}
'''
source=out/'map-access.c';source.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
reports=[]
for reference in (False,True):
    exe=out/('reference.exe' if reference else 'optimized.exe');flags=['-DWOLF3D_REFERENCE_MAP_ACCESS=1'] if reference else []
    subprocess.run([cc,'-std=c99','-O2',*flags,str(source),'-o',str(exe)],check=True)
    reports.append(json.loads(subprocess.check_output([str(exe)],text=True)))
assert reports[0]==reports[1]
report=dict(passed=True,optimized=reports[0],reference=reports[1],pvs_bytes_before=512,pvs_bytes_after=[160,192],pvs_transactions_before=8,pvs_transactions_after=3)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
