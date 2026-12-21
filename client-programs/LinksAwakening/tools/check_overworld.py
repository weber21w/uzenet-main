"""Visit every overworld room in a clean SD root using the actual AVR loader."""
import json,os,re,shutil,subprocess,time,sys
from pathlib import Path
from emulator_test import Api,ROOT
from paths import emulator_command
from test_scanout import symbols
from check_link import free_port

def main():
    smoke='--smoke' in sys.argv
    src=ROOT/'default/combat';out=ROOT/('default/overworld-smoke-test' if smoke else 'default/overworld-test');out.mkdir(exist_ok=True)
    sym=symbols('combat');port=free_port();api=None;proc=None
    files=[p for p in [*src.glob('*.DAT'),*src.glob('*.GBR')] if p.name!='sfx-source.gbr' and not re.fullmatch(r'R[0-9A-F]{2}\.DAT',p.name)]
    for p in files:shutil.copy2(p,out/p.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',out/'LINKAWAK.UZE')
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    report=dict(passed=False,visited=[],transitions=0,pixel_rooms=[])
    try:
        with (out/'emulator.log').open('w') as log:
            proc=subprocess.Popen(emulator_command(out/'LINKAWAK.UZE'),cwd=out,startupinfo=startup,stdout=log,stderr=log)
            for _ in range(200):
                try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
                except OSError:assert proc.poll() is None;time.sleep(.1)
            assert api
            api.command('LOAD_ROM WAIT '+(out/'LINKAWAK.UZE').as_posix())
            def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
            def write(n,v):api.command(f'WRITE_MEM SRAM {sym[n]} '+' '.join(map(str,v)))
            def press(mask,n=2,wait=4):
                old=read('live_missed');api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
                if read('live_missed')!=old:print('Missed frame during input',mask,'room',read('world_room'),'count',read('live_missed'),flush=True)
            def ready(room=None):
                old=read('live_missed')
                for _ in range(150):
                    assert not read('live_error'),dict(error=read('live_error'),room=read('world_room'),target=room)
                    if read('live_enabled') and (room is None or read('world_room')==room) and not read('scroll_state'):
                        api.frames(2)
                        if read('live_missed')!=old:print('Missed frame during load',room,'count',read('live_missed'),flush=True)
                        return
                    api.frames(20)
                raise AssertionError(('Load timeout',room))
            api.frames(300);ready();assert read('screen')==0
            guard_start=sym['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
            for address in range(guard_start,guard_end,64):api.command(f'WRITE_MEM SRAM {address} '+' '.join(['165']*min(64,guard_end-address)))
            for n in ('created','opening_done','shields','swords','owl_seen','forest_seen'):write(n,[1])
            press(8,wait=150);press(256,wait=180)
            write('actors',[72,95]);press(32,wait=180);assert read('world_room')==0xa2
            press(10);assert read('exploration')==1,'Start+Y did not enable exploration'
            def transition(dest):
                old=read('world_room');delta=dest-old
                mask,x,y,d={1:(128,144,64,3),-1:(64,0,64,2),16:(32,80,112,0),-16:(16,80,0,1)}[delta]
                write('entity_count',[0]);write('actors',[x,y,d,6,0,0]);press(mask,1,0);ready(dest)
                report['transitions']+=1
            def verify(room):
                raw=(src/f'R{room:02X}.DAT').read_bytes()
                assert read('music_track')==raw[12407],('Room music',room,read('music_track'),raw[12407])
                assert api.memory('SPIRAM',0,10240)==raw[:10240],('Wrong WORLD record',room)
                assert api.memory('SRAM',sym['physics'],80)==raw[11880:11960],('Physics record',room)
                if room not in report['visited']:report['visited'].append(room)
                if room in (0x00,0x0f,0x50,0x64,0x88,0xa2,0xd8,0xf0,0xff):
                    write('entity_count',[0]);write('actors',[80,64,0,6,0,0]);api.frames(3)
                    fb=api.memory('SPIRAM',0x12000,10240);attrs=api.memory('SRAM',sym['attributes'],360);pal=api.memory('SRAM',sym['live_palette'],128)
                    for y in range(128):
                        for x in range(160):
                            if 80<=x<96 and 64<=y<80:continue
                            shift=0 if x&1 else 4;cell=y//8*20+x//8
                            a=(fb[y*80+x//2]>>shift)&15;b=(raw[cell*32+y%8*4+x%8//2]>>shift)&15
                            assert pal[attrs[cell]*16+a]==pal[raw[11520+cell]*16+b],('Framebuffer',room,x,y)
                    api.screenshot(out/f'room-{room:02X}.bmp');report['pixel_rooms'].append(room)
            # Reach 00 through real adjacent room transitions, then snake all rows.
            while read('world_room')>=16:transition(read('world_room')-16)
            while read('world_room'):transition(read('world_room')-1)
            for row in range(1 if smoke else 16):
                cols=range(16) if not row&1 else range(15,-1,-1)
                for col in cols:
                    room=row*16+col
                    if read('world_room')!=room:transition(room)
                    verify(room)
                print('Verified overworld row',row,flush=True)
            assert len(report['visited'])==(16 if smoke else 256)
            # The island perimeter must never wrap to a different row/column.
            for room,x,y,mask in ((0x00,0,64,64),(0x00,80,0,16),(0x0f,144,64,128),(0xff,80,112,32)):
                write('world_room',[room]);write('actors',[x,y,0,6,0,0]);press(mask)
                assert read('world_room')==room,'Island perimeter wrapped'
            # Normal mode restores solid terrain and rejects closed destination edges.
            press(10);assert read('exploration')==0
            write('physics',[1]*80);write('actors',[80,64,3,6,0,0]);press(128)
            assert read('actors')==80,'Normal collision was bypassed'
            nav=(src/'NAV.DAT').read_bytes()
            def edge_bit(room,bit):return bool(nav[room*5+bit//8]&(1<<(bit&7)))
            for allowed in (False,True):
                origin=next(r for r in range(1,256) if r&15 and edge_bit(r-1,12)==allowed)
                write('world_room',[origin]);write('entity_count',[0]);write('physics',[0]*80);write('actors',[0,64,2,6,0,0])
                press(64,1,0)
                if allowed:ready(origin-1)
                else:api.frames(8);assert read('world_room')==origin,'Closed destination edge was entered'
            write('actors',[80,64,3,6,0,0]);press(10);press(128);assert read('actors')>80
            write('world_room',[0x11]);write('entity_count',[0]);write('actors',[0,0,1,6,0,0]);press(80,1,0);ready(0x10)
            assert api.memory('SRAM',sym['actors']+2,1)==b'\x02','Diagonal corner selected the wrong scroll axis'
            assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
            guard=api.memory('SRAM',guard_start,guard_end-guard_start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=64,('World loader stack guard',untouched)
            report.update(passed=True,world_rooms=len(report['visited']),perimeter_safe=True,normal_collision=True,destination_edges=True,diagonal_corner=True,sd_files=len(files),music_underruns=0,stack_guard_untouched_bytes=untouched)
            api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)

if __name__=='__main__':main()
