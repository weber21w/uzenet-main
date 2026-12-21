"""Exercise every compiled dungeon context through real AVR input and SD I/O."""
import json,os,shutil,subprocess,time,sys
from emulator_test import Api,ROOT
from paths import emulator_command
from test_scanout import symbols
from check_link import free_port

def main():
    smoke='--smoke' in sys.argv
    src=ROOT/'default/combat';out=ROOT/('default/dungeon-smoke-test' if smoke else 'default/dungeon-test');out.mkdir(exist_ok=True)
    manifest=json.loads((src/'dungeons.json').read_text());sym=symbols('combat');port=free_port()
    for p in [*src.glob('D??.DAT'),*src.glob('D??.GBR'),*src.glob('*.GBR'),*src.glob('*.DAT')]:
        if len(p.stem)==3 and p.stem.startswith('R'):continue
        if p.name!='sfx-source.gbr':shutil.copy2(p,out/p.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',out/'LINKAWAK.UZE')
    (out/'eeprom.bin').write_bytes(bytes([255])*2048)
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':
        startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    report=dict(passed=False,visited=[],edges=0,warps=0,entrances=0);api=proc=None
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
            def press(mask,n=2,wait=4):api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
            def ready(map=None,room=None):
                for _ in range(250):
                    assert not read('live_error'),dict(error=read('live_error'),loader_stage=read('rupees'),cluster=read('game_tick',2),next=read('damage',2),index=read('hits',2),fs=list(api.memory('SRAM',sym['fs'],44)),interior=read('interior'),room=read('world_room'),target=(map,room))
                    if read('live_enabled') and not read('live_busy') and not read('scroll_state') and (map is None or read('interior')==240+map) and (room is None or read('world_room')==room):api.frames(2);return
                    api.frames(20)
                raise AssertionError(('Load timeout',map,room,read('interior'),read('world_room')))
            api.frames(300);ready()
            start=sym['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
            for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
            for n in ('created','opening_done','shields','swords','owl_seen','forest_seen'):write(n,[1])
            press(8,wait=150);press(256,wait=180);write('actors',[72,95]);press(32,wait=180)
            assert read('world_room')==0xa2;press(10);assert read('exploration')
            def verify(m,i):
                # Let the one-line dungeon-name overlay finish before pixel QA.
                write('banner_build',[0]);write('live_banner',[0])
                raw=(ROOT/f'default/dungeons/D{m:02X}-{i:02X}.bin').read_bytes()
                assert api.memory('SPIRAM',0,10240)==raw[:10240],('Background',m,i)
                assert api.memory('SRAM',sym['physics'],80)==raw[11880:11960],('Physics',m,i)
                expected=next(r for r in manifest['rooms'] if r['map']==m and r['index']==i)['entities']
                assert read('entity_count')==len(expected),'Supported entity count differs from source'
                assert read('music_track')==raw[12407],('Room music',m,i,read('music_track'),raw[12407])
                report['visited'].append([m,i])
                if len([r for r in report['visited'] if r[0]==m])==1:
                    write('actors',[72,64,0,6,0,0]);write('entity_count',[0]);api.frames(3)
                    fb=api.memory('SPIRAM',0x12000,10240);attrs=api.memory('SRAM',sym['attributes'],360);pal=api.memory('SRAM',sym['live_palette'],128)
                    ink=0
                    for y in range(128):
                        for x in range(160):
                            shift=0 if x&1 else 4;cell=y//8*20+x//8
                            a=(fb[y*80+x//2]>>shift)&15;b=(raw[cell*32+y%8*4+x%8//2]>>shift)&15
                            if 72<=x<88 and 64<=y<80:
                                ink+=pal[attrs[cell]*16+a]!=raw[11960+raw[11520+cell]*16+b];continue
                            assert pal[attrs[cell]*16+a]==raw[11960+raw[11520+cell]*16+b],('Framebuffer',m,i,x,y)
                    assert ink>30,('Link sprite missing',m,i,ink)
                    api.screenshot(out/f'dungeon-{m}.bmp')
            for m in range(10):
                press(520,wait=0);ready(m)
                count=sum(r['map']==m for r in manifest['rooms']);initial=read('world_room')
                for j in range(1 if smoke else count):
                    verify(m,(initial+j)%count)
                    press(136,wait=0);ready(m,(initial+j+1)%count)
                print('Verified',manifest['names'][m],1 if smoke else count,'rooms; missed',read('live_missed'),flush=True)
                # Check a real layout edge with player input, including index reuse.
                r=next(r for r in manifest['rooms'] if r['map']==m and any(n!=255 for n in r['neighbors']))
                write('world_room',[(r['index']-1)%count]);press(136,wait=0);ready(m,r['index'])
                d=next(d for d,n in enumerate(r['neighbors']) if n!=255)
                x,y,mask=((16,112,32),(16,0,16),(0,64,64),(144,64,128))[d]
                write('actors',[x,y,d,6,0,0]);press(mask,1,0);ready(m,r['neighbors'][d]);report['edges']+=1
                stair=next((r for r in manifest['rooms'] if r['map']==m and any(w[3]==m for w in r['warps'])),None)
                if stair:
                    write('world_room',[(stair['index']-1)%count]);press(136,wait=0);ready(m,stair['index'])
                    w=next(w for w in stair['warps'] if w[3]==m)
                    write('actors',[w[0],w[1],0,6,0,0]);press(256,2,0);ready(m,w[4]);report['warps']+=1
            press(520,wait=0);ready();assert read('interior')==0 and read('world_room')==0xa2
            assert api.memory('SPIRAM',0,10240)==(src/'RA2.DAT').read_bytes()[:10240],'Overworld index was not restored'
            # Outdoor entrance, indoor return warp, then another map via real input.
            for e in manifest['entrances']:
                # Walking to every outdoor entrance is covered by overworld sweep;
                # place this test at its threshold after loading its WORLD record.
                # A helper route starts from the restored A2 and uses exploration.
                target=e['room']
                # Fixture an adjacent origin; actual edge input still streams
                # the requested WORLD record. Avoid unrelated entrance triggers
                # while walking the entire island (covered by overworld sweep).
                origin=target-1 if target%16 else target+1
                write('world_room',[origin]);write('actors',[144 if origin<target else 0,64,3 if origin<target else 2,6,0,0])
                press(128 if origin<target else 64,1,0)
                for _ in range(250):
                    ready()
                    if read('world_room')==target:break
                    api.frames(20)
                assert read('world_room')==target and not read('interior')
                raw=(src/f'R{target:02X}.DAT').read_bytes();warps=[raw[12096+i*8:12104+i*8] for i in range(raw[12091])]
                w=next(w for w in warps if list(w[3:7])==e['target'])
                write('actors',[w[0],w[1],1,6,0,0]);press(256 if w[2] else 16,2,0);ready(w[3],w[4]);report['entrances']+=1
                current=next(r for r in manifest['rooms'] if r['map']==w[3] and r['index']==w[4])
                back=next((w for w in current['warps'] if w[3]==255),None)
                if back:
                    write('actors',[back[0],back[1],0,6,0,0]);press(32 if back[2]==2 else 256,2,0);ready()
                    for _ in range(250):
                        if not read('interior'):break
                        api.frames(20)
                    assert read('interior')==0 and read('world_room')==back[4],'Dungeon return warp failed'
                    report['warps']+=1
                else:
                    for _ in range(10-w[3]):press(520,wait=0);ready()
                assert read('interior')==0
                print('Verified entrance',hex(target),'and return; missed',read('live_missed'),flush=True)
            assert len(set(map(tuple,report['visited'])))==(10 if smoke else manifest['total'])
            assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
            guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=64,('Stack guard',untouched)
            report.update(passed=True,stack_guard_untouched_bytes=untouched,music_underruns=0,static_sram=json.loads((src/'memory.json').read_text())['sram'])
            api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2))
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()
    print(json.dumps({k:v for k,v in report.items() if k!='visited'}))

if __name__=='__main__':main()
