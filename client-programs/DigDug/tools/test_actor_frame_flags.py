#!/usr/bin/env python3
"""Compare every descriptor emitted by the actual actor draw functions to legacy maps."""
from pathlib import Path
import re,subprocess,tempfile
from validate_graphics_contract import array_values
root=Path(__file__).resolve().parents[1]
maps=root/'data/graphics/maps'
frames=array_values(maps/'spritemaps.inc','sprite_frames')
flags=array_values(maps/'spritemaps.inc','sprite_flags')
packed=array_values(maps/'generated.inc','sprite_frame_flags')
assert len(packed)==128
source=(root/'digdug.c').read_text()
def function(name):
    start=source.index('void '+name+'(')
    brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
c=r'''
#include <stdint.h>
#include <assert.h>
#define FIRST_LARGE_SPRITE_FRAME 116
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define MAX_SPRITES 64
struct {uint8_t x,y,tileIndex,flags;} sprites[9];
uint8_t sprite_count;
#define count sprite_count
#define actual ((uint8_t (*)[4])sprites)
void SetSprite(uint8_t x,uint8_t y,uint8_t t,uint8_t f){
    assert(count<9);actual[count][0]=x;actual[count][1]=y;actual[count][2]=t;actual[count++][3]=f;
}
'''
for name,values in [('sprite_frames',frames),('sprite_flags',flags),('sprite_frame_flags',packed)]:
    c+='const uint8_t '+name+'[]={'+','.join(map(str,values))+'};\n'
c+=function('DrawMetaSprite')+function('DrawBigMetaSprite')+r'''
int main(void){
    for(unsigned frame=0;frame<128;frame++){
        count=0;
        if(frame<116)DrawMetaSprite(8,16,frame);else DrawBigMetaSprite(8,16,frame-116);
        unsigned width=frame<116?2:3;
        unsigned offset=frame<116?frame*4:464+(frame-116)*9;
        assert(count==width*width);
        for(unsigned q=0;q<count;q++){
            assert(actual[q][0]==8+(q%width)*8 && actual[q][1]==16+(q/width)*8);
            assert(actual[q][2]==sprite_frames[offset+q]);
            assert(actual[q][3]==sprite_flags[offset+q]);
        }
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'actors.c';exe=Path(folder)/'actors';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Actor frame flags: PASS (128 frames, 572 original quadrant descriptors including exact flags)')
