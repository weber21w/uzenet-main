from emulator_fixture import startup_info,copy_fixture
"""Boot and physical-pad tests for frontend flow, scanout, and SPI reuse."""
import json,shutil,socket,subprocess,time
from pathlib import Path
import numpy as np
from PIL import Image
from emulator_api import Api
from sequence_reference import versus
ROOT=Path(__file__).resolve().parents[1];OUT=ROOT/'build/actors';RUN=OUT/'frontend-test';RUN.mkdir(exist_ok=True)
copy_fixture(ROOT/'default/cuzebox-sfa2.exe',RUN/'cuzebox.exe');copy_fixture(OUT/'MORTALK1.UZE',RUN/'MORTALK1.UZE')
assert not list(RUN.glob('*.DAT'))
with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
(RUN/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\nSpiRamPagesMode=8\n')
sym={p[-1]:int(p[0],16) for line in (OUT/'MK.sym').read_text().splitlines() if len(p:=line.split()) in (3,4)}
pack=(OUT/'FRONT.DAT').read_bytes();meta=json.loads((OUT/'frontend.json').read_text())
startup=startup_info()
api=None;proc=None;report={'passed':False};checks=0
def rgb(a):
    a=np.asarray(a,dtype=int)
    return np.stack(((a&7)*255//7,((a>>3)&7)*255//7,(a>>6)*85),axis=-1).astype(np.uint8)
def unpack(data):
    a=np.frombuffer(data,np.uint8).reshape(128,80)
    return np.stack((a>>4,a&15),axis=-1).reshape(128,160)
with (OUT/'frontend-emulator.log').open('w') as log:
    try:
        proc=subprocess.Popen([str(RUN/'cuzebox.exe'),str(RUN/'MORTALK1.UZE')],cwd=RUN,startupinfo=startup,stdout=log,stderr=log)
        end=time.monotonic()+25
        while time.monotonic()<end:
            try:api=Api(port,False);break
            except OSError:time.sleep(.1)
        assert api
        def read(n,count=1):return api.memory('SRAM',sym[n],count)
        def number(n):return int.from_bytes(read(n,2),'little')
        def write(n,values):api.command(f'WRITE_MEM SRAM {sym[n]&4095} '+' '.join(map(str,values)))
        def next_front():
            api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_front_presented"]//2}');api.wait()
        def check():
            global checks
            state=read('mk_front_state')[0];tick=number('mk_front_tick');fighters=read('mk_fighter',2)
            wanted=(meta['intro_sequence'][tick//4] if state==0 else meta['title_sequence'][tick//8] if state==1 else meta['menu_sequence'][(fighters[0] if state==2 else 7+fighters[0]*7+fighters[1])*2+(tick&1)])
            assert number('mk_front_image')==wanted,('frontend image',state,tick,wanted)
            frame=meta['frames'][wanted];offset=frame['offset'];pal=pack[frame['palette']*16:frame['palette']*16+16]
            assert read('walk_palette',16)==pal
            table=read('walk_scanrows',387)
            addresses=[int.from_bytes(table[y*3:y*3+3],'big') for y in range(128)]
            assert addresses==[offset+y*80 for y in range(128)]
            assert api.memory('SPIRAM',offset,10240)==pack[offset:offset+10240]
            assert read('walk_missed')==b'\0'
            checks+=1
            return rgb(np.frombuffer(pal,np.uint8))[unpack(pack[offset:offset+10240])]
        def press(mask,player=0):
            api.command(f'SET_INPUT {player} {mask} 4');api.frames(6)
            api.command(f'CLEAR_INPUT {player}');api.frames(3);next_front();check()
        api.command(f'RUN_TO {sym["mk_front_ready"]//2}');api.wait()
        guard=sym['__bss_end']&65535
        sp=int.from_bytes(api.memory('IO',0x5d,2),'little')
        assert sp>guard+288
        api.command(f'WRITE_MEM SRAM {guard&4095} '+' '.join(['165']*256))
        assert read('walk_error')==b'\0' and read('mk_front_state')==b'\1'
        assert api.memory('SPIRAM',0,len(pack))==pack
        check()
        assert meta['intro_sequence']==[] and meta['unique_bitmaps']==114
        seen=set();palettes=set()
        for _ in range(20):
            api.frames(7);next_front();check();seen.add(number('mk_front_image'));palettes.add(read('walk_palette',16))
        assert len(seen)>=12 and len(palettes)>=2,'Title is not animated'
        assert read('mk_front_state')==b'\1','Title did not loop'
        # Held Start advances to selection without confirming a fighter.
        api.command('SET_INPUT 0 8 32');api.frames(24);api.command('CLEAR_INPUT 0');next_front();check()
        assert read('mk_front_state')==b'\2'
        press(1);assert read('mk_front_state')==b'\1'
        press(8);assert read('mk_front_state')==b'\2'
        # Both players on one portrait: identical border pixels alternate red/green
        # on consecutive displayed fields, without either frame staying visible.
        boxes=[(10,25,37,61),(38,25,65,61),(94,25,121,61),(122,25,149,61),(38,62,65,98),(66,62,93,98),(94,62,121,98)]
        for fighter,(left,top,right,bottom) in enumerate(boxes):
            write('mk_fighter',[fighter,fighter]);write('mk_front_state',[3])
            phases=[];images=[];fields=[]
            for _ in range(4):
                next_front();images.append(check());phases.append(number('mk_front_tick')&1);fields.append(number('vsync_counter'))
            assert all(a!=b for a,b in zip(phases,phases[1:])),('nonalternating borders',fighter,phases)
            assert all((b-a)&65535==1 for a,b in zip(fields,fields[1:])),('Selection skipped a video field',fields)
            ring=np.zeros((128,160),bool);ring[top:bottom+1,left:right+1]=True;ring[top+2:bottom-1,left+2:right-1]=False
            for phase,pixels in zip(phases,images):assert np.all(pixels[ring]==([255,0,0] if phase==0 else [0,255,0]))
            assert np.array_equal(np.any(images[0]!=images[1],axis=2),ring),'Unequal border dimensions or flashing artwork'
        write('mk_front_state',[2]);next_front();check()
        # Each confirmation calls that fighter's name; navigation must not
        # replace an active voice with a UI click.
        for fighter in range(7):
            api.frames(100);write('mk_fighter',[fighter,6])
            press(256);assert read('mk_sfx')==bytes([11+fighter])
            press(64,1);assert read('mk_sfx')==bytes([11+fighter])
            press(1,1);assert read('mk_front_state')==b'\2'
        api.frames(100);write('mk_fighter',[0,6])
        visited={read('mk_fighter',2)[0]}
        for key in [128,128,128,128,32,128,128]:
            press(key);visited.add(read('mk_fighter',2)[0])
        assert visited==set(range(7)),('Unreachable portraits',visited)
        press(16);assert read('mk_fighter',2)[0]==2 # Scorpion column -> Sub-Zero
        press(256);assert read('mk_front_state')==b'\3'
        press(64,1);assert read('mk_fighter',2)==bytes([2,5])
        press(1,1);assert read('mk_front_state')==b'\2'
        press(256);assert read('mk_front_state')==b'\3'
        api.frames(4);next_front();want=check()
        # The screenshot holds the last completed scanout, before the next table.
        next_front();check()
        api.screenshot(OUT/'selection-capture.bmp');raw=np.array(Image.open(OUT/'selection-capture.bmp').convert('RGB'))
        assert raw.shape[:2]==(456,620)
        actual=raw[100+np.arange(128)*2][:,np.clip(((np.arange(160)+.5)*3.9-3).astype(int),0,619)]
        assert np.array_equal(actual,want),'Selection scanout mismatch'
        Image.fromarray(actual).resize((640,512),Image.Resampling.NEAREST).save(OUT/'selection-emulator.png')
        # Confirm on controller two, then verify the combat bank replaced frontend.
        api.command('SET_INPUT 1 8 16');api.frames(4)
        assert read('mk_front_state')==b'\4'
        assert read('mk_sfx')==bytes([16]) or read('queued_name')==bytes([16]),'P2 name not queued'
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_versus_ready"]//2}');api.wait()
        front=(OUT/'FRONT.DAT').read_bytes();fm=json.loads((OUT/'frontend.json').read_text())
        actual=unpack(api.memory('SPIRAM',63*65536,10240))
        assert np.array_equal(actual,versus(front,fm,[2,5])),'Versus composition'
        pal=np.frombuffer(read('walk_palette',16),np.uint8).astype(int)
        assert pal[15]==7,'Versus text must be pure red'
        colors=np.stack(((pal&7)*255//7,((pal>>3)&7)*255//7,(pal>>6)*85),axis=-1).astype(np.uint8)
        Image.fromarray(colors[actual]).resize((640,512),Image.Resampling.NEAREST).save(OUT/'versus-emulator.png')
        api.command('STEP_INTO');api.command(f'RUN_TO {sym["mk_presented"]//2}');api.wait()
        assert read('mk_front_state')==b'\4' and read('mk_fighter',2)==bytes([2,5])
        assert read('walk_error')==b'\0'
        combat=(OUT/'MK.DAT').read_bytes();assert api.memory('SPIRAM',0,len(combat))==combat
        api.frames(4);assert read('walk_ready')==b'\1'
        untouched=api.memory('SRAM',guard,256)
        safe=next((i for i,v in enumerate(untouched) if v!=165),256)
        assert safe>=128,('stack guard',safe)
        assert read('mk_audio_underflows')==b'\0'
        report.update(passed=True,alternating_equal_borders=True,p1_red_p2_green=True,all_seven_overlap_cases=True,stack_guard_untouched_bytes=safe,checked_frontend_frames=checks,versus_pixels=20480,versus_red_names=True,direct_title_boot=True,intro_assets_removed=True,title_loop=True,title_images_seen=len(seen),title_palettes_seen=len(palettes),all_seven_portraits=True,two_controllers=True,held_start_safe=True,back_navigation=True,selected_fighters=['sub-zero','liu-kang'],selection_scanout_pixels=20480,combat_reuses_frontend_spi=True)
    finally:
        if api:api.close()
        if proc and proc.poll() is None:proc.terminate();proc.wait(timeout=10)
        (RUN/'MORTALK1.UZE').unlink(missing_ok=True)
        (OUT/'frontend-checks.json').write_text(json.dumps(report,indent=2))
print(json.dumps(report,indent=2))

