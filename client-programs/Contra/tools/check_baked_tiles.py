"""Check opaque tile baking against the original object-composition oracle."""
import ctypes as C, hashlib, json, os, re, shutil, socket, subprocess, time
from pathlib import Path
from emulator_api import Api
from gameplay_types import Game
from streaming_oracle import background

R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
FIRST=int(re.search(r'OPAQUE_SPRITE_FIRST (\d+)',(O/'sprites.h').read_text())[1])


def main():
    sprites=json.loads((O/'assets.json').read_text())['sprites']
    assert all((s['width'],s['height'],s['offset'])==(16,16,sprites[FIRST]['offset']+i*128)
               for i,s in enumerate(sprites[FIRST:]))
    sym={p[-1]:int(p[0],16) for line in (O/'CONTRA.sym').read_text().splitlines()
         if len(p:=line.split())==3}
    d=O/'baked-tiles';d.mkdir(exist_ok=True)
    shutil.copy2(R/'build/jungle/direct/CONTRA.UZE',d/'CONTRA.UZE')
    (d/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
    exe=Path(os.environ.get('CONTRA_NET_EMULATOR',str(O/'emulator-net/cuzebox')))
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    with (d/'log.txt').open('w') as log:
        proc=subprocess.Popen([str(exe),'--headless','--paused','--unthrottled',
            '--api-port',str(port),'--data-dir',str(d/'user-data'),str(d/'CONTRA.UZE')],
            cwd=d,env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},
            stdout=log,stderr=log)
        try:
            for _ in range(200):
                try:a=Api(port);break
                except OSError:assert proc.poll() is None;time.sleep(.05)
            else:raise TimeoutError('Emulator startup')
            def read(n,k=1):return int.from_bytes(a.memory('SRAM',sym[n],k),'little')
            def goto(n):a.command('STEP_INTO');a.command(f'RUN_TO {sym[n]//2}');a.wait()
            def put(g):a.command(f'WRITE_MEM SRAM {sym["jungle_game"]&4095} '+' '.join(map(str,bytes(g))))
            a.command('LOAD_ROM WAIT '+str(d/'CONTRA.UZE'));a.frames(900)
            a.command('SET_INPUT 0 8 65535');a.frames(2)
            a.command('SET_INPUT 0 0 65535');a.frames(125);goto('JunglePresented')
            base=Game.from_buffer_copy(a.memory('SRAM',sym['jungle_game'],C.sizeof(Game)))
            base.paused=1;base.players=2;base.extra_event=10
            base.player.invincible=base.player2.invincible=0
            for e in base.enemies:C.memset(C.addressof(e),0,C.sizeof(e))
            for b in base.bullets:b.active=0
            payload=(O/'JUNGLE.DAT').read_bytes();level=(O/'LEVEL.4BPP').read_bytes()
            cases=[]
            # Debug jumps start on a loaded 24-column window, keeping the
            # visible viewport ahead of the ring's retired columns.
            for camera in (768,772,776,780,784,800,804,808,812,816,820,824,828,
                           1000,1044,1048,1052,1056,1092,1152):
                g=Game.from_buffer_copy(bytes(base));g.camera=camera
                g.player.x=camera+80;g.player.y=128
                g.player2.x=camera+160;g.player2.y=100
                g.bridge_age[:]=(128,128);cases.append(('bridge',g))
            for phase in (1,4,8):
                for camera in (3072,):
                    g=Game.from_buffer_copy(bytes(base));g.camera=camera;g.boss_phase=phase
                    g.player.x=3216;g.player.y=160;g.player2.x=3248;g.player2.y=192
                    cases.append(('boss',g))
            # Non-grid patches must retain the ordinary sprite fallback.
            for x,y in ((230,100),(240,128),(244,128),(248,128)):
                g=Game.from_buffer_copy(bytes(base));g.camera=64
                g.player.x=230;g.player2.x=240
                e=g.enemies[0];e.state=3;e.x=x;e.y=y;e.attributes=32;e.frame=22
                cases.append(('gun',g))
            cases=[(kind,g,None) for kind,g in cases]
            g=Game.from_buffer_copy(bytes(base));g.camera=64
            for name,opaque,objects in [
                ('overlap-first',2,[(32,48,8,16,FIRST),(32,48,8,16,FIRST+1)]),
                ('overlap-reversed',2,[(32,48,8,16,FIRST+1),(32,48,8,16,FIRST)]),
                ('prefix-three',3,[(16,48,8,16,FIRST+25),(24,48,8,16,FIRST+25),(40,64,8,16,FIRST+3)]),
                ('prefix-retired',2,[(24,48,8,16,FIRST+25),(40,64,8,16,FIRST+3),(48,48,7,18,0)])]:
                cases.append((name,g,(opaque,objects)))
            results=[]
            for kind,g,custom in cases:
                put(g)
                if custom is None:a.frames(6)
                for buffer in range(2):
                    # Inspect the completed back buffer before spare streaming.
                    # Artificial camera jumps can expose a pending column;
                    # normal gameplay instead maintains a prefetch lead.
                    goto('JungleComposeStart')
                    if custom is not None:
                        opaque,objects=custom;n=len(objects)
                        data=bytes(v for obj in objects for v in obj)
                        offsets=b''.join(sprites[obj[4]]['offset'].to_bytes(2,'little') for obj in objects)
                        stride=bytes(sprites[obj[4]]['width']//2 for obj in objects)
                        for name,data in [('objects',data),('object_offsets',offsets),('object_stride',stride),
                                          ('draw_opaque_count',bytes([opaque])),('draw_actor_count',bytes([n])),
                                          ('jungle_object_count',bytes([n]))]:
                            a.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
                    goto('renderer_unbake')
                    n=read('jungle_object_count');objects=a.memory('SRAM',sym['objects'],n*5)
                    offsets=a.memory('SRAM',sym['object_offsets'],32)
                    expected=background(a,sym,level)
                    for i in range(n):
                        x,y,w,h,pose=objects[i*5:i*5+5];s=sprites[pose]
                        source=payload[s['address']:s['address']+s['bytes']]
                        start=int.from_bytes(offsets[i*2:i*2+2],'little')-s['offset']
                        for row in range(h):
                            for col in range(w):
                                v=source[start+row*(s['width']//2)+col];at=(y+row)*256+x+col
                                if v&240:expected[at]=(expected[at]&15)|(v&240)
                                if v&15:expected[at]=(expected[at]&240)|(v&15)
                    actual=a.memory('SPIRAM',read('back_buffer')*32768,28672)
                    view=read('draw_view_byte')
                    for row in range(112):
                        at=row*256+view
                        if actual[at:at+64]!=expected[at:at+64]:
                            (d/'actual.bin').write_bytes(actual);(d/'expected.bin').write_bytes(expected)
                            (d/'sram.bin').write_bytes(a.memory('SRAM',0,4096))
                            raise AssertionError((kind,g.camera,row,read('renderer_baked_count'),
                                list(objects),[(x,actual[at+x],expected[at+x]) for x in range(64)
                                               if actual[at+x]!=expected[at+x]]))
                    goto('JunglePresented')
                    assert max(a.memory('SRAM',sym['background_cache'],168))<62,'Baked cache leaked into streaming'
                    results.append(dict(kind=kind,camera=g.camera,buffer=buffer,baked=read('renderer_baked_count')))
            assert any(v['baked'] for v in results)
            assert any(v['kind']=='gun' and not v['baked'] for v in results)
            report=dict(passed=True,uze_sha256=hashlib.sha256((d/'CONTRA.UZE').read_bytes()).hexdigest(),
                        composition_checks=len(results),cache_restored_after_every_draw=True,
                        clipped_bridges=True,boss_patches=True,unaligned_fallback=True,
                        overlap_priority_changes=True,opaque_prefix_retirement=True,scenes=results)
            (O/'baked-tile-checks.json').write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps(report,indent=2))
        finally:
            if 'a' in locals():a.command('QUIT');a.close()
            proc.wait(timeout=5)


if __name__=='__main__':main()
