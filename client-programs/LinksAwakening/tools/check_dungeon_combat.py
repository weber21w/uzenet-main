"""Dungeon Keese and Tail Cave slimes: placements, combat, co-op and timing."""
import json,os,shutil,subprocess,time
from emulator_test import Api,ROOT
from paths import emulator_command
from tempfile import TemporaryDirectory
from pathlib import Path
from test_scanout import symbols
from check_link import free_port

def main():
    src=ROOT/'default/combat';out=ROOT/'default/dungeon-combat-test';out.mkdir(exist_ok=True)
    fixture=TemporaryDirectory(prefix='ladx-dungeon_combat-')
    folder=Path(fixture.name)
    shutil.copy2(ROOT/'default/LINKAWAK.UZE',folder/'LINKAWAK.UZE')
    (folder/'eeprom.bin').write_bytes(bytes([255])*2048)
    port=free_port();s=symbols('combat');api=proc=None;report=dict(passed=False)
    rooms=json.loads((src/'dungeons.json').read_text())['rooms'];supported=[r for r in rooms if r['entities']]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=3\n')
    startup=None
    if os.name=='nt':startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    try:
        proc=subprocess.Popen(emulator_command(folder/'LINKAWAK.UZE'),cwd=folder,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
        for _ in range(200):
            try:api=Api(port,pad8='ReadButtons8' in symbols('combat'));break
            except OSError:assert proc.poll() is None;time.sleep(.1)
        api.command('LOAD_ROM WAIT '+(folder/'LINKAWAK.UZE').as_posix())
        def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
        def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
        def healthy():assert not read('live_error') and not read('live_missed') and not read('music_underruns',2),{n:read(n,2 if n=='music_underruns' else 1) for n in ('live_error','live_missed','music_underruns')}
        def frames(n):api.frames(n);healthy()
        def ready():
            for _ in range(200):
                if read('live_enabled') and not read('live_busy') and not read('scroll_state'):frames(2);return
                frames(10)
            raise AssertionError('Load timeout')
        def press(mask,n=2,wait=4):api.command(f'SET_INPUT 0 {mask} {n}');frames(n+wait);ready()
        def run_to(n):
            api.command(f'RUN_TO {s[n]//2}')
            for _ in range(300):
                state=api.command('RUN_STATUS')
                if state['paused'] and not state['run_target_active']:return api.command('READ_REGS')['cycle']
                time.sleep(.005)
            raise TimeoutError(n)
        api.wait_adventure(s);ready()
        start=s['__bss_end'];end=min(4096,api.command('READ_REGS')['sp']-48)
        for at in range(start,end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,end-at)))
        for n in ('created','opening_done','shields','swords','owl_seen','forest_seen'):write(n,[1])
        press(8,wait=100);press(256,wait=120);press(10);assert read('exploration')
        current=-1
        def travel(r):
            nonlocal current
            if not read('exploration'):press(10)
            while current!=r['map']:
                press(520,wait=120);current=read('interior')-240
            count=sum(q['map']==current for q in rooms)
            write('world_room',[(r['index']-1)%count]);press(136,wait=80)
            assert read('world_room')==r['index'] and read('interior')==240+r['map']
        for r in supported:
            travel(r);assert read('entity_count')==len(r['entities'])
            data=api.memory('SRAM',s['actors']+6,len(r['entities'])*6)
            for i,e in enumerate(r['entities']):assert data[i*6:i*6+6]==bytes([e['x']*16,e['y']*16,0,1,e['id'],0]),(r['name'],i,list(data))
            raw=(ROOT/f'default/dungeons/D{r["map"]:02X}-{r["index"]:02X}.bin').read_bytes()
            assert api.memory('SPIRAM',18707+19*128,256)==raw[18707+19*128:18707+21*128]
        report.update(source_rooms=len(supported),source_keese=sum(e['id']==25 for r in supported for e in r['entities']),tail_cave_gels=sum(e['id']==28 for r in supported for e in r['entities']),tail_cave_hiding_zols=sum(e['id']==155 for r in supported for e in r['entities']),all_source_placements=True,original_dungeon_graphics=True)
        crowded=max(supported,key=lambda r:len(r['entities']));travel(crowded)
        # Remove the optional name banner before pixel/timing checks.
        write('banner_build',[0]);write('live_banner',[0]);write('actors',[72,64,3,6,0,0]);frames(3)
        raw=(ROOT/f'default/dungeons/D{crowded["map"]:02X}-{crowded["index"]:02X}.bin').read_bytes()
        palette=api.memory('SRAM',s['live_palette'],128);fb=api.memory('SPIRAM',0x12000,10240)
        expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;shift=0 if x&1 else 4
                expected.append(palette[raw[11520+cell]*16+((raw[cell*32+y%8*4+x%8//2]>>shift)&15)])
        def overlay(x,y,graphic):
            at=12408+graphic*128 if graphic<48 else 18707+(graphic-48)*128
            for yy in range(16):
                for xx in range(16):
                    if y+yy>=128 or x+xx>=160:continue
                    c=(raw[at+yy*8+xx//2]>>(0 if xx&1 else 4))&15
                    if c:expected[(y+yy)*160+x+xx]=palette[raw[11520+(y+yy)//8*20+(x+xx)//8]*16+c]
        for e in crowded['entities']:overlay(e['x']*16,e['y']*16,67)
        overlay(72,64,read('opening_graphic'))
        attrs=api.memory('SRAM',s['attributes'],360)
        actual=[palette[attrs[y//8*20+x//8]*16+((fb[y*80+x//2]>>(0 if x&1 else 4))&15)] for y in range(128) for x in range(160)]
        assert actual==expected,('Keese framebuffer pixels differ',sum(a!=b for a,b in zip(actual,expected)))
        report['framebuffer_pixels_verified']=len(expected)
        press(10);assert not read('exploration')
        positions=api.memory('SRAM',s['actors']+6,len(crowded['entities'])*6)
        timings=[];peak=0
        for i in range(128):
            write('invincible',[255])
            if not i%16:api.command('SET_INPUT 0 256 2')
            a=run_to('opening_prepare_begin');b=run_to('opening_prepare_end');timings.append(b-a);peak=max(peak,read('live_count'));healthy()
        assert positions!=api.memory('SRAM',s['actors']+6,len(crowded['entities'])*6),'Keese never moved'
        assert max(timings)<212800,('Frame budget',max(timings));report['five_keese_timing']=dict(worst_cycles=max(timings),frames=128,peak_tiles=peak)
        frames(3) # Finish a complete video frame after CPU breakpoint timing.
        api.screenshot(out/'five-keese.bmp')
        # Isolate one real supported actor for deterministic contact/sword tests.
        write('entity_count',[1]);write('actors',[64,64,3,6,0,0,64,64,0,1,25,0]);write('attack',[0]);write('invincible',[0]);frames(2)
        assert api.memory('SRAM',s['actors']+3,1)==b'\x05';report['contact_damage']=True
        write('actors',[64,64,3,6,0,0,84,64,0,1,25,0]);write('invincible',[60]);frames(3);press(256)
        assert api.memory('SRAM',s['actors']+9,1)==b'\0','Sword did not kill Keese';report['sword_hit_and_poof']=True
        frames(25)
        # Trusted remote sword assists use the same local damage/drop path.
        write('actors',[32,32,3,6,0,0,80,64,0,1,25,1]);write('attack',[0]);write('opening_tick',[0,0])
        write('link_peer',[read('world_room'),read('interior'),60,64,6|64]);write('link_ready',[1]);write('link_peer_age',[0])
        write('assist_x',[80]);write('assist_y',[64]);write('assist_pending',[1]);frames(1)
        assert api.memory('SRAM',s['actors']+9,1)==b'\0','Remote sword did not kill Keese';report['remote_combat_assistance']=True
        assert api.memory('SRAM',s['actors']+8,4)==bytes([1,0,254,16]),'Death poof lost its personal drop'
        frames(17);assert api.memory('SRAM',s['actors']+10,1)==bytes([252]),'Rupee did not emerge from poof'
        money=read('wallets',2);write('actors',[80,64,0,6,0,0]);frames(18)
        assert read('wallets',2)==money+1;report['personal_rupee_drop_and_collection']=True
        from check_tail_slimes import check
        report['tail_cave_slimes']=check(api,travel,run_to,frames,press)
        from check_shutters import check
        report['tail_cave_shutters']=check(api,travel,run_to,frames,press)
        guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Stack guard',untouched)
        report.update(passed=True,stack_guard_untouched_bytes=untouched,missed_frames=read('live_missed'),music_underruns=read('music_underruns',2))
        api.command('QUIT')
    except Exception as e:report['error']=repr(e);raise
    finally:
        (out/'results.json').write_text(json.dumps(report,indent=2));print(json.dumps(report),flush=True)
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait()
        fixture.cleanup()

if __name__=='__main__':main()
