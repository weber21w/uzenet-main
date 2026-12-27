#!/usr/bin/env python3
"""Execute real player movement, partial terrain, snapshots and 7800 hose timing."""
from pathlib import Path
import re,subprocess,tempfile
from validate_graphics_contract import array_values
root=Path(__file__).resolve().parents[1]
source=(root/'digdug.c').read_text();header=(root/'dd_defines.h').read_text()
# Independent pinned-reference checks: solid -> notch is still closed;
# the half-entry transform opens the center and crosses DIGGER's score test.
native=(root/'tools/reference/7800/ARRAYS.S').read_text()
movement=(root/'tools/reference/7800/DDMOVE.S').read_text()
for name,value in (('DHFASTL','D5'),('DHFASTH','AA'),('DHSLOWL','52'),('DHSLOWH','52'),('DIGFAST','F7'),('DIGSLOW','5B')):
    assert re.search(r'^'+name+r'\s+EQU\s+\$'+value+r'\b',movement,re.M)
definitions=(root/'tools/reference/7800/DIGDEF.S').read_text()
assert re.search(r'^FULLDIRT\s+EQU\s+36\b',definitions,re.M)
def native_table(name):
    match=re.search(r'^'+name+r'\s+DB\s+([^;\n]+)',native,re.M);assert match,name
    return [int(value.strip()) for value in match[1].split(',')]
for entry,half in (('EAST1','EAST5'),('WEST1','WEST5'),('NORTH1','NORTH7'),('SOUTH1','SOUTH7')):
    notch=native_table(entry)[0]
    opened=native_table(half)[(notch-36)//2]
    assert notch>=36 and opened<30
masked=re.sub(r'/\*.*?\*/|//[^\n]*',lambda m:' '*len(m[0]),source,flags=re.S)
def function(name):
    match=re.search(r'^.*\b(?:void|bool|uint8_t)\s+'+name+r'\([^;\n]*\)\{',source,re.M)
    assert match,name
    brace=source.index('{',match.start());end=brace+1;depth=1
    while depth:
        assert end<len(source),name
        depth+=(masked[end]=='{')-(masked[end]=='}');end+=1
    return source[match.start():end]
macros='\n'.join(line for line in header.splitlines() if re.match(r'#define (PLAYER_|ENEMY_|ROCK_|HARPOON_|MAP_|MAX_ENEMIES|MAX_ACTIVE_ROCKS|GAME_|SET_HARPOON_TARGET)',line))+'\n'
c=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <string.h>
#define PROGMEM
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#define TILE_WIDTH 8
#define TILE_HEIGHT 8
#define SCREEN_TILES_V 26
#define ACTION_BTN 1
#define DIRECTIONAL_BTN 240
#define FIRST_ATTACK_FRAME 6
#define FIRST_PLAYER_DEATH_FRAME 8
#define NUM_PLAYER_DEATH_FRAMES 5
#define NUM_FRAMES_PER_PLAYER_DIRECTION_STATE 13
#define MUS_HURRY_UP 0
#define MUS_LAST_ENEMY 1
#define SFX_PUMP 0
#define SFX_POP 1
#define SFX_HARPOON_SHOT 2
#define SFX_PLAYER_HIT1 3
#define SFX_PLAYER_DYING1 4
uint8_t p_x,p_y,p_last_dir,p_harpoon_off,p_frame,p_ftime,p_fine,p_idle,p_hurry,p_round,gameState,padState,oldPadState,global_frame,p_pump_timer;
uint16_t p_state,score;
uint8_t e_x[8],e_y[8],e_state[8],e_attrb[8],e_frame[8],r_state[2],r_x[2],r_y[2],map[26][30],last_pose;
unsigned shots;
uint8_t GetTile(uint8_t x,uint8_t y){assert(x<24&&y<26);return map[y][x];}
uint8_t GetMetaTileSnapshotCode(uint8_t x,uint8_t y);
void SetTile(uint8_t x,uint8_t y,uint8_t tile){assert(x<24&&y<26);map[y][x]=tile;}
void AddScore(uint16_t n){score+=n;}
void DDTriggerFx(uint8_t n){shots+=n==SFX_HARPOON_SHOT;}
void CancelEnemyAttack(uint8_t e){(void)e;}
uint16_t GetEnemyPopScore(uint8_t e){(void)e;return 40;}
bool AnyActiveRocks(void){return false;}
void ResumeSong(void){}
void DDStopSong(void){}
void StopSong(void){}
void StartSong(uint8_t s){(void)s;}
void UpdateBonus(void){}
void DrawBonus(void){}
void DrawHarpoon(void){}
void DrawMetaSprite(uint8_t x,uint8_t y,uint8_t f){(void)x;(void)y;last_pose=f;}
'''+macros
tiles=array_values(root/'data/graphics/maps/tilemaps.inc','meta_tile_maps')
c+='const uint8_t meta_tile_maps[]={'+','.join(map(str,tiles))+'};\n'
start=source.index('static const uint8_t player_direction_table[16]')
c+=source[start:source.index('};',start)+2]
for name in ('NormalizeDepthTile','GetTileTerrain','IsRock','IsDirt','IsHDirtTunnel','IsVDirtTunnel','GameplayTerrainAt',
             'MapDepthOffsetFromMetaY','DrawMetaTileCell','DrawMetaTileMap','DrawMetaTileMapOffset',
             'GetMetaTileSnapshotCode','DrawSnapshotMetaTile','CarvePlayerTunnelCell',
             'GetPreferredPlayerDirection','PlayerMoveBlockedByRock','CheckSolidity','EnemyStateIsDead','CancelPlayerPump',
             'ApplyEnemyInflationPulse','GetHarpoonMaxReach','HarpoonHitsEnemy','AdvancePumpInput','UpdatePlayerHarpoon','PlayerIsDigging','MovePlayer','UpdatePlayer'):
    c+=function(name)+'\n'
c+=r'''
void reset(void){
    memset(map,0,sizeof map);memset(e_state,255,sizeof e_state);memset(e_attrb,0,sizeof e_attrb);memset(r_state,0,sizeof r_state);
    p_x=64;p_y=96;p_state=PLAYER_RIGHT;p_last_dir=8;p_harpoon_off=255;p_frame=p_ftime=0;
    p_fine=PLAYER_MOVE_PHASE_RESET;p_idle=p_hurry=p_round=0;padState=oldPadState=0;gameState=GAME_FIRST_TICK_REACHED;score=shots=0;
    p_pump_timer=0;
    e_state[6]=e_state[7]=ENEMY_MOVE_LEFT;e_x[6]=e_x[7]=176;e_y[6]=160;e_y[7]=176;
}
int main(void){
    const uint8_t dirs[]={PLAYER_RIGHT,PLAYER_LEFT,PLAYER_UP,PLAYER_DOWN};
    const uint8_t buttons[]={128,64,16,32};
    const uint8_t short_code[]={15,14,10,12},long_code[]={3,1,4,11};
    // Compare the compiled movement helper with literal 6502 rotates, including
    // every initial pair of phases, idle fields, axis changes and reversals.
    for(unsigned slow=0;slow<2;slow++)for(unsigned hp=0;hp<16;hp++)for(unsigned vp=0;vp<8;vp++){
        reset();uint16_t h=slow?0x5252:0xaad5;uint8_t v=slow?0x5b:0xf7;
        for(unsigned i=0;i<hp;i++)h=(h<<1)|(h>>15);
        for(unsigned i=0;i<vp;i++)v=(v<<1)|(v>>7);
        p_fine=hp|(vp<<4);unsigned seed=1+hp+vp*16,old=PLAYER_RIGHT;
        for(unsigned field=0;field<256;field++){
            seed=seed*1664525u+1013904223u;unsigned choice=(seed>>24)%5;
            p_x=80;p_y=96;p_state=old|(slow?PLAYER_DIGGING:0);p_last_dir=old;
            memset(map,0,sizeof map);
            if(slow)for(unsigned my=4;my<=6;my++)for(unsigned mx=4;mx<=6;mx++)DrawSnapshotMetaTile(mx,my,7);
            uint8_t phase=p_fine;
            if(choice==4){padState=0;UpdatePlayer();assert(p_fine==phase);continue;}
            unsigned dir=dirs[choice];bool horizontal=choice<2,due;
            if(horizontal){due=h&0x8000;h=(h<<1)|(h>>15);}
            else{due=v&0x80;v=(v<<1)|(v>>7);}
            bool reverse=dir==(old^(horizontal?12u:3u));
            MovePlayer(dir);
            assert((p_x!=80||p_y!=96)==(due||reverse));
            assert((uint16_t)((slow?0x5252u:0xaad5u) << (p_fine&15u) |
                   (uint16_t)(slow?0x5252u:0xaad5u) >> ((16u-(p_fine&15u))&15u))==h);
            uint8_t vphase=p_fine>>4,original=slow?0x5b:0xf7;
            assert((uint8_t)((original<<vphase)|(original>>((8u-vphase)&7u)))==v);
            if(due||reverse)old=dir;
            assert((p_state&PLAYER_DIRECTIONS)==old);
        }
    }
    // Native vertical steps map to 1,1,2 pixels and reverse without drift.
    for(unsigned d=2;d<4;d++){
        reset();p_x=80;p_y=96;p_state=dirs[d];unsigned count=0;
        for(unsigned field=0;count<12;field++){
            uint8_t before=p_y;MovePlayer(dirs[d]);if(p_y!=before)count++;
            assert(p_y==(d==2?96-(count*4+2)/3:96+count*4/3));
        }
        assert(p_y==(d==2?80:112));
    }
    // A two-pixel native step cannot pass through a rock on its second pixel.
    for(unsigned d=0;d<4;d++){
        reset();p_state=dirs[d];p_x=d==0?79:d==1?97:80;p_y=d==2?112:d==3?98:96;
        r_state[0]=ROCK_FALL_FRAME<<4;r_x[0]=d==0?96:80;r_y[0]=d==2?95:d==3?115:96;
        MovePlayer(dirs[d]);
        assert((d<2?p_x:p_y)==(d==0?80:d==1?96:d==2?111:99));
        assert(!(p_state&PLAYER_DIGGING));
    }
    // Stop at each real movement milestone, reverse, then resume. Check all
    // four soil colors, every facing and snapshot round-trips of partial art.
    for(unsigned depth=0;depth<4;depth++)for(unsigned d=0;d<4;d++){
        reset();uint8_t my=depth*3,mx=4;
        DrawSnapshotMetaTile(mx,my,7);p_state=dirs[d];
        for(unsigned progress=1;progress<=16;progress++){
            p_x=mx*16;p_y=16+my*16;
            if(d==0)p_x=p_x-16+progress;
            if(d==1)p_x=p_x+16-progress;
            if(d==2)p_y=p_y+16-progress;
            if(d==3)p_y=p_y-16+progress;
            CarvePlayerTunnelCell();
            unsigned expected=progress<2?7:progress<10?short_code[d]:progress<16?long_code[d]:(d<2?2:5);
            assert(GetMetaTileSnapshotCode(mx,my)==expected);
            bool closed=progress<10;
            for(unsigned q=0;q<4;q++)assert(GameplayTerrainAt(mx*16+(q&1)*8,16+my*16+(q>>1)*8)==closed);
            assert((CheckSolidity(mx*16-16,16+my*16)&3)==closed);
            assert(score==(progress<10?0:1));
            uint8_t before[4]={map[2+my*2][mx*2],map[2+my*2][mx*2+1],map[3+my*2][mx*2],map[3+my*2][mx*2+1]};
            DrawSnapshotMetaTile(mx,my,GetMetaTileSnapshotCode(mx,my));
            assert(map[2+my*2][mx*2]==before[0]&&map[2+my*2][mx*2+1]==before[1]);
            assert(map[3+my*2][mx*2]==before[2]&&map[3+my*2][mx*2+1]==before[3]);
        }
    }
    // INPUT -> NOPUMP -> EXTEND2 displays/collides on the button frame.
    // PUMPNUM 0..11 maps to offsets 4..48; frame twelve clears FREEZE.
    for(unsigned d=0;d<4;d++)for(unsigned feet=0;feet<2;feet++){
        reset();p_x=80;p_y=96;p_state=dirs[d]|(feet?PLAYER_FEET_RIGHT:0);padState=1;
        for(unsigned tick=1;tick<=12;tick++){
            UpdatePlayer();
            assert(shots==1);
            if(tick<12)assert(p_harpoon_off==tick*4&&(p_state&PLAYER_ATTACKING));
            else assert(p_harpoon_off==255&&!(p_state&(PLAYER_ATTACKING|PLAYER_DELAY_FRAME)));
            oldPadState=padState;
        }
        padState=buttons[d]|1;uint8_t before=d<2?p_x:p_y;UpdatePlayer();
        assert((d<2?p_x:p_y)!=before); // no extra nine/ten recovery fields
    }
    // On a shot input the current movement, not the previous facing, selects
    // direction. Existing vertical tunnels can fire with either foot pose.
    for(unsigned d=0;d<4;d++)for(unsigned feet=0;feet<2;feet++){
        reset();p_x=80;p_y=96;p_state=PLAYER_RIGHT|(feet?PLAYER_FEET_RIGHT:0);
        padState=buttons[d]|1;UpdatePlayer();
        assert((p_state&PLAYER_DIRECTIONS)==dirs[d]&&(p_state&PLAYER_ATTACKING));
        assert(p_harpoon_off==4&&shots==1);
        uint8_t x=p_x,y=p_y;oldPadState=padState;UpdatePlayer();assert(p_x==x&&p_y==y);
    }
    // Independent scaled PCOLL window: 6 native X units and 8 native Y units.
    // Sweep moving monsters through every edge, including exact X alignment.
    for(unsigned d=0;d<4;d++)for(unsigned feet=0;feet<2;feet++)for(unsigned n=0;n<12;n++){
        reset();p_state=dirs[d]|(feet?PLAYER_FEET_RIGHT:0);p_x=80;p_y=96;p_harpoon_off=(n+1)*4;
        for(int x=10;x<150;x++)for(int y=20;y<180;y++){
            int dx=x-80,dy=y-96;
            bool native;
            if(d==0)native=dx>=4*(int)n+2&&dx<4*(int)n+14&&dy>=-5&&dy<=5;
            else if(d==1)native=dx>=-4*(int)n-14&&dx<-4*(int)n-2&&dy>=-5&&dy<=5;
            else if(d==2)native=dx>=-6&&dx<6&&dy>=-4*(int)n-14&&dy<=-4*(int)n-4;
            else native=dx>=-6&&dx<6&&dy>=4*(int)n+2&&dy<=4*(int)n+12;
            e_x[0]=x;e_y[0]=y;assert(HarpoonHitsEnemy(0)==native);
        }
    }
    // Actual launch and latch in all directions, including a monster moving
    // vertically along the same X coordinate. The collision must inflate it.
    for(unsigned d=0;d<4;d++)for(unsigned feet=0;feet<2;feet++){
        reset();p_x=80;p_y=96;p_state=dirs[d]|(feet?PLAYER_FEET_RIGHT:0);padState=buttons[d]|1;
        e_state[0]=ENEMY_MOVE_DOWN;e_x[0]=d==0?112:d==1?48:80;e_y[0]=d==2?64:d==3?128:96;
        for(unsigned tick=0;tick<10&&!(p_state&PLAYER_PUMPING);tick++){
            UpdatePlayer();oldPadState=padState;
        }
        assert((p_state&PLAYER_PUMPING)&&(e_attrb[0]&3)==1&&HARPOON_TARGET()==0);
    }
    // Cutting fresh dirt still rejects a pump, as the reference NOPUMP does.
    reset();DrawSnapshotMetaTile(5,5,7);padState=128|1;UpdatePlayer();
    assert(p_x==66&&(p_state&PLAYER_DIGGING)&&!(p_state&PLAYER_ATTACKING)&&shots==0);
    assert(p_fine==PLAYER_MOVE_PHASE_RESET); // FINMOV1 installs the slow seeds.
    oldPadState=padState;padState=128;UpdatePlayer();assert(p_x==66&&p_fine==1);
    for(unsigned tick=0;tick<40&&p_x<80;tick++){oldPadState=padState;padState=128;UpdatePlayer();}
    assert(p_x>=80&&GetMetaTileSnapshotCode(5,5)==2&&score==1);
    // Backing out preserves the unfinished cap and never awards it twice.
    reset();DrawSnapshotMetaTile(4,5,2);DrawSnapshotMetaTile(5,5,7);
    p_x=70;p_state=PLAYER_RIGHT|PLAYER_DIGGING;CarvePlayerTunnelCell();
    assert(GetMetaTileSnapshotCode(5,5)==15&&score==0);
    padState=64;UpdatePlayer();assert(p_x==68&&GetMetaTileSnapshotCode(5,5)==15);
    oldPadState=padState;padState=128;UpdatePlayer();assert(GetMetaTileSnapshotCode(5,5)==15&&score==0);
    p_x=74;p_state=PLAYER_RIGHT;CarvePlayerTunnelCell();assert(score==1);
    CarvePlayerTunnelCell();assert(score==1);
    // Existing open end-caps must not suppress shots as fresh digging.
    const uint8_t caps[]={3,1,4,11};
    for(unsigned d=0;d<4;d++){
        reset();DrawSnapshotMetaTile(5,5,caps[d]);p_state=dirs[d];
        p_x=d==0?65:d==1?95:80;p_y=d==2?111:d==3?81:96;
        assert(!PlayerIsDigging(dirs[d]));
        padState=buttons[d]|1;UpdatePlayer();assert(p_state&PLAYER_ATTACKING);
    }
    // PCOLL's descending slot order decides overlapping targets.
    reset();padState=1;e_state[0]=e_state[3]=ENEMY_MOVE_LEFT;
    e_x[0]=e_x[3]=68;e_y[0]=e_y[3]=96;UpdatePlayer();assert(HARPOON_TARGET()==3);
    reset();for(unsigned y=176;y<192;y++)assert(!(CheckSolidity(32,y)&0x30));
    assert((CheckSolidity(32,192)&0x30)==0x20); // finish the last grid cell
}
'''
with tempfile.TemporaryDirectory() as folder:
    path=Path(folder)/'parity.c';exe=Path(folder)/'parity';path.write_text(c)
    subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-fsanitize=undefined',str(path),'-o',str(exe)],check=True)
    subprocess.run([str(exe)],check=True)
print('Dig/harpoon parity: PASS (partial stages/depths/snapshots, same-frame launch, 12-step extension, vertical lanes, moving shots and no recovery stall)')
