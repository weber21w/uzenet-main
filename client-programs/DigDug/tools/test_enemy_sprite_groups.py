#!/usr/bin/env python3
"""Execute production emission for partial-body visibility at capacity."""
from pathlib import Path
import json, subprocess, tempfile
from validate_graphics_contract import array_values

root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
def function(name):
    start=source.index('void '+name+'(');brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <assert.h>
#include <string.h>
#define MAX_SPRITES 64
#define FIRST_LARGE_SPRITE_FRAME 116
#define SCREEN_TILES_V 26
#define TILE_HEIGHT 8
#define SPRITE_HORIZONTAL_LIMIT 240
#define SCREEN_TILES_H 30
#define TILE_WIDTH 8
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define PLAYER_LEFT 4
#define PLAYER_RIGHT 8
#define PLAYER_UP 1
#define PLAYER_DOWN 2
#define PLAYER_FEET_RIGHT 128
#define PLAYER_DYING 512
#define SPRITE_FLIP_X 1
#define SPRITE_FLIP_Y 2
#define FIRST_HARPOON_SPRITE 166
uint8_t p_x,p_y,p_harpoon_off;
uint16_t p_state;
struct Sprite {uint8_t x,y,tileIndex,flags;};
struct {struct Sprite list[64];uint32_t canary;} buffer;
#define sprites buffer.list
uint8_t sprite_count,sprite_priority_count;
'''
for name in ('sprite_frames','sprite_frame_flags'):
    values=array_values(root/'data/graphics/maps/generated.inc',name) if name=='sprite_frame_flags' else array_values(root/'data/graphics/maps/spritemaps.inc',name)
    c+='const uint8_t '+name+'[]={'+','.join(map(str,values))+'};\n'
c+=''.join(function(name) for name in ('SetSprite','ResetSprites','DrawMetaSprite','DrawBigMetaSprite','DrawHarpoon'))
c+=r'''
void groups(void){
    assert(sprite_count<=64&&sprite_priority_count<=sprite_count);
    for(unsigned n=0;n<sprite_count;n++)assert(!(sprites[n].flags&24));
    assert(buffer.canary==0x12345678);
}
void frame(uint8_t x,uint8_t y,uint8_t f){
    if(f<116)DrawMetaSprite(x,y,f);else DrawBigMetaSprite(x,y,f-116);
}
void check_frame(uint8_t x,uint8_t y,uint8_t f){
    unsigned width=f<116?2:3,offset=f<116?f*4:464+(f-116)*9,count=0;
    for(unsigned q=0;q<width*width;q++){
        uint8_t sx=x+(q%width)*8,sy=y+(q/width)*8,tile=sprite_frames[offset+q];
        if(tile==255||sx>=240||sy>=208)continue;
        assert(count<sprite_count);
        assert(sprites[count].x==sx&&sprites[count].y==sy);
        assert(sprites[count].tileIndex==tile&&sprites[count].flags==sprite_frame_flags[f]);
        count++;
    }
    assert(count==sprite_count);
}
int main(void){
    buffer.canary=0x12345678;
    const uint8_t coordinates[]={0,1,4,7,8,199,200,207,208,223,224,231,232,235,239,240,248,252,255};
    for(unsigned f=78;f<128;f++){
        if(f>=100&&f<116)continue;
        for(unsigned x=0;x<sizeof coordinates;x++)for(unsigned y=0;y<sizeof coordinates;y++){
            ResetSprites();frame(coordinates[x],coordinates[y],f);groups();check_frame(coordinates[x],coordinates[y],f);
        }
        ResetSprites();frame(16,16,f);unsigned complete=sprite_count;
        struct Sprite expected[9];memcpy(expected,sprites,complete*sizeof *expected);
        for(unsigned prefix=0;prefix<=64;prefix++){
            ResetSprites();for(unsigned n=0;n<prefix;n++)SetSprite(8,8,0,0);
            frame(16,16,f);groups();
            unsigned added=complete<64-prefix?complete:64-prefix;
            assert(sprite_count==prefix+added);
            assert(!memcmp(sprites+prefix,expected,added*sizeof *expected));
            for(unsigned n=0;n<12;n++){SetSprite(80,80,132,0);groups();}
        }
    }
    ResetSprites();for(unsigned n=0;n<60;n++)SetSprite(8,8,0,0);
    DrawMetaSprite(16,16,79);assert(sprite_count==64);
    SetSprite(80,80,132,0);assert(sprite_count==64&&sprite_priority_count==1);groups();
    // A late rock replaces one enemy tile, preserving its other three.
    for(unsigned n=0;n<3;n++)assert(sprites[61+n].tileIndex==100+n);
    // Emit the exact reference for the independent PowerShell crowd injector.
    for(unsigned sample=0;sample<64;sample++){
        unsigned phase=sample&7,rotation=(sample/8)&7;
        ResetSprites();
        if(rotation&1){
            frame(80,96+phase,32);p_x=80;p_y=96+phase;p_state=PLAYER_DOWN|PLAYER_FEET_RIGHT;
        }else{
            frame(80+phase,96,71);p_x=80+phase;p_y=96;p_state=PLAYER_RIGHT;
        }
        p_harpoon_off=48;DrawHarpoon();
        uint8_t actors[8][3]={{44+phase,76+phase,117},{16,32+phase,79},{80,16+phase,84},{128,48+phase,79},{144,96,90},{16+phase,128,89},{112,144+phase,94},{160,176+phase,90}};
        for(unsigned n=0;n<8;n++){unsigned a=(n+rotation)&7;frame(actors[a][0],actors[a][1],actors[a][2]);}
        frame(128,96,107);frame(112,96,108);frame(96,96,109);
        frame(16,64+phase,100);frame(128,128+phase,100);groups();
        printf("%u",sprite_count);
        for(unsigned n=0;n<sprite_count;n++)printf(" %u %u %u %u",sprites[n].x,sprites[n].y,sprites[n].tileIndex,sprites[n].flags);
        puts("");
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'groups.c';exe=Path(folder)/'groups';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    result=subprocess.run([str(exe)],text=True,capture_output=True,check=True)
fixtures=[]
for line in result.stdout.splitlines():
    values=list(map(int,line.split()));assert len(values)==1+values[0]*4
    fixtures.append(values[1:])
assert len(fixtures)==64
(root/'default/crowd-producer-reference.json').write_text(json.dumps(fixtures)+'\n')
print('Enemy visibility: PASS (exact clipped art, all 65 capacities, partial frames retained, late hazards, 64 production crowd lists)')
