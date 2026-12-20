"""Compare fixed-page HUD glyphs/numbers with the unchanged text renderer."""
from pathlib import Path
import json, os, re, subprocess

root=Path(__file__).resolve().parents[1];out=root/'build/hud-font-test';out.mkdir(exist_ok=True)
renderer=(root/'Game/Renderer.c').read_text()
def function(name):
    start=re.search(r'(?m)^(?:static(?: inline)? )?(?:void|uint8_t) '+name+r'\(',renderer).start()
    brace=renderer.index('{',start);depth=1;end=brace+1
    while depth:
        depth+=(renderer[end]=='{')-(renderer[end]=='}');end+=1
    return renderer[start:end]+'\n'
prefix=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define PLATFORM_UZEBOX_MODE23 1
#define FONT_WIDTH 3
#define FONT_HEIGHT 5
#define FIRST_FONT_GLYPH 32
#define FONT_GLYPH_BYTE_SIZE 2
#define WOLF3D_SBUFFER_X_OFFSET 0
#define WOLF3D_SBUFFER_Y_OFFSET 0
#define WOLF3D_SBUFFER_WIDTH 128
#define DISPLAYWIDTH 128
#define DISPLAYHEIGHT 64
#include "Data_Font.h"
typedef struct{uint8_t unused;} Renderer;
static uint8_t storage[2][1280],*sBuffer;
'''
names=('Renderer_physicalColour','Renderer_writePixelFast','Renderer_writePixelFastClipped',
       'Renderer_drawGlyphColour','Renderer_drawIntColour','Renderer_drawHudGlyph','Renderer_drawHudInt')
code=prefix+'\n'.join(function(n) for n in names)
code+=r'''
static uint8_t pattern[1280];
static void setup(void){memcpy(storage[0],pattern,sizeof(pattern));memcpy(storage[1],pattern,sizeof(pattern));}
static void check(void){
 assert(!memcmp(storage[0],storage[1],sizeof(storage[0])));
 assert(!memcmp(storage[0],pattern,128+896));
 assert(!memcmp(storage[0]+1152,pattern+1152,128));
 for(unsigned x=0;x<128;x++)assert((storage[0][128+896+x]&7)==(pattern[128+896+x]&7));
}
int main(void){
 Renderer r={0};unsigned glyphs=0,numbers=0;const uint8_t colors[]={0,1,2,255};
 for(unsigned i=0;i<sizeof(pattern);i++)pattern[i]=(uint8_t)(i*37+93);
 for(unsigned g=0;g<sizeof(Data_font)/2;g++)for(unsigned x=0;x<=124;x++)
  for(unsigned fg=0;fg<4;fg++)for(unsigned bg=0;bg<4;bg++){
   setup();sBuffer=storage[0]+128;Renderer_drawHudGlyph(&r,g,x,colors[fg],colors[bg]);
   sBuffer=storage[1]+128;Renderer_drawGlyphColour(&r,g,x,59,colors[fg],colors[bg]);check();glyphs++;
  }
 for(int val=-128;val<=127;val++)for(unsigned x=8;x<=124;x++)
  for(unsigned fg=0;fg<4;fg++)for(unsigned bg=0;bg<4;bg++){
   setup();sBuffer=storage[0]+128;Renderer_drawHudInt(&r,val,x,colors[fg],colors[bg]);
   sBuffer=storage[1]+128;Renderer_drawIntColour(&r,val,x,59,colors[fg],colors[bg]);check();numbers++;
  }
 printf("{\"passed\":true,\"glyph_cases\":%u,\"number_cases\":%u}\n",glyphs,numbers);return 0;
}
'''
source=out/'font.c';source.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
reports=[]
for invert in (0,1):
    exe=out/f'font-{invert}.exe'
    subprocess.run([cc,'-std=c99','-O2',f'-DWOLF3D_MODE23_INVERT_OUTPUT={invert}','-I'+str(root/'DataHeaders'),str(source),'-o',str(exe)],check=True)
    report=json.loads(subprocess.check_output([str(exe)],text=True));reports.append(dict(invert=invert,**report))
report=dict(passed=True,cases=sum(v['glyph_cases']+v['number_cases'] for v in reports),configurations=reports,outside_hud_bits_preserved=True,nonboolean_colors=True)
(out/'checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
