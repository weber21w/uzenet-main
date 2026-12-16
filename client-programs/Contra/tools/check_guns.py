"""Check rotating-gun AI against original ROM execution and PPU graphics."""
import ctypes as C,hashlib,json,subprocess
from pathlib import Path
from gameplay_types import Game,Player,Bullet

ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/jungle'

def art_checks(folder='gun-reference',required=(3,4,5),locations='gun_events',closed_meta=3):
    assets=json.loads((OUT/'assets.json').read_text())
    payload=(OUT/'JUNGLE.DAT').read_bytes();level=(OUT/'LEVEL.4BPP').read_bytes()
    poses={int(c):i for c,i in assets['virtual_sprite_ids'].items()}
    def sprite(meta):
        d=assets['sprites'][poses[128+meta]]
        return payload[d['address']:d['address']+d['bytes']]
    # Every closed gun must exactly overlay its original map location.
    for trigger,y,attributes in assets[locations]:
        x=(trigger+240-16)//4;top=(y-32)//2
        expected=b''.join(level[(top+r)*832+x:(top+r)*832+x+8] for r in range(16))
        assert sprite(closed_meta+(attributes&1 if closed_meta==22 else 0))==expected,('Closed emplacement location',trigger)
    rom=(ROOT/'assets/Contra (USA).nes').read_bytes();verified=[]
    palette=(OUT/'reference/jungle.ppu').read_bytes()[0x3f00:0x3f10]
    for path in sorted((OUT/folder).glob('tile-*.ppu')):
        meta=int(path.stem.split('-')[1]);ppu=path.read_bytes()
        start=16+3*16384+0x3b1+meta*16;tiles=rom[start:start+16]
        # Locate the real four-by-four nametable write independently of the
        # camera/nametable state used by the controlled NES fixture.
        matches=[]
        for base in (0x2000,0x2400):
            for y in range(27):
                for x in range(29):
                    if all(ppu[base+(y+r)*32+x:base+(y+r)*32+x+4]==tiles[r*4:r*4+4] for r in range(4)):
                        matches.append((base,x,y))
        assert matches,('NES did not draw expected gun supertile',meta)
        base,x,y=matches[0];pixels=[]
        for py in range(0,32,2):
            row=[]
            for px in range(0,32,2):
                tx,ty=x+px//8,y+py//8;t=ppu[base+ty*32+tx]
                address=0x1000+t*16+py%8;shift=7-px%8
                value=((ppu[address]>>shift)&1)|(((ppu[address+8]>>shift)&1)<<1)
                attr=ppu[base+0x3c0+(ty//4)*8+tx//4]
                pal=(attr>>((ty%4//2)*4+(tx%4//2)*2))&3
                # Runtime assets use the fixed initial scene palette. The
                # NES may briefly flash color $26 to $06 after a hit.
                nes=palette[pal*4+value] if value else palette[0]
                row.append(assets['scene_nes_palette'][nes])
            pixels.extend((row[i]<<4)|row[i+1] for i in range(0,16,2))
        assert sprite(meta)==bytes(pixels),('Gun art differs from original PPU',meta)
        verified.append(meta)
    assert set(required)<=set(verified)
    return dict(closed_map_locations=len(assets[locations]),ppu_frames=verified,palette='Fixed initial scene palette; damage flashes excluded')

def main():
    subprocess.run(['python3',str(ROOT/'tools/capture_gun_reference.py')],check=True)
    target=OUT/'gun-host.so'
    subprocess.run(['cc','-std=c99','-shared','-fPIC','-O2','-Wall','-Wextra','-Werror','-DJUNGLE_HOST',
                    '-I'+str(ROOT/'src'),'-I'+str(OUT),str(ROOT/'src/gameplay.c'),'-o',str(target)],check=True)
    lib=C.CDLL(str(target));lib.JungleGameTick.argtypes=[C.c_uint8]
    g=Game.in_dll(lib,'jungle_game');trace=OUT/'gun-reference/trace.json'
    rows=json.loads(trace.read_text());types=[]
    for kind in range(4):
        lib.JungleGameInit();g.extra_event=10;g.event=3;g.sniper_event=7;g.gun_event=5
        e=g.enemies[0];e.x=192;e.y=160;e.state=1;e.vy=8;e.frame=3;e.attributes=32|kind
        shots=[];aims=set()
        for r in [v for v in rows if v['type']==kind]:
            g.camera=0;g.player=Player();g.player.x=r['px'];g.player.y=r['py'];g.player.invincible=255
            # Hold the native target at the same routine boundary without
            # exposing a test hook in firmware or changing the gun code.
            g.player.jump=0x81;g.player.vy=-35
            for i in range(14):g.bullets[i]=Bullet()
            if r['field']==901:e.x=20
            lib.JungleGameTick(0)
            if not r['routine']:
                assert e.state==0;continue
            actual=(e.turns+1,e.x,e.y,e.vx,e.timer,e.xf,e.yf,bool(e.attributes&64),e.frame)
            expected=(r['routine'],r['x'],r['y'],r['frame'],r['delay'],r['aim'],r['burst'],not bool(r['width']&128),r['tile'])
            assert actual==expected,('Gun state',kind,r['field'],actual,expected)
            bullets=[dict(vx=b.vx,vy=b.vy) for b in g.bullets if b.active==2]
            assert bullets==r['bullets'],('Gun shots',kind,r['field'],bullets,r['bullets'])
            if bullets:shots.append(dict(field=r['field'],**bullets[0]))
            aims.add(e.xf)
        assert shots and len(aims)>3
        types.append(dict(type=kind,fields=902,shots=shots,aims=sorted(aims),shutdown=True))
    report=dict(passed=True,reference='Unmodified US ROM code in controlled FCEUX RAM fixtures; standard rifle strength, free projectile slots and graphics queue',
                fields_compared=len(rows),trace_sha256=hashlib.sha256(trace.read_bytes()).hexdigest(),
                types=types,graphics=art_checks(),full_game_parity=False)
    (OUT/'gun-core-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
