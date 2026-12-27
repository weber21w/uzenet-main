#!/usr/bin/env python3
"""Execute the actual sprite producer for stable priority order and saturation."""
from pathlib import Path
import subprocess,tempfile
from validate_graphics_contract import array_values
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
frames=array_values(root/'data/graphics/maps/spritemaps.inc','sprite_frames')
player=sorted(set(frames[:78*4])-{255})
enemies=sorted((set(frames[78*4:100*4])|set(frames[116*4:]))-{255})
assert not set(player)&set(enemies)
def function(name):
    start=source.index('void '+name+'(');brace=source.index('{',start);end=brace+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]
c=r'''
#include <stdint.h>
#include <assert.h>
#include <string.h>
#define MAX_SPRITES 64
#define SCREEN_TILES_H 30
#define SCREEN_TILES_V 26
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SPRITE_HORIZONTAL_LIMIT 240
typedef struct{uint8_t x,y,tileIndex,flags;} Sprite;
struct{Sprite list[64];uint32_t canary;} buffer;
#define sprites buffer.list
uint8_t sprite_count,sprite_priority_count;
'''+function('SetSprite')+function('ResetSprites')+('const uint8_t player[]={'+','.join(map(str,player))+'};\n')+('const uint8_t enemies[]={'+','.join(map(str,enemies))+'};\n')+r'''
int main(void){
    buffer.canary=0x12345678;sprite_count=64;sprite_priority_count=99;ResetSprites();
    assert(!sprite_count&&!sprite_priority_count);
    for(unsigned n=0;n<64;n++)assert(sprites[n].x==0); // reset needs no descriptor writes
    for(unsigned n=0;n<10;n++)SetSprite(8+n,16,100+n,1);
    const uint8_t danger[]={10,132,146,166};
    for(unsigned n=0;n<4;n++)SetSprite(32+n,24,danger[n],n&3);
    assert(sprite_count==14&&sprite_priority_count==4);
    for(unsigned n=0;n<4;n++)assert(sprites[n].tileIndex==danger[n]&&(sprites[n].flags&4));
    for(unsigned n=0;n<10;n++)assert(sprites[n+4].tileIndex==100+n&&sprites[n+4].flags==1);
    SetSprite(16,16,10,64); // bonus bank tile 10 must not be classified as player art
    assert(sprite_priority_count==4&&sprites[14].flags==64);
    SetSprite(8,201,132,0);SetSprite(8,207,132,0);
    assert(sprite_count==17&&sprite_priority_count==6&&sprites[4].y==201&&sprites[5].y==207);
    SetSprite(240,16,10,0);SetSprite(8,208,132,0);SetSprite(8,8,255,0);
    assert(sprite_count==17);
    ResetSprites();
    for(unsigned n=0;n<64;n++)SetSprite(8,16,100,0);
    SetSprite(16,24,132,0); // late falling rock evicts noncritical tail
    assert(sprite_count==64&&sprite_priority_count==1&&sprites[0].tileIndex==132);
    for(unsigned n=1;n<64;n++)assert(sprites[n].tileIndex==100);
    for(unsigned n=1;n<64;n++)SetSprite(16,24,146,0);
    assert(sprite_count==64&&sprite_priority_count==64);
    Sprite before[64];memcpy(before,sprites,sizeof before);
    SetSprite(32,32,166,0);SetSprite(32,32,100,0);
    assert(sprite_count==64&&!memcmp(before,sprites,sizeof before));
    assert(buffer.canary==0x12345678);
    ResetSprites();assert(!sprite_count&&!sprite_priority_count);
    for(unsigned n=0;n<sizeof player;n++){
        ResetSprites();SetSprite(8,8,player[n],0);
        assert(sprite_priority_count==1&&(sprites[0].flags&4));
    }
    for(unsigned n=0;n<sizeof enemies;n++){
        ResetSprites();SetSprite(8,8,enemies[n],0);
        assert(!sprite_priority_count&&!(sprites[0].flags&4));
    }
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'priority.c';exe=Path(folder)/'priority';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Sprite priorities: PASS (stable order, bank isolation, late hazards at capacity, bounds and reset)')
