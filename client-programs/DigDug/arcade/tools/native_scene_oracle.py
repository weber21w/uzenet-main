"""Frozen display-list builder used only as a host oracle for direct rendering."""
import ctypes, subprocess, tempfile, re
from pathlib import Path
import sys
root=Path(__file__).resolve().parents[2]
sys.path.insert(0,str(root/'tools'))
from validate_graphics_contract import array_values
FIELDS=(('vram',1008),('arcade_game_state',54),('arcade_enemies',88),('arcade_rocks',18),('arcade_rock_popup',3),('arcade_popup',5),('arcade_life',4),('arcade_fruit',5),('arcade_intro',1),('arcade_demo',3))
def function(source,name):
    start=re.search(r'^(?:static )?(?:uint8_t \*|uint8_t |void )'+name+r'\(',source,re.M).start();opening=source.index('{',start);end=opening+1;depth=1
    while depth:
        depth+=(source[end]=='{')-(source[end]=='}');end+=1
    return source[start:end]+'\n'
def array(name,data):return 'const uint8_t '+name+'[]={'+','.join(map(str,data))+'};\n'
class SceneOracle:
    def __init__(self,direct=False,rotating=None):
        self.rotating=rotating
        self.directory=tempfile.TemporaryDirectory(prefix='digdug-scene-oracle-')
        d=Path(self.directory.name)
        old=(root/('arcade/game.c' if direct else 'arcade/game-128k/evidence-iter95/sources/arcade/game.c')).read_text()
        if not direct:
            # CPU1 $10AC..$10B6 chooses a distinct pair when bit4 is clear.
            old=old.replace(':((G(G_ANIM)>>1)&1u);',':(((G(G_ANIM)>>1)&1u)+((G(G_FLAGS)&16u)?0u:2u));')
            # CPU0 $2AA4 flashes Fygar CLUT $0C during fire warning/breath.
            old=old.replace(
                'else frame=(n<4u?(right?83:79):(right?94:89))+(e[E_SPRITE]&1u);',
                'else if(n>=4u && (e[E_FLAGS]&64u) && (e[E_TIMER]<4u || !(e[E_TIMER]&2u)))frame=right?96:91;\n    else frame=(n<4u?(right?83:79):(right?94:89))+(e[E_SPRITE]&1u);',
                1)
        if not direct:
            # Correct the frozen tutorial's known mirror/priority errors.
            # Independent linked pixel tests cover tip direction, whole-strip
            # mirroring and opaque player pixels over the native hose slots.
            start=old.index('static void DrawTutorial(void){')
            opening=old.index('{',start)+1
            hose=old.index('    for(uint8_t n=3;n<9',opening)
            enemies=old.index('    for(uint8_t n=1;n<3',hose)
            player_start=old.index('    uint8_t *player=',opening)
            setup=old[opening:player_start]
            player=old[player_start:hose]
            corrected=setup+"""
    for(uint8_t n=3;n<6;n++){
        uint8_t *p=arcade_enemies+n*5u;
        if(!p[2] || !p[3] || p[0]==50u)continue;
        uint8_t flags=((p[4]&2u)==0u),tip=(p[0]==54u?0u:2u);
        uint8_t halves[2]={tip,1u};
        for(uint8_t part=0;part<2;part++)
            TileSprite((int16_t)p[2]-17+part*8u,(uint16_t)p[3]+20u,
                ARCADE_HOSE_BASE+halves[part^flags],flags);
    }
"""+player+"""
    for(uint8_t n=6;n<9;n++){
        uint8_t *p=arcade_enemies+n*5u;
        if(p[2] && p[3] && p[0]>=44u && p[0]<=49u)
            Actor((int16_t)p[2]-17,(uint16_t)p[3]+16u,104u+p[0]-44u);
    }
"""
            old=old[:opening]+corrected+old[enemies:]
        # Published presentation coordinates replace draw arguments only.
        # The actual linked assembly advances/paints before logic; this
        # reference merely reads its captured result and never simulates it.
        player='    if(!(G(G_FLAGS)&128u) || G(G_ANIM)!=0x32u)Actor(G(G_X)-17u,y,frame+pose);'
        visual='''    if(arcade_intro==1u && G(G_ROUND)==1u && arcade_demo[1]<128u){
        uint8_t x=arcade_demo[0],ey=arcade_demo[1];
        Actor((int16_t)x-17,(uint16_t)ey+16,(x==113u?28u+((ey>>2)&1u):52u+((x>>2)&1u)));
    }else '''+player.strip()
        assert player in old
        old=old.replace(player,visual,1)
        # Allow the oracle to see every actor, even beyond the old64-entry cap.
        helpers=old[old.index('static void TileSprite('):old.index('static uint8_t Direction(')]
        helpers=helpers.replace('sprite_count>=64','sprite_count>=255').replace('sprite_count<64u','sprite_count<255u').replace('sprite_count<=60u','sprite_count<=251u')
        helpers+=old[old.index('static void __attribute__((noinline)) DrawEnemies'):old.index('static void __attribute__((noinline)) ArcadeInputFrame')]
        if not direct:
            helpers=helpers.replace('for(uint8_t n=0;n<8;n++){', 'for(uint8_t pass=0;pass<8;pass++){uint8_t n=(arcade_world_frame+pass)&7u;',1)
        code='''#include <stdint.h>
#include <string.h>
#include <assert.h>
#define PROGMEM
#define DD_GAME_HOST
#define pgm_read_byte(p) (*(const uint8_t*)(p))
#include "game_core.h"
#include "generated/game_assets.inc"
#include "generated/game_sprite_frames.inc"
#define G(n) arcade_game_state[n]
#define L(n) arcade_life[n]
uint8_t vram[1009],ram_tiles[1792],arcade_game_state[54],arcade_enemies[88],arcade_popup[5],arcade_life[4],arcade_fruit[5],arcade_intro,arcade_demo[3];
uint16_t arcade_world_frame;
uint8_t arcade_next_camera_y,arcade_camera_y,sprite_count;
struct {uint8_t x,y,tileIndex,flags;} sprites[255];
'''+array('sprite_frame_flags',array_values(root/'data/graphics/maps/generated.inc','sprite_frame_flags'))
        code+='uint8_t arcade_rocks[18],arcade_rock_popup[3];\n'
        source=(root/'arcade/rock_core.c').read_text()
        for name in ['Rock','ArcadeRockY','ArcadeRockFlags','ArcadeRockX','ArcadeRockTimer','ArcadeRockSprite']:code+=function(source,name)
        for file,names in {'game_core.c':['ArcadeRoundIndex','ArcadeSpawn'],'enemy_core.c':['ArcadeEnemyFireLength'],'combat_core.c':['ArcadeHarpoonCoordinate'],'fruit_core.c':['ArcadeFruitIndex'],'life_core.c':['ArcadeGameOverTextVisible']}.items():
            source=(root/'arcade'/file).read_text()
            for name in names:code+=function(source,name)
        if direct:
            at=old.index('#ifdef DD_GAME_PACKED_RAM');end=old.index('void ArcadeLifeSound(')
            code+='#define DD_GAME_PACKED_RAM\nuint8_t arcade_scene_count,arcade_rock_rom[6];uint16_t arcade_text_rom;\n'
            code+=old[at:end]
            code+='''void ArcadeBlitTile(uint8_t x,uint16_t y,uint8_t tile,uint8_t flags){
                uint8_t n=sprite_count++;sprites[n].x=x;sprites[n].y=y;
                sprites[n].tileIndex=tile;sprites[n].flags=flags|((y&256u)?8u:0u);
            }\n'''
        code+=helpers+'\nvoid scene(const uint8_t *input,uint8_t *output){const uint8_t *original=input;\n'
        for name,size in FIELDS:
            code+=f'memcpy(&{name},input,{size});input+={size};\n'
        code+='arcade_world_frame=*input;\n'
        if direct:code+='arcade_draw_closed=0;arcade_scene_count=0;\n'
        code+='sprite_count=0;if(arcade_intro&(FRONT_ENTRANCE|FRONT_TUTORIAL))DrawTutorial();else if(!(arcade_intro&(FRONT_BOOT|FRONT_TITLE|FRONT_CONTINUE)))DrawScene();output[0]=sprite_count;memcpy(output+1,sprites,sprite_count*4u);\n'
        if direct:
            code+='''for(uint8_t n=0;n<arcade_scene_count;n++){
                uint16_t saved=arcade_scene_restore[n],cell=saved&1023u;uint8_t tile=vram[cell];
                uint8_t *p=output+1+(sprite_count+n)*4u;uint16_t y=(cell/28u)*8u;
                p[0]=(cell%28u)*8u;p[1]=y;p[2]=(tile-128u)|((y&256u)?128u:0u);
                p[3]=140u+(saved>>10);
            }output[0]+=arcade_scene_count;\n'''
        if direct:code+='RestoreSceneTiles();assert(!memcmp(vram,original,1008));\n'
        code+='}\n'
        (d/'scene.c').write_text(code)
        subprocess.run(['cc','-shared','-fPIC','-O2','-std=c99','-ffunction-sections','-Wl,--gc-sections','-I'+str(root/'arcade'),str(d/'scene.c'),'-o',str(d/'scene.so')],check=True,capture_output=True)
        self.library=ctypes.CDLL(str(d/'scene.so'))
        self.library.scene.argtypes=[ctypes.c_char_p,ctypes.POINTER(ctypes.c_uint8)]
        self.library.scene.restype=None
    def descriptors(self,memory,symbols):
        memory=list(memory)*2
        if 'arcade_scene_restore' in symbols:
            count=memory[symbols['arcade_scene_count']&4095]
            at=symbols['arcade_scene_restore']&4095
            packed=symbols['ram_tiles']>symbols['palette'];stride=2 if packed else 3
            for n in reversed(range(count)):
                record=(symbols['arcade_scene_spill']&4095)+2*(n-28) if 'arcade_scene_spill' in symbols and n>=28 else at+stride*n
                saved=memory[record]+256*memory[record+1]
                cell=saved&1023 if packed else saved
                memory[(symbols['vram']&4095)+cell]=140+(saved>>10) if packed else memory[at+stride*n+2]
        data=b''.join(bytes(memory[(symbols[name]&4095):(symbols[name]&4095)+size]) for name,size in FIELDS)
        rotating=self.rotating if self.rotating is not None else 'DrawEnemiesRotating' in symbols
        first=memory[symbols['arcade_world_frame']&4095]&7 if rotating else 0
        data+=bytes([first])
        output=(ctypes.c_uint8*1021)();self.library.scene(data,output)
        return list(output[1:1+output[0]*4])
    def close(self):self.directory.cleanup()

_frozen_oracle=None
def current_descriptors(session):
    """Read old display lists or derive direct-build source order for test tools.

    Direct builds have no display list. These host-derived descriptors are
    an expectation; actual rendering must be checked with captured pixels.
    """
    global _frozen_oracle
    if 'ArcadeBlitTile' in session.symbols:
        if _frozen_oracle is None:_frozen_oracle=SceneOracle()
        return _frozen_oracle.descriptors(session.read('SRAM',0,4096),session.symbols)
    count=session.read_sram((session.symbols['ram_tiles']&4095)+1791,1)[0]
    return session.memory('sprites',count*4)
