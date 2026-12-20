"""Production wall projection with/without early depth rejection."""
from pathlib import Path
import os,subprocess
R=Path(__file__).resolve().parents[1];O=R/'build/adpcm'
s=(R/'Game/Renderer.c').read_text()
def function(name,start=0):
 a=s.index(name+'(',start);a=s.rfind('\n',0,a)+1;b=s.index('{',a);i=b+1;depth=1
 while depth:
  depth+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]+'\n'
code=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <math.h>
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
#define FIXED_TO_INT(x) ((x)>>7)
#define CELL_SIZE 32
#define NEAR_PLANE 111
#define CAMERA_SCALE 1
#define CLIP_PLANE 1
#define DISPLAYWIDTH 128
#define WOLF3D_WALL_SIDE_STIPPLE 1
#define WOLF3D_WALL_VERTICAL_FLAG 128
typedef struct {struct {int16_t x,z,rotCos,rotSin;} view; uint8_t wbuffer[128],u[128],texture[128];} Renderer;
void WolfAudio_service(void){}
void Renderer_storeWallColumn(Renderer*r,uint8_t x,uint8_t w,int8_t u,uint8_t t) {
 if(w>r->wbuffer[x]) {r->wbuffer[x]=w;r->u[x]=u;r->texture[x]=t;}
}
'''
code+=function('Renderer_clampWallWidth')+function('Renderer_advanceWallInterpolation')
start=s.index('void Renderer_drawWall_impl(')
fn=function('Renderer_drawWall_impl',start+10)
code+='#define WOLF3D_RENDER_BATCHING 1\n'+fn
code+='#undef WOLF3D_RENDER_BATCHING\n#define WOLF3D_RENDER_BATCHING 0\n'+fn.replace('Renderer_drawWall_impl','reference')
code+=r'''
int main(void) {
 srand(441);
 for(int n=0;n<100000;++n) {
  Renderer a={0},b;
  double angle=(rand()%256)*6.283185307/256;
  a.view.rotCos=round(cos(angle)*128);a.view.rotSin=round(sin(angle)*128);
  for(int x=0;x<128;++x) a.wbuffer[x]=(n%3==0)?rand()%256:(n%3==1?255:0);
  b=a;
  int x1=rand()%1024-512,z1=rand()%1024-512;
  int x2=x1+(n%2?32:0),z2=z1+(n%2?0:32);
  if(n%4<2) {int t=x1;x1=x2;x2=t;t=z1;z1=z2;z2=t;}
  Renderer_drawWall_impl(&a,x1,z1,x2,z2,7,0,15);
  reference(&b,x1,z1,x2,z2,7,0,15);
  assert(!memcmp(&a,&b,sizeof(a)));
 }
 puts("PASS: 100000 projected walls, clipping, depth ties, empty/full/random depth buffers");
}
'''
p=O/'test_wall_occlusion.c';p.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe' if os.name=='nt' else 'cc')
os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=O/'test_wall_occlusion.exe'
subprocess.run([cc,'-std=c99','-O2',str(p),'-lm','-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
