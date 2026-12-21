"""Verify every unique retained preview pose in the AVR renderer and sync trace."""
import argparse, collections, hashlib, json, os, re, socket, struct, subprocess, time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api

R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--build',type=Path,required=True);a=p.parse_args();O=a.build.resolve()
meta=json.loads((O/'assets.json').read_text());archive=(O/'SFA2.DAT').read_bytes()
roster=json.loads((R/'assets/fighters.json').read_text())
banner_base=int(re.search(r'#define BANNER_OFFSET (\d+)',(O/'frontend_assets.h').read_text())[1])
sym={s[-1]:int(s[0],16) for line in (O/'SFA2-walk.sym').read_text().splitlines() if len(s:=line.split()) in (3,4)}
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
D=O/'select-preview-test';D.mkdir(exist_ok=True)
(D/'config.cfg').write_text(f'ResidentBootloader=0\nApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log=(O/'select-preview-emulator.log').open('w')
proc=subprocess.Popen([str(O/'cuzebox-net'),str(O/'SFA2.uze')],cwd=D,env=dict(os.environ,SDL_VIDEODRIVER='offscreen',SDL_AUDIODRIVER='dummy'),stdout=log,stderr=log)
api=None;intervals=collections.Counter();widths=collections.Counter();cases=[]
def unpack(raw,width):
    raw=np.frombuffer(raw,np.uint8).reshape(-1,width//2)
    result=np.empty((len(raw),width),np.uint8);result[:,::2]=raw>>4;result[:,1::2]=raw&15
    return result
try:
    for _ in range(150):
        try:api=Api(port,False);break
        except OSError:assert proc.poll() is None;time.sleep(.05)
    assert api
    def get(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    def put(name,value,n=1,offset=0):
        data=value.to_bytes(n,'little');api.command(f'WRITE_MEM SRAM {sym[name]+offset} '+' '.join(map(str,data)))
    def run(name='walk_presented'):
        api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.command(f'RUN_TO {sym[name]//2}');api.wait(180)
    def trace():
        st=api.command('LOGIC_TRACE STATUS');seq=st['first_seq'];events=[]
        while seq<st['first_seq']+st['count']:
            page=api.command(f'LOGIC_TRACE READ {seq} 300');seq=page['next_seq'];events+=page['events']
        falls=[e['abs_cycle'] for e in events if e['value']==0]
        intervals.update((y-x)&0xffffffff for x,y in zip(falls,falls[1:]))
        widths.update((y['abs_cycle']-x['abs_cycle'])&0xffffffff for x,y in zip(events,events[1:]) if x['value']==0 and y['value']==1)
        assert set(intervals)<={910,1820} and set(widths)<={68,136,774},(intervals,widths)
    api.combat_boot(sym)
    api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE ENABLE');api.command('LOGIC_TRACE CLEAR')
    run();trace()
    if 'menu_preload' in meta:
        # No movie packet or select load has run: even an immediate skip
        # must leave both the GUI samples and their descriptor table ready.
        assert get('loaded_menu')==2 and get('boot_loaded',4)==0
        for source,dest,n in meta['boot_plan'][4:meta['menu_preload']['initial_plan_end']]:
            assert api.memory('SPIRAM',dest,n)==archive[source:source+n],('title GUI bank',dest)
        for request,clip in ((1,122),(2,123)):
            run('AudioGameEvents');put('game_gui_sound',request)
            run('AudioTick');run()
            assert get('audio_sfx_current')==clip and get('spiram_adpcm_sfx_active'),('title GUI playback',clip)
            assert not get('audio_sfx_underruns',2)
    put('game_menu',1);put('game_player',0);put('loaded_menu',255)
    for _ in range(30):
        run()
        assert get('walk_error') in (0,254,255)
        if get('loaded_menu')==1 and get('walk_ready'):break
    assert get('loaded_menu')==1 and get('walk_ready')
    if 'menu_preload' in meta:
        assert get('boot_loaded',4)==meta['menu_preload']['resident_bytes']
        assert get('boot_loaded',4)<meta['menu_preload']['original_resident_bytes']
        # GUI samples and all original/recovered voice descriptors are available
        # even though the combat-only resident ranges have never been loaded.
        for source,dest,n in meta['boot_plan'][4:meta['menu_preload']['plan_end']]:
            assert api.memory('SPIRAM',dest,n)==archive[source:source+n],('cold menu bank',dest)
    trace()
    api.command('STACK_PROBE CLEAR')
    images=[]
    for fighter,(first,count) in enumerate(meta['menu_idle_ranges']):
        if fighter in (5,14,16,17):continue
        seen=set();pivots=set();checked=0
        for tick in range(count):
            d=archive[meta['archive_menu_idle']+(first+tick)*14:meta['archive_menu_idle']+(first+tick+1)*14]
            if d in seen:continue
            seen.add(d)
            run('GameSnapshot');put('game_player',fighter);put('game',tick,2,20)
            api.command('LOGIC_TRACE CLEAR');run('Poses')
            assert get('frame_ids',2)==0x8000|first+tick
            run()
            actors=list(struct.iter_unpack('<IBBBb',api.memory('SRAM',sym['walk_actors'],16)))
            address,w,h,x,y=actors[0];dx=struct.unpack_from('b',d,5)[0]
            pivots.add(x+w//2-dx)
            bg=meta['selection_offset']+fighter*25600
            expected=unpack(archive[bg:bg+25600],400)[:,120:280].copy()
            for address,w,h,x,y in actors:
                if not w or not h:continue
                sprite=unpack(api.memory('SPIRAM',address,w*h//2),w)
                for row in range(h):
                    if not 0<=y+row<128:continue
                    for col in range(w):
                        if sprite[row,col] and 0<=x+col<160:expected[y+row,x+col]=sprite[row,col]
            banner=get('banner')
            if banner:
                image=unpack(api.memory('SPIRAM',banner_base+(banner-1)*1152,1152),96)
                top=get('banner_y');slide=get('banner_slide')
                for row in range(24):
                    y=top+row;x=32+(slide if y&1 else -slide)
                    if not 0<=y<128:continue
                    for col in range(96):
                        if image[row,col] and 0<=x+col<160:expected[y,x+col]=image[row,col]
            actual=unpack(api.memory('SPIRAM',get('walk_front',2)*65536,25600),400)[:,120:280]
            if not np.array_equal(actual[17:127],expected[17:127]):
                bad=np.argwhere(actual[17:127]!=expected[17:127]);bad[:,0]+=17
                raise AssertionError((roster[fighter]['name'],tick,actors,
                    [(int(row),int(col),int(actual[row,col]),int(expected[row,col])) for row,col in bad[:40]]))
            trace();checked+=1
            if checked==1:
                palette=np.frombuffer(api.memory('SRAM',sym['walk_palette'],16),np.uint8).astype(np.uint16)
                colors=np.stack(((palette&7)*255//7,((palette>>3)&7)*255//7,(palette>>6)*85),axis=1).astype('uint8')
                images.append(Image.fromarray(colors[actual[17:127]]).resize((320,220),Image.Resampling.NEAREST))
        assert len(pivots)==1,(roster[fighter]['name'],pivots)
        cases.append(dict(fighter=roster[fighter]['name'],unique_poses=checked,pivot=next(iter(pivots))))
        print('Verified',cases[-1],flush=True)
    assert set(intervals)=={910,1820} and set(widths)=={68,136,774}
    sheet=Image.new('RGB',(320*4,220*4))
    for i,image in enumerate(images):sheet.paste(image,((i%4)*320,(i//4)*220))
    sheet.save(O/'select-preview-roster.png')
    report=dict(passed=True,rom_sha256=hashlib.sha256((O/'SFA2.uze').read_bytes()).hexdigest(),fighters=cases,
                rendered_unique_poses=sum(v['unique_poses'] for v in cases),exact_framebuffer_pixels=True,
                cold_title_GUI_playback_verified='menu_preload' in meta,
                sync_intervals_cycles=dict(intervals),sync_widths_cycles=dict(widths),hardware_tested=False)
    (O/'select-preview-emulator-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report))
finally:
    if api:api.close()
    if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    log.close();(D/'config.cfg').unlink(missing_ok=True)
