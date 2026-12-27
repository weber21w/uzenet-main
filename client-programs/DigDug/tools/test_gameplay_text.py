#!/usr/bin/env python3
"""Check new glyph pixels and execute DDPrint's actual background text path."""
from pathlib import Path
import subprocess
import tempfile
from build_graphics_inc import extract_values
from validate_graphics_contract import asm_symbol_values
from mode13_sprite_atlas import read_indexed_png,EXTENDED_TO_STANDARD
root=Path(__file__).resolve().parents[1]
g=root/'data/graphics'
mapping=extract_values(g/'maps/generated.inc','game_font_tiles')
assert len(mapping)==26 and len(set(mapping))==26
assert all(0<=tile<124 for tile in mapping)
assert not set(mapping)&set(range(94,104))
tiles=asm_symbol_values(g/'generated_assets.S','game_tiles')
w,_,pixels=read_indexed_png(g/'ddtitle.png')
for n,letter in enumerate('ABCDEFGHIJKLMNOPQRSTUVWXYZ'):
    if letter in 'ROUNDPX': continue # Existing glyph source crops tested separately.
    actual=[]
    for byte in tiles[mapping[n]*32:(mapping[n]+1)*32]:
        pair=EXTENDED_TO_STANDARD[byte]; actual.extend((pair&15,pair>>4))
    expected=[3 if pixels[(8+y)*w+n*8+x]!=(0,0,0) else 0 for y in range(8) for x in range(8)]
    assert actual==expected,letter
source=(root/'digdug.c').read_text()
start=source.index('void DDPrint(uint8_t x, uint8_t y, const char *s){')
end=source.index('static void DDPrintTitleChar(',start)
function=source[start:end]
harness=r'''
#include <assert.h>
#include <stdint.h>
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#define GAME_GAMEPLAY_FONT_ACTIVE 4
#define GAME_DIGIT_TILE_BASE 94
#define GAME_DASH_TILE 118
uint8_t gameState=4,used,title_calls;
uint8_t game_font_tiles[26]={'''+','.join(map(str,mapping))+r'''};
uint8_t actual[40];
void SetTile(uint8_t x,uint8_t y,uint8_t tile){assert(x==used && y==13 && tile<128);actual[used++]=tile;}
void DDPrintTitleChar(uint8_t x,uint8_t y,uint8_t c){(void)x;(void)y;(void)c;title_calls++;}
'''+function+r'''
int main(void){
    DDPrint(0,13,"ABCDEFGHIJKLMNOPQRSTUVWXYZ-0123456789");
    assert(used==37 && title_calls==0);
    for(uint8_t n=0;n<26;n++)assert(actual[n]==game_font_tiles[n]);
    assert(actual[26]==118);
    for(uint8_t n=0;n<10;n++)assert(actual[27+n]==94+n);
    gameState=0; DDPrint(0,13,"A"); assert(title_calls==1);
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'text.c'; exe=Path(folder)/'text'
    path.write_text(harness)
    subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
assert 'PSTR("HI-")' in source and 'PSTR("SCORE")' in source and 'PSTR("PAUSE")' in source
print('Gameplay text: PASS (26 letters, source pixels, background-only DDPrint, digits, dash and title routing)')
