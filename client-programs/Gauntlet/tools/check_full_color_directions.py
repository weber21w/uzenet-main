"""Compare game-selected actor art to explicit native/atlas compass ordering."""
import json
import struct
from pathlib import Path
from emulator_calls import Calls, ROOT
from full_color_word_assets import OUT as ASSETS, LAYOUT as L, INDEX
from full_color_levels import level_variants
from full_color_words import ACTOR_STARTS

# Native S,SE,E,NE,N,NW,W,SW; source N,NE,E,SE,S,SW,W,NW.
# An explicit table keeps this oracle independent of the runtime arithmetic.
DIRECTIONS = (4,3,2,1,0,7,6,5)
GAME = ROOT/'build/full-color-256k/game'
OUT = ROOT/'build/full-color-256k/direction-check'


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    catalog = (ASSETS/'FCLEVEL.DAT').read_bytes()
    level = 9
    for n in range(354):
        number, variant, crc, at, size = INDEX.unpack_from(catalog, 16+n*INDEX.size)
        if number == level and not variant:
            scene = catalog[at+12:at+size]; break
    floor = scene[L['FC_WORD_INFO_OFFSET']+2]
    tx, ty = next((x,y) for y in range(1,22) for x in range(1,29)
                  if all(scene[(y+dy)*64+x+dx] == floor for dy in range(3) for dx in range(3)))
    x,y = tx*8,ty*8
    atlas = (ROOT/'build/full-color-256k/ATLAS4.DAT').read_bytes()
    palette = json.loads((ROOT/'build/full-color-256k/assets.json').read_text())['palette']
    samples = []
    with Calls(GAME, OUT/'emulator', spiram_pages_mode=4, rom_name='GAUNT256.UZE') as c:
        c.api.commands(['WRITE_MEM IO 95 0','WRITE_MEM IO 129 0'])
        assert c.call('SpiRamInitGetSize')[0] == 4
        c.write('SPIRAM', 131072, atlas)
        c.write('SPIRAM', 0, next(level_variants(level))[1])
        c.write('SPIRAM', L['FC_WORD_SCENE_BASE'], scene)
        c.write('SPIRAM', 15808, bytes(128)); c.write('SPIRAM', 96064, bytes(1024))
        c.write('SPIRAM', 120160, bytes(36)); c.write('SPIRAM',97088+0x39,bytes([128])*4)
        for name,value,size in (('s240_x',0,2),('s240_y',0,2),('player_px',x,2),('player_py',y,2),
                ('player_count',1,1),('view_player',0,1),('player_enabled',1,1),('player_class',3,1),
                ('player_health',0,2),('player_pose',0,1),('player_exit',0,1),('player_transition',0,1),
                ('dragon_scene',0,1),('s240_error',0,1),('join_notice',0,1),('monster_tick',0,2),('link_state',0,1)):
            c.put(name,value,size)
        c.write('SRAM',c.sym['shots'],bytes(12)); c.write('SRAM',c.sym['hero_background'],bytes(32))
        c.write('SRAM',c.sym['hero_background']+12,b'\x20')
        c.call('FullColorWordWorldRestore')
        def refresh():
            c.write('SRAM',c.sym['hero_background']+28,b'\0')
            c.call('FullColorWordSceneRefresh')
            assert not c.api.memory('SRAM',c.sym['s240_error'],1)[0]
        def pixels():
            packets=[];column=(x>>3)&31
            coarse=(int.from_bytes(c.api.memory('SRAM',c.sym['s240_x'],2),'little')>>3)&31
            if column<coarse:column+=32
            width=9 if x&7 else 6
            for row in range(16):
                packets.append(c.api.memory('SPIRAM',L['FC_WORD_VIEW_BASE']+((y+row)%200)*189+column*3,width))
            pages={page for packet in packets for at in range(0,width,3) for page in (packet[at]>>4,packet[at]&15)}
            tables={page:c.api.memory('SRAM',page*256,256) for page in pages}
            out=bytearray()
            for packet in packets:
                decoded=bytearray()
                for at in range(0,width,3):
                    page,left,right=packet[at:at+3]
                    decoded.extend(tables[page>>4][left:left+4]+tables[page&15][right:right+4])
                out.extend(decoded[x&7:(x&7)+16])
            return out
        refresh(); background=pixels()
        hits=0
        def verify(label,frame,warm=False):
            nonlocal hits
            refresh(); expected=background.copy()
            indices=[v for byte in atlas[frame*128:(frame+1)*128] for v in (byte>>4,byte&15)]
            for n,value in enumerate(indices):
                if value:expected[n]=palette[value]
            assert pixels()==expected, ('Actor facing pixels',label,frame)
            samples.append(label)
            if warm:
                c.api.commands(['PROFILE CLEAR','PROFILE ON'])
                refresh()
                c.api.command('PROFILE OFF')
                sample=c.api.command(f"READ_PROFILE {c.sym['fc_hero_cache_hit']//2} 1")['samples'][0]
                assert sample['cycles']>0,('Expected hero packet cache hit',label,sample)
                assert pixels()==expected,('Cached hero facing pixels',label,frame)
                hits+=1
        for hero,start in enumerate((396,433,470,507)):
            c.put('player_class',hero);c.put('player_health',820,2)
            for pose in range(24):
                c.put('player_pose',pose)
                verify(f'hero {hero} pose {pose}',start+(pose//8)*8+DIRECTIONS[pose&7],warm=True)
            c.put('player_health',0,2)
            for direction in range(8):
                c.write('SRAM',c.sym['shots'],struct.pack('<HHBB',x+6,y+6,direction,6))
                verify(f'hero {hero} shot {direction}',start+24+DIRECTIONS[direction])
            c.write('SRAM',c.sym['shots'],bytes(12))
        for direction in range(8):
            c.write('SPIRAM',120160,struct.pack('<HHBB',x+6,y+6,direction,6))
            verify(f'enemy shot {direction}',168+DIRECTIONS[direction])
        c.write('SPIRAM',120160,bytes(36))
        for kind,start in ACTOR_STARTS.items():
            for pose in range(16):
                c.write('SPIRAM',15808,bytes([kind]))
                c.write('SPIRAM',96064,struct.pack('<6BH',tx,ty,kind,pose&7,10,1+(4 if pose&8 else 0),0))
                verify(f'monster {kind} pose {pose}',start+(pose//8)*8+DIRECTIONS[pose&7])
        # A synthetic uniform floor makes every fine alignment cacheable,
        # including X511/0 and physical row199/0. Python atlas pixels remain
        # the oracle; the second redraw must execute the cache-hit branch.
        c.write('SPIRAM',15808,bytes(128));c.write('SPIRAM',96064,bytes(1024))
        c.write('SPIRAM',L['FC_WORD_SCENE_BASE'],bytes([floor])*3840)
        c.put('player_class',3)
        for camera_x,camera_y,hx,hy in ((0,0,32,16),(503,223,504,392)):
            c.put('s240_x',camera_x,2);c.put('s240_y',camera_y,2)
            c.put('player_health',0,2);c.write('SRAM',c.sym['hero_background']+31,b'\0')
            c.call('FullColorWordWorldRestore')
            for fy in range(8):
                for fx in range(8):
                    x,y=hx+fx,hy+fy
                    c.put('player_px',x,2);c.put('player_py',y,2)
                    c.put('player_health',0,2);refresh();background=pixels()
                    pose=(fx+fy*3)%24;c.put('player_pose',pose);c.put('player_health',820,2)
                    verify(f'cached fine alignment {camera_x}/{camera_y}/{fx}/{fy}',507+(pose//8)*8+DIRECTIONS[pose&7],warm=True)
        report=dict(passed=True,cases=len(samples),hero_cache_hits_verified=hits,native_to_atlas=DIRECTIONS,position=[x,y],
                    minimum_stack_guard=c.minimum_guard,samples=samples)
    (OUT/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))


if __name__=='__main__':main()
