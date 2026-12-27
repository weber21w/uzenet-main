#!/usr/bin/env python3
"""Execute the intro's actual timeline and verify walk, hose, pump and burst."""
from pathlib import Path
import subprocess,tempfile
from build_graphics_inc import extract_values
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text()
function=source[source.index('void UzeboxLogo(){'):source.index('void DDSetVram(')]
tiles=extract_values(root/'data/graphics/maps/generated.inc','ulogo_map')
c=r'''
#include <stdint.h>
#include <assert.h>
#define GAME_GAMEPLAY_FONT_ACTIVE 1
#define GAME_DEMO_PLAYING 2
#define PLAYER_RIGHT 8
#define PLAYER_ATTACKING 256
#define FIRST_PLAYER_RIGHT_FRAME 65
#define FIRST_ATTACK_FRAME 6
#define PLAYER_PUMP_DOWN_FRAME 4
#define SFX_POP 1
#define SFX_PUMP 2
#define SFX_UZEBOX_KLING1 3
#define pgm_read_byte(p) (*(const uint8_t*)(p))
uint8_t gameState=3,p_x,p_y,p_harpoon_off,title_palette[16],ulogo_tiles[1];
uint16_t p_state;
unsigned tick,draws,writes,hoses,effects[4];
void SetTileTable(void*p){(void)p;}
void SetPalette(void*p,unsigned n){(void)p;assert(n==16);}
void DDClearVram(void){}
void DDWaitVsync(uint8_t n){assert(n==1);tick=draws;}
void ResetSprites(void){}
void DDTriggerFx(uint8_t n){effects[n]++;}
'''+ 'const uint8_t ulogo_map[]={'+','.join(map(str,tiles))+'};'+r'''
void SetTile(uint8_t x,uint8_t y,uint8_t tile){
    if(tick>=184){assert(tick<208&&x<30&&y<26&&tile<89);writes++;return;}
    assert(x>=10&&x<19&&y>=11&&y<14);
    unsigned stage=tick<112?0:tick<136?1:tick<160?2:3;
    assert(tile==ulogo_map[2+stage*27+(y-11)*9+x-10]);writes++;
}
void DrawHarpoon(void){
    assert(tick>=100&&tick<184&&p_x==56);
    assert(p_state==(PLAYER_RIGHT|PLAYER_ATTACKING));
    assert(p_harpoon_off==(tick<112?8+(tick-99)*2:32));
    /* Logo's first nonblank column is x=96; full extension reaches it. */
    if(tick>=111)assert(p_x+8+p_harpoon_off==96);
    hoses++;
}
void DrawMetaSprite(uint8_t x,uint8_t y,uint8_t f){
    assert(x==(tick<56?tick+1:56)&&y==92);
    unsigned pose=tick<56?((tick>>2)&1):tick<100||tick>=184?0:tick<112?6:4+(((tick-112)/12)&1);
    assert(f==65+pose);draws++;
}
'''+function+r'''
int main(void){UzeboxLogo();assert(draws==244&&writes==270&&hoses==84);
    assert(effects[1]==1&&effects[2]==3&&effects[3]==1);
    assert(gameState==0&&p_state==0&&p_harpoon_off==255);
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'logo.c';exe=Path(folder)/'logo';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Logo sequence: PASS (244 frames, walk to range, extending hose, pump poses, all four logo stages)')
