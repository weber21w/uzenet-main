"""Smoke-test the packed AVR ROM with a CUzeBox debug-API build on Windows.

Generate default/Barbarian.sym with avr-nm -n default/Barbarian.elf first.
Run with bundled Windows Python: tests/check_startup.py --emulator PATH
This checks boot/SD lookup/simulation progress, not video timing or full play.
"""
import argparse
import json
from pathlib import Path
import re
import shutil
import socket
import subprocess
import time
import hashlib
import wave

ROOT = Path(__file__).resolve().parents[1]
REGIONS={r['name']:r['address'] for r in json.loads((ROOT/'data/platform-layout.json').read_text())['regions']}
FLOOR_BACKUP=next(r['address'] for r in json.loads((ROOT/'data/platform-layout.json').read_text())['regions'] if r['name']=='blood_ground_backup')
parser = argparse.ArgumentParser()
parser.add_argument('--emulator', type=Path, required=True)
parser.add_argument('--camera-performance', action='store_true', help='Measure both fighters walking together while camera scrolls')
parser.add_argument('--scrolling-quick', action='store_true', help='Check three camera anchors per stage instead of all forest offsets')
parser.add_argument('--scrolling', action='store_true', help='Verify panorama loading, camera edges, compositor and world-space blood')
parser.add_argument('--gameplay', action='store_true', help='Check corrected movement phases in the actual AVR ROM')
parser.add_argument('--audio', action='store_true', help='Capture actual AVR OCR2A output from a round-intro sound')
parser.add_argument('--audio-effects', action='store_true', help='Exercise every real AudioPlay/FIFO/ISR path and compare DAC bytes')
parser.add_argument('--performance', action='store_true', help='Measure real presentation rate during physical movement/attack input')
parser.add_argument('--music-cues', action='store_true', help='Check live music selection at normal/boss/completion transitions')
parser.add_argument('--cadence', action='store_true', help='Measure game update bursts and stalls one video field at a time')
parser.add_argument('--motion', action='store_true', help='Record canonical and displayed walking positions every video field')
parser.add_argument('--ending', action='store_true', help='Drive original boss victory/defeat and menu return in AVR')
parser.add_argument('--blood', action='store_true', help='Check permanent deposits, late pooling and rollback cleanup in AVR')
parser.add_argument('--drag', action='store_true', help='Check smoothed body dragging, sparse trail and all enemy palettes')
parser.add_argument('--menus', action='store_true', help='Drive mode selection, held buttons, controls and online cancellation')
parser.add_argument('--consistent-motion', action='store_true', help='Check attack/recovery and jump/landing displacement bounds in AVR')
parser.add_argument('--contact', action='store_true', help='Profile close-range sword hits and wound overlays')
parser.add_argument('--rom-dir', type=Path, default=ROOT/'default')
parser.add_argument('--output-dir', type=Path, default=ROOT/'build/startup-check')
args = parser.parse_args()
if args.scrolling_quick:args.scrolling=True
if args.contact:args.performance=True
if args.drag:args.blood=True
if args.ending or args.blood or args.consistent_motion:args.gameplay=True
work = args.output_dir.resolve()
work.mkdir(parents=True, exist_ok=True)
shutil.copyfile(args.rom_dir/'BARBARIN.UZE', work / 'BARBARIN.UZE')
symbols = {parts[-1]: int(parts[0], 16) for line in
           (args.rom_dir/'Barbarian.sym').read_text().splitlines()
           if len(parts := line.split()) == 3}
for previous,current in (('positions','barbAudioPositions'),('remaining','barbAudioRemaining'),
                         ('starts','barbAudioStarts'),('lengths','barbAudioLengths'),('repeats','barbAudioRepeats')):
    if previous not in symbols and current in symbols:symbols[previous]=symbols[current]
if 'BloodUpdate' not in symbols:
    for name,value in list(symbols.items()):
        if name.startswith('BloodUpdate.'):symbols['BloodUpdate']=value;break
header = (ROOT / 'Barbarian.h').read_text()
state = re.search(r'typedef struct\{\s*/\* Keep hot fields.*?\} BarbarianState;', header, re.S)[0]
offsets = {}
sizes = {}
offset = 0
for kind, name in re.findall(r'\b(s8|s16|u16|s32)\s+(\w+)\s*;', state):
    offsets[name] = offset
    sizes[name] = {'s8': 1, 's16': 2, 'u16': 2, 's32': 4}[kind]
    offset += sizes[name]

with socket.socket() as probe:
    probe.bind(('127.0.0.1', 0))
    port = probe.getsockname()[1]
(work / 'config.cfg').write_text('SpiRamPagesMode=3\nResidentBootloader=0\nFrameRateLimiter=0\n')
startup = subprocess.STARTUPINFO()
startup.dwFlags |= subprocess.STARTF_USESHOWWINDOW
startup.wShowWindow = 0
proc = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused',
                         '--config', str(work / 'config.cfg'), '--api-port', str(port),
                         str(work / 'BARBARIN.UZE')], cwd=work, startupinfo=startup,
                        stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
sock = stream = None
report = {'passed': False}
report['rom_sha256']=hashlib.sha256((work/'BARBARIN.UZE').read_bytes()).hexdigest()
try:
    for attempt in range(100):
        try:
            sock = socket.create_connection(('127.0.0.1', port), timeout=2)
            break
        except OSError:
            if proc.poll() is not None:
                raise RuntimeError(f'Emulator exited: {proc.returncode}')
            time.sleep(.1)
    if sock is None:
        raise RuntimeError('Emulator API did not start')
    sock.settimeout(30)
    sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    stream = sock.makefile('rb')
    json.loads(stream.readline())

    def command(text):
        sock.sendall((text + '\n').encode())
        result = json.loads(stream.readline())
        if not result.get('ok'):
            raise RuntimeError((text, result))
        return result

    def commands(texts):
        sock.sendall(('\n'.join(texts)+'\n').encode())
        replies=[json.loads(stream.readline()) for _ in texts]
        assert all(r.get('ok') for r in replies),replies
        return replies

    def frames(count):
        command(f'RUN_FRAMES {count}')
        until = time.monotonic() + 40
        while time.monotonic() < until:
            result = command('GET_STATE')
            if result['paused']:
                return
            time.sleep(.02)
        raise RuntimeError('Emulator did not finish requested frames')

    def run_to(label):
        command('STEP_INTO')
        command(f'RUN_TO {symbols[label]//2}')
        until = time.monotonic()+40
        while time.monotonic()<until:
            if command('GET_STATE')['paused']: return
            time.sleep(.02)
        raise RuntimeError(f'Emulator did not reach {label}')

    def memory(address, size):
        data=bytearray()
        while len(data)<size:
            at=(address+len(data))&4095
            count=min(256,size-len(data),4096-at)
            part=command(f'READ_MEM SRAM {at} {count}')['values']
            assert len(part)==count,('Short SRAM read',at,count,len(part))
            data.extend(part)
        return bytes(data)

    def raw_spi(address,size):
        texts=[f'READ_MEM SPIRAM {a} {min(256,address+size-a)}' for a in range(address,address+size,256)]
        data=bytearray()
        for at in range(0,len(texts),8):
            for response in commands(texts[at:at+8]):data.extend(response['values'])
        assert len(data)==size
        return data

    def projected_view(base,cam=None):
        if cam is None:cam=memory(symbols['camera'],1)[0]
        world=raw_spi(base,13696)
        return bytearray(b''.join(world[y*107+(13 if y<3 else cam):y*107+(13 if y<3 else cam)+80] for y in range(128)))

    def ground_view():
        world=raw_spi(REGIONS['background']+110*107,856)
        return b''.join(world[y*107+13:y*107+93] for y in range(8))

    def screen_actors(actors):
        data=bytearray(actors);cam=memory(symbols['camera'],1)[0]
        for at in range(0,len(data),6):
            x=int.from_bytes(data[at:at+2],'little',signed=True)-cam*2
            data[at:at+2]=x.to_bytes(2,'little',signed=True)
        return data

    def read_field(name, size=1):
        return int.from_bytes(memory(symbols['barb'] + offsets[name], size), 'little')

    def screenshot(name):
        capture=command('SCREENSHOT_CAPTURE');pixels=bytearray()
        while len(pixels)<capture['size']:
            pixels.extend(command(f'SCREENSHOT_READ {len(pixels)} 4096')['values'])
        (work/name).write_bytes(pixels);command('SCREENSHOT_CLEAR')

    def oracle_foreground(expected,world,cam):
        from PIL import Image
        decor=memory(symbols['barbScene'],1)[0]
        if not 1<=decor<=5:return
        stage=('plaine','foret','trone','arene','arene')[decor-1]
        for side,origin in (('ARBREG',0),('ARBRED',272)):
            layer=Image.open(ROOT/f'reference/amiga-assets/foreground/{stage}{side}.gif').convert('RGBA')
            for y in range(32,112):
                for x in range(160):
                    sx=(x+cam*2)*3//2-origin
                    if not 0<=sx<48 or not layer.getpixel((sx,y-32))[3]:continue
                    worldx=x+cam*2;value=world[y*107+worldx//2]
                    color=value&15 if worldx&1 else value>>4
                    p=y*80+x//2
                    expected[p]=(expected[p]&240)|color if x&1 else (expected[p]&15)|(color<<4)

    def oracle_health(expected):
        shown=memory(symbols['barbHudShown'],1)[0]
        assert shown!=255,'HUD was not initialized'
        a,b=shown&15,shown>>4
        for y in range(3):
            expected[y*80:(y+1)*80]=bytes([0])*80
            expected[y*80+2:y*80+26]=bytes([0x77])*24
            expected[y*80+54:y*80+78]=bytes([0x77])*24
            expected[y*80+2:y*80+2+a*2]=bytes([0x33])*a*2
            expected[y*80+78-b*2:y*80+78]=bytes([0x33])*b*2

    # Keep the title active while this suite inspects boot assets. Unattended
    # entry after the original delay is covered by check_attract_native.py.
    command('SET_INPUT 1 16 2000');frames(600)
    # Inspect what the AVR actually copied from SD, rather than decoding the
    # standalone DAT on the host. Pose bytes exclude appended runtime assets.
    effects=(ROOT/'data/BARB-SND.DAT').read_bytes()[:50609]
    loaded=bytearray()
    while len(loaded)<len(effects):
        loaded.extend(command(f'READ_MEM SPIRAM {65536+len(loaded)} {min(256,len(effects)-len(loaded))}')['values'])
    first_bad=next((i for i,(a,b) in enumerate(zip(loaded,effects)) if a!=b),None)
    report['resident_audio_bank']=dict(passed=bytes(loaded)==effects,bytes=len(loaded),
        expected_sha256=hashlib.sha256(effects).hexdigest(),actual_sha256=hashlib.sha256(loaded).hexdigest(),
        first_mismatch=first_bad)
    assert bytes(loaded)==effects,('SD-loaded sound bank differs from the selected effects',report['resident_audio_bank'])
    # Fill only unused SRAM below the paused stack, never active stack frames.
    # The tall view uses more cache/table memory; retain evidence of stack depth
    # across real SD, audio, rendering and gameplay calls rather than size alone.
    stack_low=symbols['__bss_end']&65535
    stack_high=command('READ_REGS')['sp']-64
    assert stack_high-stack_low>=128,(stack_low,stack_high)
    stack_at=stack_low
    while stack_at<stack_high:
        n=min(64,stack_high-stack_at,4096-(stack_at&4095))
        command(f'WRITE_MEM SRAM {stack_at&4095} '+' '.join(['165']*n));stack_at+=n
    if 'barbFrontend' in symbols:
        assert memory(symbols['barbFrontend'],1)==b'\x02','Combined title/mode screen missing'
        assert read_field('GOTOU')==100 and read_field('temps')<=1,'Title activity did not postpone attract'
        capture=command('SCREENSHOT_CAPTURE');title=bytearray()
        while len(title)<capture['size']:
            title.extend(command(f'SCREENSHOT_READ {len(title)} 4096')['values'])
        (work/'title.png').write_bytes(title);command('SCREENSHOT_CLEAR')
        frames(60)
        assert read_field('GOTOU')==100 and read_field('temps')<=1,'Title activity did not postpone attract'
        if 'menuDirty' in symbols:
            for _ in range(40):
                if memory(symbols['menuDirty'],1)[0]==0:break
                frames(5)
            assert memory(symbols['menuDirty'],1)[0]==0,'Mode menu did not finish drawing'
            screenshot('mode-menu.png')
            assert read_field('GOTOU')==100,'Title activity did not postpone attract'
            command('SET_INPUT 1 0 1')
            command('SET_INPUT 0 0 3');frames(3)
            command('SET_INPUT 0 1 5');frames(120)
        else:frames(90)
        assert memory(symbols['barbFrontend'],1)==b'\x00','Start did not leave title'
        screenshot('gameplay.png')
        report['title']={'activity_postpones_attract':True,'idle_attract_ticks':1500,'start_enters_game':True,'capture':'title.png'}
    if args.menus:
        def settle_menu():
            for _ in range(40):
                if memory(symbols['barbFrontend'],1)[0] not in (1,2,5,6,7) or memory(symbols['menuDirty'],1)[0]==0:return
                frames(5)
            raise AssertionError('Menu did not finish drawing')
        def tap(button,wait=20):
            settle_menu()
            command('SET_INPUT 0 0 3');frames(3)
            command(f'SET_INPUT 0 {button} 5');frames(wait)
            settle_menu()
        def choose(choice):
            for _ in range(4):
                if memory(symbols['menuChoice'],1)[0]==choice:return
                tap(32)
            raise AssertionError('Menu selection did not move')
        command('SET_INPUT 0 0 3');frames(3)
        command('SET_INPUT 0 8 180');frames(20)
        assert memory(symbols['barbFrontend'],1)[0]==7
        frozen=read_field('frame',2)
        frames(90)
        assert read_field('frame',2)==frozen and memory(symbols['barbFrontend'],1)[0]==7
        screenshot('pause-menu.png');tap(32);tap(1);assert memory(symbols['barbFrontend'],1)[0]==2
        choose(3);tap(1);assert memory(symbols['barbFrontend'],1)[0]==6
        controls_frame=read_field('frame',2)
        screenshot('controls-menu.png');assert read_field('frame',2)==controls_frame
        tap(2);assert memory(symbols['barbFrontend'],1)[0]==2
        choose(1);tap(1,60)
        assert memory(symbols['barbFrontend'],1)[0]==0 and read_field('partie')==2
        tap(8);tap(32);tap(1);assert memory(symbols['barbFrontend'],1)[0]==2
        choose(2);tap(1,3)
        assert memory(symbols['barbFrontend'],1)[0] in (4,5)
        screenshot('online-menu.png')
        # Inject a timeout at the adapter boundary, exercising the actual AVR
        # close/error/retry path without depending on an unavailable backend.
        command(f'WRITE_MEM SRAM {symbols["barbFrontend"]&4095} 4')
        command(f'WRITE_MEM SRAM {symbols["barbNetwork"]&4095} 6')
        command(f'WRITE_MEM SRAM {(symbols["barbNetwork"]+3)&4095} 3')
        frames(30);assert memory(symbols['barbFrontend'],1)[0]==5
        screenshot('connection-error.png')
        tap(1,3);assert memory(symbols['barbFrontend'],1)[0] in (4,5)
        tap(2,40);assert memory(symbols['barbFrontend'],1)[0]==2,dict(
            frontend=memory(symbols['barbFrontend'],1)[0],network=list(memory(symbols['barbNetwork'],4)),
            menu_raw=list(memory(symbols['menuRaw'],2)),menu_dirty=memory(symbols['menuDirty'],1)[0])
        assert memory(symbols['barbNetwork'],1)[0]==0
        choose(0);tap(1,60)
        assert memory(symbols['barbFrontend'],1)[0]==0 and read_field('partie')==1
        report['menus']=dict(passed=True,title_to_modes=True,held_start=True,controls=True,
                            solo=True,local_versus=True,online_progress=True,online_cancel=True,
                            injected_timeout=True,retry=True)
    for extra in range(16):
        if read_field('frame',2):break
        frames(120)
    first = read_field('frame', 2)
    sector = int.from_bytes(memory(symbols['barbUzeFirstSector'], 1), 'little')
    report.update(simulation_before=first, rom_first_sector=sector, cpu=command('GET_STATE'),registers=command('READ_REGS'))
    assert sector, 'Packed ROM was not found on the emulated SD card'
    assert first, 'Simulation did not start'
    present_first=int.from_bytes(memory(symbols['barbPresentations'],2),'little') if 'barbPresentations' in symbols else None
    missed_first=memory(symbols['walk_missed'],1)[0]
    frames(180)
    second = read_field('frame', 2)
    present_at_second=int.from_bytes(memory(symbols['barbPresentations'],2),'little') if present_first is not None else None
    missed_at_second=memory(symbols['walk_missed'],1)[0]
    if args.music_cues:
        observed=[]
        for name,values,wanted in [
            ('normal',dict(jeu=1,sorcier=0,joueurA=0,joueurB=0,spriteA=0,spriteB=0),2),
            ('sorcerer',dict(jeu=1,sorcier=1,joueurA=0,joueurB=82,spriteA=0,spriteB=55),3),
            ('completion',dict(jeu=2,sorcier=1,joueurA=84,joueurB=85,spriteA=42,spriteB=57),1),
            ('defeat',dict(jeu=0,sorcier=1,joueurA=84,joueurB=83,spriteA=50,spriteB=56),3),
            ('new_game',dict(jeu=1,sorcier=0,joueurA=0,joueurB=0,spriteA=0,spriteB=0),2)]:
            run_to('BarbarianReadInput')
            fixture=bytearray(memory(symbols['barb'],offset))
            for field,value in dict(GOTOU=100,temps=0,xA=8,xB=28,yFA=15,yFB=15,sens=6,**values).items():
                at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
            run_to('BarbarianRenderFrame')
            song=memory(symbols['sidSong'],1)[0];assert song==wanted,(name,song,wanted)
            observed.append(dict(name=name,song=song))
        report['music_cues']=observed
        run_to('BarbarianReadInput') # Let the selected stream prime before checking active audio.
    if args.audio_effects:
        import sys,math
        sys.path.insert(0,str(ROOT/'tools'))
        from adpcm_codec import decode_precedent
        directory=[int(v) for entry in re.findall(r'(?m)^\s*(\d+),(\d+),',(ROOT/'data/sfx-dir.inc').read_text()) for v in entry]
        assert len(directory)==48
        rows=json.loads((ROOT/'reference/audio/original-manifest.json').read_text())['clips']
        bank=(ROOT/'data/BARB-SND.DAT').read_bytes();played=[]
        gain=int(re.search(r'#define BARB_AUDIO_SFX_GAIN (\d+)',(ROOT/'platform/audio.h').read_text())[1])
        def write_byte(name,value,index=0):
            command(f'WRITE_MEM SRAM {(symbols[name]+index)&4095} {value}')
        def finish_step():
            until=time.monotonic()+40
            while time.monotonic()<until:
                if command('GET_STATE')['paused']:return
                time.sleep(.01)
            raise AssertionError('STEP_OUT did not return')
        for sample,row in enumerate(rows):
            write_byte('barbFrontend',0);write_byte('menuDirty',0)
            run_to('BarbarianTick')
            fixture=bytearray(memory(symbols['barb'],offset))
            for field,value in dict(GOTOU=16,partie=2,demo=0,IA=0,randSeed=1234).items():
                at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
            run_to('AudioPlay')
            natural=command('READ_REGS')['regs'][22]
            assert natural==21,('Expected original prepare event',sample,natural)
            # Exercise the real linked function at a real event call, varying
            # the ID and physical lane. No bank/FIFO/decoder bytes are injected.
            slot=sample&1
            for i in range(2):
                write_byte('spiram_adpcm_sfx_active',2 if i!=slot else 0,i)
                write_byte('spiram_adpcm_sfx_volume',0,i)
                write_byte('channels',1 if i==slot else 2,i)
                write_byte('audio_sfx_head',memory(symbols['audio_sfx_tail']+i,1)[0],i)
            write_byte('spiram_adpcm_music_volume',0)
            command('WRITE_REG R24 1');command(f'WRITE_REG R22 {sample}');command('WRITE_REG R20 0')
            command('AUDIO_DEBUG ENABLE');command('AUDIO_DEBUG CLEAR')
            command('STEP_OUT');finish_step()
            end,length=directory[sample*2:sample*2+2];start=end-length
            actual_start=int.from_bytes(memory(symbols['starts']+slot*2,2),'little')
            actual_length=int.from_bytes(memory(symbols['lengths']+slot*2,2),'little')
            assert (actual_start,actual_length)==(start,length),(row['name'],slot,actual_start,actual_length,start,length)
            write_byte('barbFrontend',2);write_byte('menuDirty',0)
            write_byte('spiram_adpcm_sfx_active',0,1-slot)
            write_byte('spiram_adpcm_sfx_volume',0,1-slot)
            samples=bytearray();seq=0
            for field in range(math.ceil(length*4/15180*60)+5):
                frames(1)
                status=command('AUDIO_DEBUG STATUS');assert seq>=status['first_seq'],'Audio trace overrun'
                while True:
                    packet=command(f'AUDIO_DEBUG READ {seq} 256')
                    if not packet['count']:break
                    samples.extend(event['value'] for event in packet['events']);seq=packet['next_seq']
            command('AUDIO_DEBUG DISABLE')
            decoded=decode_precedent(bank[start:end],2,length*4)
            expected=bytes(128+v*gain//256-gain//2 for v in decoded)
            with wave.open(str(work/(row['name']+'-gameplay.wav')),'wb') as f:
                f.setparams((1,1,15180,len(samples),'NONE','uncompressed'));f.writeframes(samples)
            at=bytes(samples).find(expected)
            assert at>=0,('Gameplay DAC differs from complete effect',row['name'],slot,len(expected),len(samples))
            assert all(v==128 for v in samples[at+len(expected):]),('Effect leaked past its boundary',row['name'])
            assert memory(symbols['spiram_adpcm_sfx_active']+slot,1)==b'\0'
            assert not memory(symbols['audio_sfx_underruns']+slot,1)[0]
            played.append(dict(name=row['name'],slot=slot,compressed_start=start,compressed_bytes=length,
                decoded_samples=len(expected),exact_dac_match=True,neutral_tail=True))
            print('Gameplay effect matched:',row['name'],'lane',slot,flush=True)
        report['gameplay_effects']=dict(passed=True,effects=played,all_24=True,both_lanes=True)
        write_byte('barbFrontend',0)
        write_byte('spiram_adpcm_music_volume',32)
    if 'sidPackets' in symbols:
        report['sid_music']=dict(active=memory(symbols['spiram_adpcm_music_active'],1)[0],
            packets=int.from_bytes(memory(symbols['sidPackets'],2),'little'),
            loops=int.from_bytes(memory(symbols['sidLoops'],2),'little'),
            underruns=memory(symbols['audio_music_underruns'],1)[0])
        assert report['sid_music']['active'] and report['sid_music']['packets']>100 and not report['sid_music']['underruns'],report['sid_music']
    if present_first is not None:
        present_second=present_at_second
        report['performance']=dict(video_fields=180,game_ticks=(second-first)&65535,
            presentations=(present_second-present_first)&65535,
            deadline_misses=(missed_at_second-missed_first)&255)
    assert second != first, 'Simulation stopped advancing'
    frames(2) # Complete a raster after debugger-driven cue/scene fixtures.
    image = command('SCREENSHOT_CAPTURE')
    pixels = bytearray()
    while len(pixels) < image['size']:
        pixels.extend(command(f'SCREENSHOT_READ {len(pixels)} 4096')['values'])
    (work / 'startup.png').write_bytes(pixels)
    command('SCREENSHOT_CLEAR')
    if args.motion:
        run_to('BarbarianRenderFrame')
        fixture=bytearray(offset)
        values=dict(frame=200,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=0,partie=2,jeu=1,demo=0,xA=10,xB=30,yFA=15,yFB=15,
                    xFA=14,xFB=30,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
                    vieA=12,vieB=12,sens=6,lancerfin=1,chronometre=45,randSeed=1234)
        for field,value in values.items():
            at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
        command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
        run_to('BarbarianTick')
        command('SET_INPUT 0 128 120');command('SET_INPUT 1 0 120')
        samples=[]
        for _ in range(120):
            frames(1)
            shown=bool(int.from_bytes(memory(symbols['front'],2),'little'))
            actor=memory(symbols['composeHistory']+shown*24,6)
            samples.append(dict(frame=read_field('frame',2),cell=read_field('xA'),
                                state=read_field('joueurA'),
                                x=int.from_bytes(actor[:2],'little',signed=True),pose=actor[4]))
        deltas=[b['x']-a['x'] for a,b in zip(samples,samples[1:])]
        report['walking_motion']=dict(video_fields=120,changed_positions=sum(d!=0 for d in deltas),
            maximum_pixel_jump=max(map(abs,deltas)),samples=samples)
        assert samples[-1]['cell']>samples[0]['cell']+5,report['walking_motion']
        assert memory(symbols['audio_sfx_underruns'],2)==b'\0\0'
    if args.performance:
        run_to('BarbarianTick')
        fixture=bytearray(memory(symbols['barb'],offset))
        for field,value in dict(GOTOU=8,decorS=2,partie=2,jeu=1,demo=0,IA=0,randSeed=1234,
                                xA=8,xB=28,yFA=15,yFB=15,vieA=12,vieB=12,
                                joueurA=0,joueurB=0,Aoccupe=0,Boccupe=0,sens=6,lancerfin=1).items():
            at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
        command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
        # Drain transient catch-up from cue loading before the timed sample.
        command('SET_INPUT 0 0 60');command('SET_INPUT 1 0 60');frames(60)
        if args.contact:
            run_to('BarbarianTick');fixture=bytearray(memory(symbols['barb'],offset))
            values=dict(GOTOU=0,entree=0,sortieA=0,sortieB=0,transition=0,tempsfini=0,
                xA=18,xB=23,yFA=15,yFB=15,joueurA=0,joueurB=0,Aoccupe=0,Boccupe=0,
                spriteA=0,spriteB=0,vieA=120,vieB=120,sens=6,gnome=0,sorcier=0,lancerintro=0)
            for field,value in values.items():
                at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
            run_to('BarbarianReadInput')
            # Drain the pending render/catch-up batch before timing contact.
            command('SET_INPUT 0 0 60');frames(60)
        if 'bladeLevel' in symbols:
            command(f'WRITE_MEM SRAM {symbols["bladeLevel"]&4095} 3 3')
            report['blade_performance']=True
        start_tick=read_field('frame',2)
        start_present=int.from_bytes(memory(symbols['barbPresentations'],2),'little')
        start_retained=int.from_bytes(memory(symbols['barbRetained'],2),'little') if 'barbRetained' in symbols else 0
        start_missed=memory(symbols['walk_missed'],1)[0]
        visible_states=[];contact_samples=[];contact_motion=[];blocks=10 if args.contact else 20
        if args.contact:
            width_text=re.sub(r'/\*.*?\*/','',(ROOT/'data/sprite-ids.inc').read_text(),flags=re.S)
            actor_widths=list(map(int,re.findall(r'\d+',re.search(r'sprite_widths\[\].*?\{(.*?)\}',width_text,re.S)[1])))
        for block in range(blocks):
            # Forward, backward, attack, jump and roll; both real controllers.
            a,b=[(128,64),(64,128),(1,1),(16,16),(32,32)][block%5]
            if args.contact:a,b=129,0
            command(f'SET_INPUT 0 {a} 30');command(f'SET_INPUT 1 {b} 30')
            if args.contact:
                for field in range(30):
                    frames(1);shown_buffer=bool(int.from_bytes(memory(symbols['front'],2),'little'))
                    actor=memory(symbols['composeHistory']+shown_buffer*24+6,6)
                    x=int.from_bytes(actor[:2],'little',signed=True)
                    if actor[5]&128:x+=actor_widths[actor[4]]-27
                    contact_motion.append(dict(tick=read_field('frame',2),x=x,
                        canonical=read_field('xB'),blood=memory(symbols['bloodEffect'],1)[0]))
            else:frames(30)
            visible_states.append([read_field(f) for f in ('xA','xB','spriteA','spriteB','joueurA','joueurB')])
            if args.contact:contact_samples.append(dict(effect=memory(symbols['bloodEffect'],1)[0],life=read_field('vieB')))
        ticks=(read_field('frame',2)-start_tick)&65535
        shown=(int.from_bytes(memory(symbols['barbPresentations'],2),'little')-start_present)&65535
        retained=((int.from_bytes(memory(symbols['barbRetained'],2),'little')-start_retained)&65535) if 'barbRetained' in symbols else 0
        missed=(memory(symbols['walk_missed'],1)[0]-start_missed)&255
        fields=blocks*30;seconds=fields/60
        report['combat_performance']=dict(video_fields=fields,game_ticks=ticks,presentations=shown,
                                          deadline_misses=missed,game_hz=ticks/seconds,presentation_hz=shown/seconds,
                                          visible_states=visible_states)
        report['combat_performance'].update(retained_images=retained,image_evaluations_hz=(shown+retained)/seconds)
        if args.contact:
            report['contact_samples']=contact_samples
            report['contact_motion']=dict(samples=contact_motion,
                maximum_display_jump=max(abs(b['x']-a['x']) for a,b in zip(contact_motion,contact_motion[1:])),
                changed_positions=sum(a['x']!=b['x'] for a,b in zip(contact_motion,contact_motion[1:])))
            assert any(s['life']<120 for s in contact_samples),'Contact profile did not land a sword hit'
        screenshot('combat.png')
        assert fields*5//6-2<=ticks<=fields*5//6+2,report['combat_performance']
        assert missed==0,report['combat_performance']
        if 'sidPackets' in symbols:
            report['sid_music']['combat_underruns']=memory(symbols['audio_music_underruns'],1)[0]
            assert not report['sid_music']['combat_underruns'],report['sid_music']
        # Retained-image evaluations are not presented frames. The taller view
        # may evaluate fewer unchanged scenes; test game Hz, pose progress,
        # raster deadlines and individual-field update stalls instead.
        assert shown>0 and len(set(map(tuple,visible_states)))>=(3 if args.contact else 8),report['combat_performance']
        command('SET_INPUT 0 0 3');command('SET_INPUT 1 0 3')
    if args.cadence:
        if 'bladeLevel' in symbols:
            command(f'WRITE_MEM SRAM {symbols["bladeLevel"]&4095} 3 3')
            report['blade_cadence']=True
        histogram={};idle=longest=burst=updates=0
        before=read_field('frame',2)
        command('SET_INPUT 0 128 120');command('SET_INPUT 1 64 120')
        for _ in range(120):
            frames(1);now=read_field('frame',2);delta=(now-before)&65535;before=now
            updates+=delta;burst=max(burst,delta)
            histogram[delta]=histogram.get(delta,0)+1
            idle=0 if delta else idle+1;longest=max(longest,idle)
        report['cadence']=dict(video_fields=120,game_updates=updates,updates_per_field=histogram,
                               maximum_idle_fields=longest,maximum_update_burst=burst)
        # Both endpoints can stop inside a compose/catch-up batch. Account
        # for that measured batch rather than assuming at most two pending
        # ticks; the separate 600-field performance test checks sustained Hz.
        report['cadence']['boundary_tick_tolerance']=burst
        assert abs(updates-100)<=burst,report['cadence']
        assert longest<=5 and burst<=5,report['cadence'] # Full camera pans require whole-view composition.
    if args.audio:
        run_to('BarbarianTick')
        fixture=bytearray(memory(symbols['barb'],offset))
        for field,value in dict(GOTOU=16,partie=2,demo=0,IA=0,randSeed=1234).items():
            at=offsets[field];fixture[at:at+sizes[field]]=value.to_bytes(sizes[field],'little')
        command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
        command('AUDIO_DEBUG ENABLE');command('AUDIO_DEBUG CLEAR')
        samples=bytearray();seq=0
        for field in range(180):
            frames(1)
            status=command('AUDIO_DEBUG STATUS');seq=max(seq,status['first_seq'])
            while True:
                packet=command(f'AUDIO_DEBUG READ {seq} 256')
                if not packet['count']:break
                samples.extend(event['value'] for event in packet['events'])
                seq=packet['next_seq']
        command('AUDIO_DEBUG DISABLE')
        assert len(samples)>30000 and min(samples)<120 and max(samples)>136,('Silent PWM output',len(samples),min(samples),max(samples))
        with wave.open(str(work/'round-intro-pwm.wav'),'wb') as f:
            f.setnchannels(1);f.setsampwidth(1);f.setframerate(15180 if 'audio_aux_delta' in symbols else 15734);f.writeframes(samples)
        report['avr_audio']=dict(samples=len(samples),minimum=min(samples),maximum=max(samples),
            non_neutral=sum(v!=128 for v in samples),capture='round-intro-pwm.wav')
        if 'audio_sfx_underruns' in symbols:
            underruns=list(memory(symbols['audio_sfx_underruns'],2))
            report['avr_audio']['sfx_underruns']=underruns
            assert underruns==[0,0],('ADPCM FIFO underrun',underruns)
    if args.camera_performance:
        def camera_fixture(**changes):
            values=dict(frame=1000,temps=1000,chrono=1000,GOTOU=0,partie=2,jeu=1,
                xA=16,xB=26,yFA=15,yFB=15,sens=6,vieA=120,vieB=120,lancerfin=1,
                reftemps=1000,reftempsB=1000,chronometre=45,randSeed=1234,
                xFA=20,xFB=26,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20)
            values.update(changes);fixture=bytearray(offset)
            for name,value in values.items():
                at=offsets[name];fixture[at:at+sizes[name]]=value.to_bytes(sizes[name],'little')
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))
        run_to('BarbarianTick');camera_fixture(GOTOU=8,decorS=2)
        run_to('BarbarianReadInput');run_to('BarbarianTick');camera_fixture()
        command('SET_INPUT 0 0 30');command('SET_INPUT 1 0 30');frames(30)
        command('SET_INPUT 0 64 180');command('SET_INPUT 1 64 180')
        before_tick=read_field('frame',2);before_present=int.from_bytes(memory(symbols['barbPresentations'],2),'little')
        before_miss=memory(symbols['walk_missed'],1)[0];samples=[]
        for j in range(180):
            frames(1)
            samples.append(dict(field=j,camera=memory(symbols['camera'],1)[0],
                tick=read_field('frame',2),presentations=int.from_bytes(memory(symbols['barbPresentations'],2),'little')))
        ticks=(samples[-1]['tick']-before_tick)&65535
        changed=sum(a['camera']!=b['camera'] for a,b in zip(samples,samples[1:]))
        report['camera_timing_samples']=samples
        assert 148<=ticks<=152 and changed>=5,(ticks,changed)
        assert memory(symbols['walk_missed'],1)[0]==before_miss,'Scrolling missed raster deadlines'
        command('SET_INPUT 0 0 1');command('SET_INPUT 1 0 1')
        report['scrolling_performance']=dict(game_hz=ticks/3,video_fields=180,camera_changes=changed,
            presentations=(samples[-1]['presentations']-before_present)&65535,deadline_misses=0,samples=samples)
    if args.scrolling:
        layout=json.loads((ROOT/'data/platform-layout.json').read_text())
        regions={r['name']:r['address'] for r in layout['regions']}
        def read_spi(a,n):
            out=bytearray()
            while len(out)<n:
                out.extend(command(f'READ_MEM SPIRAM {a+len(out)} {min(256,n-len(out))}')['values'])
            return out
        def write_symbol(name,value,size=1):
            command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,int(value).to_bytes(size,'little'))))
        def scroll_state(**changes):
            values=dict(frame=100,temps=100,chrono=100,GOTOU=0,partie=2,jeu=1,
                xA=14,xB=24,yFA=15,yFB=15,sens=6,vieA=12,vieB=12,chronometre=45,lancerfin=1)
            values.update(changes);data=bytearray(offset)
            for name,value in values.items():
                at=offsets[name];data[at:at+sizes[name]]=value.to_bytes(sizes[name],'little',signed=value<0)
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,data)))
        def panorama():
            return raw_spi(REGIONS['background'],13696)
        def render_scroll(**changes):
            run_to('BarbarianRenderFrame');scroll_state(**changes)
            write_symbol('walkValid',0)
            command(f'WRITE_MEM SRAM {symbols["bladeLevel"]&4095} 0 0')
            before=memory(symbols['barb'],offset)
            run_to('BarbarianReadInput')
            assert memory(symbols['barb'],offset)==before,'Camera altered gameplay state'
        def check_view(floor_only=False):
            cam=memory(symbols['camera'],1)[0]
            world=scroll_world
            expected=bytearray(b''.join(world[y*107+cam:y*107+cam+80] for y in range(128)))
            directory=(ROOT/'data/sprite-spanfmt.inc').read_text()
            def table(text,name):
                body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',re.sub(r'/\*.*?\*/','',text,flags=re.S),re.S)[1]
                return list(map(int,re.findall(r'\d+',body)))
            positions=table(directory,'barbSpriteOffsets');palettes=table(directory,'barbSpriteOraclePalettes')
            ids=(ROOT/'data/sprite-ids.inc').read_text();widths=table(ids,'sprite_widths');heights=table(ids,'sprite_heights')
            data=(ROOT/'data/BARB-SPR.DAT').read_bytes()
            actors=screen_actors(memory(symbols['spr'],memory(symbols['nextSprite'],1)[0]*6))
            for i in range(0,len(actors),6):
                x=int.from_bytes(actors[i:i+2],'little',signed=True);y=int.from_bytes(actors[i+2:i+4],'little',signed=True)
                f,flags=actors[i+4:i+6];at=positions[f]
                for sy in range(heights[f]):
                    lo,hi=data[at:at+2];at+=2
                    if lo==255:continue
                    for sx in range(lo,hi):
                        code=(data[at+(sx-lo)//4]>>(6-(sx-lo)%4*2))&3
                        dx=x+(widths[f]-1-sx if flags&128 else sx);dy=y+sy
                        if not code or not(0<=dx<160 and 0<=dy<128):continue
                        color=palettes[f*3+code-1]
                        if flags&1 and color==1:color=6
                        if flags&1 and color==2:color=9
                        p=dy*80+dx//2
                        expected[p]=(expected[p]&240)|color if dx&1 else (expected[p]&15)|(color<<4)
                    at+=(hi-lo+3)//4
                steel=list(json.loads((ROOT/'data/steel-masks.json').read_text()).values())[f] if i<12 else []
                for sx,sy in steel:
                    dx=x+(widths[f]-1-sx if flags&128 else sx);dy=y+sy
                    if not(0<=dx<160 and 0<=dy<128):continue
                    p=dy*80+dx//2
                    expected[p]=(expected[p]&240)|7 if dx&1 else (expected[p]&15)|112
            oracle_foreground(expected,world,cam)
            oracle_health(expected)
            actual=projected_view(int.from_bytes(memory(symbols['front'],2),'little'))
            assert (actual[8800:9440]==expected[8800:9440] if floor_only else actual==expected),('Scrolling compositor mismatch',cam,[(i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b][:20],list(actors),list(memory(symbols['bloodEffect'],1)))
            return cam
        scenes=[];packed=(ROOT/'data/BARB-GFX.DAT').read_bytes()
        for decor,bg in ((1,3),(2,1),(3,4),(4,0),(5,6)):
            run_to('BarbarianTick');scroll_state(GOTOU=8,decorS=decor)
            run_to('BarbarianReadInput')
            # The boss scene is selected by the original post-tick path.
            if decor==5:
                run_to('BarbarianTick');scroll_state(sorcier=1);run_to('BarbarianReadInput')
            assert memory(symbols['barbScene'],1)[0]==decor
            scroll_world=panorama()
            assert scroll_world==packed[bg*13696:(bg+1)*13696],('Loaded panorama differs',decor)
            # Exercise both framebuffer histories at every camera offset.
            for cam in (range(28) if decor==2 and not args.scrolling_quick else (0,13,27)):
                write_symbol('camera',cam)
                for repeat in range(2):
                    # Standing fighters overlap each original foreground edge
                    # at the camera extremes; B's end state freezes the camera.
                    render_scroll(frame=200+cam*2+repeat,joueurB=82,xA=3,xB=33)
                    assert check_view()==cam
                if cam in (0,13,27):screenshot(f'scroll-{decor}-{cam}.png')
            scenes.append(dict(decor=decor,camera_offsets=28 if decor==2 and not args.scrolling_quick else 3,both_buffers=True,exact_pixels=True,foreground_edges=True))
            print('Panorama checked:',decor,flush=True)
        # Natural follow reaches each edge; one presentation moves at most 2px.
        path=[]
        for x in [5]*30+[24]*40:
            render_scroll(frame=400+len(path),xA=x,xB=x+10)
            path.append(memory(symbols['camera'],1)[0] if args.scrolling_quick else check_view())
        assert min(path)==0 and max(path)==27,path
        assert max(abs(a-b) for a,b in zip(path,path[1:]))<=1
        frozen=path[-1]
        for j in range(4):
            render_scroll(frame=500+j,xA=5,xB=15,joueurB=82,gnome=1,xGNOME=20,numerognome=j%4+1)
            assert check_view()==frozen
        health_cases=[]
        for a,b in ((12,12),(11,3),(0,7),(-1,0),(99,99)):
            for phase in range(4):render_scroll(frame=600+phase,joueurB=82,vieA=a,vieB=b)
            wanted=(0 if a<0 else min(a,12))|((0 if b<0 else min(b,12))<<4)
            assert memory(symbols['barbHudShown'],1)[0]==wanted,'HUD did not catch up within four slots'
            check_view();health_cases.append([a,b])
            if (a,b)==(11,3):screenshot('life-bars.png')
        # Simultaneous damage must update one player per even slot, with no
        # stale gauge in the other framebuffer after a body/camera swap.
        for phase in range(4):render_scroll(frame=610+phase,joueurB=82,vieA=12,vieB=12)
        write_symbol('barbHudPhase',0)
        hud_slots=[]
        for phase,wanted in enumerate((0xc6,0xc6,0x76,0x76)):
            render_scroll(frame=620+phase,joueurB=82,vieA=6,vieB=7)
            shown=memory(symbols['barbHudShown'],1)[0]
            assert shown==wanted,('HUD cadence',phase,shown,wanted)
            expected=bytearray(80)
            expected[2:26]=bytes([0x77])*24
            expected[54:78]=bytes([0x77])*24
            expected[2:2+(wanted&15)*2]=bytes([0x33])*((wanted&15)*2)
            expected[78-(wanted>>4)*2:78]=bytes([0x33])*((wanted>>4)*2)
            for bank in (0,13696):
                for y in range(3):assert raw_spi(bank+y*107+13,80)==expected,('Stale HUD buffer',bank,phase,y)
                assert raw_spi(bank+3*107,214)==scroll_world[3*107:5*107],'Freed HUD rows did not show background'
            hud_slots.append(shown)
        # Isolate the retained-image condition at its actual entry, avoiding
        # a boss/death fixture taking another canonical tick between probes.
        run_to('Compose')
        shown=bool(int.from_bytes(memory(symbols['front'],2),'little'))
        n=memory(symbols['composeCount']+shown,1)[0]
        actors=memory(symbols['composeHistory']+shown*24,n*6)
        command(f'WRITE_MEM SRAM {symbols["spr"]&4095} '+' '.join(map(str,actors)))
        write_symbol('nextSprite',n)
        for wanted,cached in (('camera','composeCamera'),
                ('endingWanted','composeEnding'),('bloodVersion','bloodDrawn')):
            write_symbol(wanted,memory(symbols[cached]+shown,1)[0])
        previous=int.from_bytes(memory(symbols['barbPresentations'],2),'little')
        run_to('BarbarianReadInput')
        assert int.from_bytes(memory(symbols['barbPresentations'],2),'little')==previous,'Unchanged HUD forced redraw'
        report['life_bars']=dict(passed=True,scanlines=3,opaque=True,health_cases=health_cases,unchanged_retained=True,
            steel_background=True,blood_red=True,outward_drain=True,staggered=True,slot_values=hud_slots,
            both_hud_buffers=True,freed_rows_show_background=True)
        # Real BloodUpdate creates both neck and settled-head deposits in the
        # wider resident world. Changing the camera must never move these.
        run_to('BloodUpdate')
        scroll_state(frame=700,temps=300,reftempsB=100,joueurB=80,spriteB=54,
            xSPRt=264,ySPRt=171,numerotete=3)
        write_symbol('walkValid',0)
        run_to('BarbarianReadInput')
        scroll_world=panorama()
        floor=lambda world:b''.join(world[y*107:(y+1)*107] for y in range(110,118))
        baseline=packed[6*13696:7*13696]
        deposits=sum(c==3 for b in floor(scroll_world) for c in (b>>4,b&15))-sum(c==3 for b in floor(baseline) for c in (b>>4,b&15))
        assert deposits>0,'Death made no permanent world-space blood'
        for cam in (0,27,13,0):
            run_to('BloodUpdate')
            scroll_state(frame=700,temps=300,reftempsB=100,joueurB=80,spriteB=54,
                xSPRt=264,ySPRt=171,numerotete=3)
            write_symbol('camera',cam);write_symbol('walkValid',0)
            command(f'WRITE_MEM SRAM {symbols["bladeLevel"]&4095} 0 0')
            run_to('BarbarianReadInput')
            assert floor(panorama())==floor(scroll_world),'Camera moved permanent blood'
            check_view(floor_only=True)
        report['scrolling']=dict(passed=True,world_blood_pixels=deposits,world_blood_anchored=True,scenes=scenes,follow_path=path,death_camera_frozen=True,
            spi_reserved=layout['reserved'],spi_free=layout['free'])
    if args.gameplay:
        def set_state(values):
            command(f'WRITE_MEM SRAM {symbols["camera"]&4095} 13')
            fixture=bytearray(offset)
            for field,value in values.items():
                at=offsets[field];fixture[at:at+sizes[field]]=int(value).to_bytes(sizes[field],'little',signed=value<0)
            command(f'WRITE_MEM SRAM {symbols["barb"]&4095} '+' '.join(map(str,fixture)))

        cases = [
            ('jump_A_rise',0,24,114,0,{'spriteA':8,'xMA':13}),
            ('jump_A_land',0,24,141,0,{'spriteA':0,'xMA':16}),
            ('jump_A_done',0,24,146,0,{'joueurA':0,'Aoccupe':0}),
            ('jump_B_mirror',1,25,114,0,{'spriteB':8,'xMB':22}),
            ('walk_A_mirror_deadline',0,11,118,0,{'xA':11,'spriteA':6}),
            ('walk_A_retreat_deadline',0,17,127,0,{'xA':11,'spriteA':0}),
            ('crouch_A_before_attack',0,26,111,1,{'joueurA':27,'spriteA':9}),
            ('crouch_B_shared_timer',1,29,111,0,{'joueurB':30}),
            ('guard_A_entry_step',0,38,102,0,{'xA':11,'spriteA':4}),
            ('guard_A_attack_same_pass',0,38,102,1,{'joueurA':52,'spriteA':26}),
            ('neck_A_before_strike',0,46,120,0,{'spriteA':5}),
            ('neck_A_active_box',0,46,131,0,{'spriteA':20,'xTA':12,'xAttA':19}),
            ('middle_A_active_box',0,48,121,0,{'spriteA':23,'xMA':12,'xAttA':18}),
            ('kick_A_ordered_conditions',0,54,117,0,{'spriteA':31,'xAttA':12}),
            ('web_B_active_box',1,52,119,0,{'spriteB':29,'xAttB':20}),
            ('decap_B_recovery',1,59,159,0,{'joueurB':1,'Boccupe':0,'spriteB':0}),
            ('turn_A_facing',0,62,116,0,{'joueurA':1,'sens':9,'spriteA':39}),
            ('victory_B_pose',1,64,136,0,{'spriteB':42}),
            ('dead_A_start',0,78,100,0,{'spriteA':9,'joueurB':66,'lancerfin':0}),
            ('dead_B_start',1,78,100,0,{'spriteB':9,'joueurA':66,'lancerfin':0}),
            ('decap_A_start',0,80,100,0,{'spriteA':51,'joueurB':64,'lancerfin':0}),
            ('decap_A_damage',0,68,100,0,{'joueurA':80,'vieA':0,'spriteA':51,'xSPRt':15,'scoreB':250}),
            ('decap_A_damage_reverse',0,70,100,0,{'joueurA':81,'vieA':0,'scoreB':250}),
            ('decap_B_damage',1,68,100,0,{'joueurB':80,'vieB':0,'scoreA':250}),
            ('decap_B_damage_reverse',1,70,100,0,{'joueurB':81,'vieB':0,'scoreA':250}),
            ('hit_A_damage',0,68,100,0,{'joueurA':69,'vieA':11,'serpentA':1,'choixTOUCHE':1}),
            ('knock_A_damage',0,72,100,0,{'joueurA':73,'vieA':11,'scoreB':250,'sangA':0}),
            ('hit_A_hold',0,69,116,0,{'spriteA':58}),
            ('fall_A_hold',0,73,121,0,{'spriteA':59}),
            ('boss_A_finished',0,82,187,0,{'joueurA':84}),
            ('boss_B_projectile',1,82,186,0,{'xAttB':32}),
            ('clash_A_distance',0,76,100,0,{'joueurA':43,'choixCLING':1}),
            ('clash_B_mirror',1,77,100,0,{'joueurB':41,'choixCLING':1}),
            ('idle_A_deadline',0,2,108,0,{'spriteA':1}),
        ]
        results=[]
        report['avr_gameplay_cases']=results
        for name,player,state,time_value,attack,expected in cases:
            run_to('BarbarianLogicPostB' if player else 'BarbarianLogicPostAPreB')
            values = dict(temps=time_value,reftemps=100,reftempsB=110 if name=='crouch_B_shared_timer' else 100,
                          GOTOU=24 if player else 26,partie=2,sens=6,jeu=1,
                          xA=12,xB=21,yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
                          vieA=12,vieB=12,Aoccupe=1,Boccupe=1,
                          joueurA=0 if player else state,joueurB=state if player else 0,
                          attaqueA=attack if not player else 0,attaqueB=attack if player else 0,
                          randSeed=1234,spriteA=5,spriteB=5,lancerfin=1,distance=9)
            if name.startswith('decap_A_damage'):values.update(joueurB=59 if name.endswith('reverse') else 58,decapiteA=1)
            if name.startswith('decap_B_damage'):values.update(joueurA=59 if name.endswith('reverse') else 58,decapiteB=1)
            if name=='hit_A_damage':values.update(joueurB=48)
            if name=='knock_A_damage':values.update(joueurB=54)
            if name=='clash_B_mirror':values.update(sens=9,xA=21,xB=12)
            set_state(values)
            run_to('BarbarianPostDisplayLogic' if player else 'BarbarianLogicPostB')
            observed={key:read_field(key,sizes[key]) for key in expected}
            assert observed==expected,(name,expected,observed)
            results.append(dict(name=name,observed=observed))
        run_to('BarbarianTick')
        set_state(dict(GOTOU=16,temps=300,reftempsB=77,xA=20,xB=10,scoreA=12345,scoreB=456))
        run_to('BarbarianLogicPreA')
        expected=dict(xA=1,xB=36,xFA=24,xFB=10,reftempsB=77,scoreA=12345,
                      lancerintro=1,lancerfin=1,serpentA=1,serpentB=1,temps=1)
        observed={key:read_field(key,sizes[key]) for key in expected}
        assert observed==expected,('round_reset',expected,observed)
        results.append(dict(name='round_reset',observed=observed))
        run_to('BarbarianPostDisplayLogic')
        set_state(dict(temps=1000,chrono=1000,GOTOU=0,serpentA=1,serpentB=1,chronometre=45,
                       xA=12,xB=21,yFA=15,yFB=15,partie=2,jeu=1))
        run_to('BarbarianTick')
        assert read_field('serpentA')==1 and read_field('serpentB')==1
        results.append(dict(name='source_serpent_flags',observed=dict(serpentA=1,serpentB=1)))
        sprite_ids={name:int(number) for name,number in re.findall(r'#define\s+(SPR_\w+)\s+(\d+)',
                                                                (ROOT/'data/sprite-ids.inc').read_text())}
        def table(path,name):
            text=re.sub(r'/\*.*?\*/','',path.read_text(),flags=re.S)
            body=re.search(r'\b'+name+r'\[[^;]*?=\s*\{(.*?)\};',text,re.S)[1]
            return list(map(int,re.findall(r'\d+',body)))
        directory=ROOT/'data/sprite-spanfmt.inc';ids=ROOT/'data/sprite-ids.inc'
        sprite_offsets=table(directory,'barbSpriteOffsets')
        sprite_colors=table(directory,'barbSpriteOraclePalettes')
        widths=table(ids,'sprite_widths');heights=table(ids,'sprite_heights')
        sprite_data=(ROOT/'data/BARB-SPR.DAT').read_bytes()
        def spi(address,size):
            data=bytearray()
            while len(data)<size:
                data.extend(command(f'READ_MEM SPIRAM {address+len(data)} {min(256,size-len(data))}')['values'])
            return data
        def check_actor_pixels(sprites,capture=False,ending=0):
            camera_byte=memory(symbols['camera'],1)[0]
            world=raw_spi(REGIONS['background'],13696)
            sprites=screen_actors(sprites)
            expected=bytearray(b''.join(world[y*107+camera_byte:y*107+camera_byte+80] for y in range(128)))
            for at in range(0,len(sprites),6):
                x=int.from_bytes(sprites[at:at+2],'little',signed=True)
                y=int.from_bytes(sprites[at+2:at+4],'little',signed=True)
                frame,flags=sprites[at+4:at+6];pos=sprite_offsets[frame]
                for sy in range(heights[frame]):
                    left,right=sprite_data[pos:pos+2];pos+=2
                    if left==255:continue
                    for sx in range(left,right):
                        code=(sprite_data[pos+(sx-left)//4]>>(6-(sx-left)%4*2))&3
                        dx=x+(widths[frame]-1-sx if flags&128 else sx);dy=y+sy
                        if not code or not (0<=dx<160 and 0<=dy<128):continue
                        color=sprite_colors[frame*3+code-1]
                        if flags&1 and color==1:color=6
                        if flags&1 and color==2:color=9
                        p=dy*80+dx//2
                        expected[p]=(expected[p]&240)|color if dx&1 else (expected[p]&15)|(color<<4)
                    pos+=(right-left+3)//4
                steel=list(json.loads((ROOT/'data/steel-masks.json').read_text()).values())[frame] if at<12 else []
                for sx,sy in steel:
                    dx=x+(widths[frame]-1-sx if flags&128 else sx);dy=y+sy
                    if not (0<=dx<160 and 0<=dy<128):continue
                    p=dy*80+dx//2
                    expected[p]=(expected[p]&240)|7 if dx&1 else (expected[p]&15)|112
                level=(flags>>2)&3
                edge=list(json.loads((ROOT/'data/blade-masks.json').read_text()).values())[frame]
                for sx,sy in edge[:(len(edge)*level+2)//3]:
                    dx=x+(widths[frame]-1-sx if flags&128 else sx);dy=y+sy
                    if not (0<=dx<160 and 0<=dy<128):continue
                    p=dy*80+dx//2
                    expected[p]=(expected[p]&240)|3 if dx&1 else (expected[p]&15)|48
            oracle_foreground(expected,world,camera_byte)
            def stamp_mask(index,origin,shift=0,mirror=False):
                meta=json.loads((ROOT/'data/blood.json').read_text())
                for x,y,n in meta['commands'][index]:
                    y+=shift
                    if not 24<=y<110:continue
                    if mirror:x=-x-n
                    for dx in range(max(0,origin+x+26-camera_byte*2),min(160,origin+x+n+26-camera_byte*2)):
                        at=y*80+dx//2
                        expected[at]=(expected[at]&240)|3 if dx&1 else (expected[at]&15)|48
            if 'bloodVictim' in symbols and memory(symbols['bloodVictim'],1)[0]:
                meta=json.loads((ROOT/'data/blood.json').read_text())
                variant=memory(symbols['bloodVariant'],1)[0];f=memory(symbols['bloodFrame'],1)[0]
                origin=int.from_bytes(memory(symbols['bloodX'],2),'little',signed=True)
                mirror=memory(symbols['bloodMirror'],1)[0]
                stamp_mask(variant*meta['stride']+f,origin,mirror=mirror)
            if 'bloodEffect' in symbols:
                signed=lambda name:int.from_bytes(memory(symbols['barb']+offsets[name],sizes[name]),'little',signed=True)
                stride=json.loads((ROOT/'data/blood.json').read_text())['stride']
                if (read_field('joueurA') in (80,81) or read_field('joueurB') in (80,81)) and signed('xSPRt')<320 and 24<=signed('ySPRt')-60<110:
                    frame=12+((read_field('frame',2)>>1)&7)+(8 if read_field('numerotete')==3 else 0)
                    stamp_mask(8*stride+frame,(int((signed('xSPRt')-40)*2/3)+4)&~1,signed('ySPRt')-124)
                for i,p in enumerate(('A','B')):
                    state=read_field('joueur'+p)
                    age=(read_field('temps',2)-read_field('reftemps' if i==0 else 'reftempsB',2))&65535
                    mirror=i==1 if read_field('sens')==6 else i==0
                    if state in (78,79,80,81) and read_field('gnome') and not read_field('gnometire'):
                        x=int.from_bytes(memory(symbols['walkPosition']+i*2,2),'little',signed=True)>>4
                        stamp_mask(8*stride+28+(((read_field('frame',2)>>1)^read_field('xGNOME'))&3),(x+(-9 if mirror else 36))&~1,41,not mirror)
                    elif read_field('sang'+p) and age<24 and (state in (69,71,73,75) or state in (78,79) and not read_field('gnome')):
                        if 'motionY' in symbols:
                            x=int.from_bytes(memory(symbols['walkPosition']+i*2,2),'little',signed=True)>>4
                            y=int.from_bytes(memory(symbols['motionY']+i*2,2),'little',signed=True)>>4
                            origin=(x+13)&~1;wound_y=y+(38 if state in (69,71) else 54)
                        else:origin=(int((signed('x'+p)-6)*16/3)+13)&~1;wound_y=70 if state in (69,71) else 86
                        stamp_mask(8*stride+age//2,origin,wound_y-64,not mirror if state in (78,79) else mirror)
            # Foreground columns occlude both fighters and airborne blood.
            oracle_foreground(expected,world,camera_byte)
            if ending==1:
                for sy in range(22,50):
                    for sx in range(122-camera_byte*2,138-camera_byte*2):
                        if not 0<=sx<160:continue
                        at=sy*80+sx//2
                        expected[at]&=240 if sx&1 else 15
            if ending:
                from PIL import Image
                name='win' if ending==1 else 'lose';left=40 if ending==1 else 32
                for half in (1,2):
                    art=Image.open(ROOT/f'resources/gfx/ending-{name}{half}.png').convert('RGBA')
                    for y in range(8):
                        for x in range(art.width):
                            dx=left+(half-1)*art.width+x;at=y*80+dx//2
                            pixel=art.getpixel((x,y))
                            if pixel[3]<128 or pixel[:3]==(255,0,218):continue
                            color=7 if pixel[:3]==(255,255,255) else 0
                            expected[at]=(expected[at]&240)|color if dx&1 else (expected[at]&15)|(color<<4)
            if not ending:oracle_health(expected)
            actual=projected_view(int.from_bytes(memory(symbols['front'],2),'little'))
            assert actual==expected,'AVR four-actor framebuffer differs from independent pixel oracle'
            if capture:
                from PIL import Image
                palette=memory(symbols['walk_palette'],16);rgb=[]
                for byte in actual:
                    for color in (byte>>4,byte&15):
                        dac=palette[color];rgb.append(((dac&7)*255//7,((dac>>3)&7)*255//7,(dac>>6)*85))
                image=Image.new('RGB',(160,128));image.putdata(rgb)
                image.resize((640,512),Image.Resampling.NEAREST).save(work/(capture if isinstance(capture,str) else 'gnome-head.png'))
        if (ROOT/'data/platform-layout.h').exists():
            for name,pose,facing,wanted in [
                ('crop_standing_anchors',0,6,[(32,32),(80,32)]),
                ('crop_wide_mirror_anchor',35,4,[(27,32),(80,32)])]:
                run_to('BarbarianRenderFrame')
                set_state(dict(xA=12,xB=21,yFA=15,yFB=15,sens=facing,spriteA=pose,spriteB=pose))
                run_to('BarbarianTick');rendered_sprites=screen_actors(memory(symbols['spr'],12))
                observed=[(int.from_bytes(rendered_sprites[n:n+2],'little',signed=True),
                           int.from_bytes(rendered_sprites[n+2:n+4],'little',signed=True)) for n in (0,6)]
                assert observed==wanted,(name,wanted,observed)
                results.append(dict(name=name,observed=observed))
        rendered=None
        for hold in (False,True):
            run_to('BarbarianRenderFrame')
            set_state(dict(xA=12,xB=21,yFA=15,yFB=15,sens=6,spriteA=58 if hold else 14,spriteB=59 if hold else 16))
            run_to('BarbarianTick')
            sprites=memory(symbols['spr'],12)
            current=(sprites[4],sprites[5]&129,sprites[10],sprites[11]&129)
            if hold: assert current==rendered,('held_reaction_images',rendered,current)
            else:
                assert current[0]==sprite_ids['SPR_ROLL2'] and current[2]==sprite_ids['SPR_ROLL1'],current
                assert current[1]&128 and not current[3]&128,current
                rendered=current
            results.append(dict(name='held_reaction_images' if hold else 'reverse_roll_images',observed=list(current)))
        # Numeric headbutt poses must never select the headless victim art.
        for pose,art in [(32,'SPR_HEADBUTT1'),(33,'SPR_HEADBUTT2'),
                         (51,'SPR_DECAP1'),(52,'SPR_DECAP2'),(53,'SPR_DECAP3'),(54,'SPR_DECAP4')]:
            for facing in (6,9):
                run_to('BarbarianRenderFrame')
                set_state(dict(xA=12,xB=21,yFA=15,yFB=15,sens=facing,spriteA=pose,spriteB=pose))
                run_to('BarbarianTick');sprites=memory(symbols['spr'],12)
                assert sprites[4]==sprites[10]==sprite_ids[art],(pose,facing,list(sprites))
                assert memory(symbols['nextSprite'],1)[0]==2
                results.append(dict(name=f'pose_{pose}_facing_{facing}',art=art))
        # Fighters, detached head, then gnome: source draw order and camera.
        for victim in ('A','B'):
            for frame in range(1,7):
                run_to('BarbarianRenderFrame')
                values=dict(xA=12,xB=21,yFA=15,yFB=15,sens=6,spriteA=51,spriteB=0,
                            xSPRt=144,ySPRt=135,numerotete=frame,gnome=1,xGNOME=18,numerognome=(frame-1)%4+1)
                values['joueur'+victim]=80
                set_state(values)
                run_to('BarbarianTick');sprites=memory(symbols['spr'],24)
                assert memory(symbols['nextSprite'],1)[0]==4
                assert sprites[16]==sprite_ids['SPR_HEAD1']+frame-1
                assert sprites[17]==(victim=='B')
                assert sprites[22]==sprite_ids['SPR_GNOME1']+(frame-1)%4
                coords=[(int.from_bytes(sprites[n:n+2],'little',signed=True),
                         int.from_bytes(sprites[n+2:n+4],'little',signed=True)) for n in (12,18)]
                assert [(x-memory(symbols['camera'],1)[0]*2,y) for x,y in coords]==[(69,63),(64,80)],coords
                check_actor_pixels(sprites,capture=victim=='B' and frame==6)
                results.append(dict(name=f'head_gnome_{victim}_{frame}',coords=coords))
        for victim in ('A','B'):
            run_to('BarbarianLogicPostB')
            values=dict(temps=226,reftemps=100,reftempsB=100,GOTOU=30,
                        xA=12,xB=21,yFA=15,yFB=15,partie=2,jeu=1,chronometre=45)
            values['joueur'+victim]=80
            set_state(values)
            run_to('BarbarianPostDisplayLogic')
            assert read_field('gnome')==1 and read_field('xGNOME')==3
            results.append(dict(name=f'decap_spawns_gnome_{victim}',xGNOME=3))
        # Ordinary head coordinates include the original draw-time +7 offset.
        run_to('BarbarianPostDisplayLogic')
        set_state(dict(GOTOU=0,joueurA=80,xSPRt=15,ySPRt=111,partie=2))
        run_to('BarbarianTick')
        assert read_field('xSPRt',sizes['xSPRt'])==112
        assert read_field('ySPRt',sizes['ySPRt'])==118
        results.append(dict(name='head_source_anchor',xSPRt=112,ySPRt=118))
        if 'walkGroup' in symbols:
            def motion_history():
                values={'walkFrame':(200).to_bytes(2,'little'),'walkValid':bytes([1]),
                        'walkFacing':bytes([6]),'walkGroup':bytes([0,0]),
                        'walkPosition':(21*16).to_bytes(2,'little')+(92*16).to_bytes(2,'little')}
                for name,data in values.items():
                    command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,data)))
            def motion_fixture(**changes):
                values=dict(frame=201,temps=1000,chrono=1000,chronometre=45,GOTOU=0,
                            xA=11,xB=22,yFA=15,yFB=15,sens=6,partie=2,jeu=1)
                values.update(changes);set_state(values)
            def render_checked():
                before=memory(symbols['barb'],offset)
                run_to('BarbarianTick')
                assert memory(symbols['barb'],offset)==before,'Rendering mutated game state'
                front=int.from_bytes(memory(symbols['front'],2),'little')
                if 'barbScanBase' in symbols:
                    assert int.from_bytes(memory(symbols['barbScanBase'],2),'little')==front+13
                    assert memory(symbols['barbScanCamera'],1)==memory(symbols['camera'],1)
                else:
                    rows=memory(symbols['walk_scanrows'],129*3)
                    hud=int(re.search(r'#define BARB_HUD_ROWS\s+(\d+)',(ROOT/'platform/hud.h').read_text())[1])
                    expected=b''.join(bytes([0,(front+min(y,127)*107+(13 if min(y,127)<hud else memory(symbols['camera'],1)[0]))>>8,
                                              (front+min(y,127)*107+(13 if min(y,127)<hud else memory(symbols['camera'],1)[0]))&255]) for y in range(129))
                    assert rows==expected,dict(front=front,
                        mismatch=[(i,a,b) for i,(a,b) in enumerate(zip(rows,expected)) if a!=b][:12],
                        terminal=list(rows[-3:]),expected_terminal=list(expected[-3:]))
                actors=screen_actors(memory(symbols['spr'],12))
                return [int.from_bytes(actors[n:n+2],'little',signed=True) for n in (0,6)]
            for player in ('A','B'):
                run_to('BarbarianRenderFrame');motion_fixture(**{'joueur'+player:15})
                motion_history();observed=render_checked()
                assert observed==([21,90] if player=='A' else [23,91]),(player,observed)
                results.append(dict(name=f'walking_reversal_{player}',observed=observed))
            run_to('BarbarianRenderFrame');motion_fixture(sens=9,joueurA=5,joueurB=5)
            motion_history();observed=render_checked()
            assert observed==[26,85],observed
            results.append(dict(name='walking_facing_reset',observed=observed))
            run_to('BarbarianRenderFrame');motion_fixture(xA=39,joueurA=5)
            motion_history();render_checked()
            assert memory(symbols['nextSprite'],1)[0]==1
            assert int.from_bytes(memory(symbols['walkPosition'],2),'little',signed=True)==-16384
            run_to('BarbarianRenderFrame');motion_fixture(frame=202,joueurA=5)
            observed=render_checked();assert observed[0]==26 and 85<=observed[1]<=90,observed
            results.append(dict(name='walking_reentry_reset',observed=observed))
        if args.ending:
            def boss_fixture(**changes):
                values=dict(frame=500,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=0,partie=1,demo=0,IA=7,decorS=4,jeu=1,sorcier=1,sens=9,
                    xA=20,xB=8,yFA=15,yFB=15,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
                    xFA=20,xTA=20,xMA=20,xGA=20,xFB=12,xTB=12,xMB=12,xGB=12,
                    joueurA=1,joueurB=82,Boccupe=1,spriteA=0,spriteB=56,
                    chronometre=45,vieA=12,vieB=12,lancerfin=1,randSeed=1234)
                values.update(changes);set_state(values)
            command('SET_INPUT 0 0 10');command('SET_INPUT 1 0 10')
            run_to('BarbarianTick');boss_fixture()
            command(f'WRITE_MEM SRAM {symbols["barbScene"]&4095} 4')
            run_to('BarbarianRenderFrame');assert memory(symbols['barbScene'],1)[0]==5
            run_to('BarbarianTick')
            for bolt,enemy,game,boss,phase in [(14,8,1,1,0),(17,8,1,1,1),(20,8,1,1,2),
                (23,8,1,1,0),(26,8,1,1,1),(29,8,1,1,2),(32,8,1,1,0),
                (15,8,1,1,None),(26,6,1,1,None),(14,8,0,1,None),(14,8,1,0,None)]:
                run_to('BarbarianRenderFrame')
                boss_fixture(xAttB=bolt,yAttB=16,xB=enemy,jeu=game,sorcier=boss)
                before=memory(symbols['barb'],offset);run_to('BarbarianTick')
                assert memory(symbols['barb'],offset)==before
                n=memory(symbols['nextSprite'],1)[0];assert n==(2 if phase is None else 3)
                actors=memory(symbols['spr'],n*6)
                if phase is not None:
                    assert actors[16]==sprite_ids['SPR_FIRE1']+phase
                    assert int.from_bytes(actors[12:14],'little',signed=True)==(bolt-7)*16//3+26
                    assert int.from_bytes(actors[14:16],'little',signed=True)==56
                check_actor_pixels(actors,capture='boss-fire.png' if bolt==20 and phase==2 else False)
                results.append(dict(name=f'boss_fire_{bolt}_{enemy}_{game}_{boss}',phase=phase))
            # The real game loop must reach victory, not an injected ending pose.
            run_to('BarbarianTick');boss_fixture(xA=12,xTA=12,xGA=12)
            run_to('BarbarianRenderFrame')
            wanted=dict(jeu=2,joueurA=84,joueurB=85,spriteA=42,spriteB=57,xA=20,xB=13,sens=9)
            assert {k:read_field(k,sizes[k]) for k in wanted}==wanted
            assert memory(symbols['sidSong'],1)[0]==1
            run_to('BarbarianTick');actors=memory(symbols['spr'],12)
            assert memory(symbols['nextSprite'],1)[0]==2 and not actors[11]&128
            check_actor_pixels(actors,capture='ending-win.png',ending=1)
            results.append(dict(name='boss_victory_sequence',observed=wanted))
            def menu_return(mode):
                # Completed endings use a fresh confirm to return directly.
                command('SET_INPUT 0 0 5');frames(5)
                command('SET_INPUT 0 8 180')
                ready=False
                for attempt in range(24):
                    frames(5)
                    ready=(memory(symbols['barbFrontend'],1)[0]==2 and
                           memory(symbols['barbScene'],1)[0]==255 and
                           memory(symbols['walk_ready'],1)[0]==1 and
                           memory(symbols['sidSong'],1)[0]==2)
                    if ready:break
                assert ready,'Ending confirm did not finish loading mode selection within two seconds'
                frames(5);assert memory(symbols['barbFrontend'],1)[0]==2
                command('SET_INPUT 0 0 5');frames(5)
                assert memory(symbols['barbFrontend'],1)[0]==2
                for _ in range(4):
                    if memory(symbols['menuChoice'],1)[0]==mode-1:break
                    command('SET_INPUT 0 32 2');frames(3)
                    command('SET_INPUT 0 0 3');frames(3)
                command('SET_INPUT 0 1 1');frames(60)
                assert read_field('partie')==mode and read_field('demo')==0 and read_field('IA')==0
            menu_return(1)
            results.append(dict(name='victory_menu_release_and_solo_restart',passed=True))
            run_to('BarbarianTick');boss_fixture(xAttB=21,yAttB=16)
            run_to('BarbarianRenderFrame')
            assert read_field('jeu')==0 and read_field('joueurA')==82 and read_field('joueurB')==83
            assert read_field('spriteB')==56
            frames(115)
            assert read_field('jeu')==0 and read_field('joueurA')==84
            assert memory(symbols['sidSong'],1)[0]==3
            n=memory(symbols['nextSprite'],1)[0];assert n==2
            check_actor_pixels(memory(symbols['spr'],n*6),capture='ending-lose.png',ending=2)
            results.append(dict(name='boss_defeat_completed_sequence',song=3))
            menu_return(2)
            results.append(dict(name='defeat_menu_release_and_versus_restart',passed=True))
        if args.blood:
            samples=[];pristine=None;late=None
            run_to('BarbarianTick')
            set_state(dict(GOTOU=8,decorS=2,sorcier=0,joueurA=0,joueurB=0,jeu=1,partie=2))
            for age in (0,18,42,84,120,180,186,18):
                run_to('BloodUpdate')
                set_state(dict(frame=500+age,temps=1000+age,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,sorcier=0,demo=0,IA=0,xA=12,xB=21,yFA=15,yFB=15,
                    joueurA=80,joueurB=64,spriteB=42,spriteA=51 if age<36 else 52 if age<71 else 53 if age<81 else 54,
                    sens=6,gnome=0,xSPRt=321,vieA=12,vieB=0))
                if pristine is None:
                    pristine=b''.join(raw_spi(FLOOR_BACKUP,856)[y*107+13:y*107+93] for y in range(8))
                    assert ground_view()==pristine,'Floor backup differs before blood starts'
                run_to('BarbarianRenderFrame')
                before=memory(symbols['barb'],offset)
                run_to('BarbarianReadInput')
                assert memory(symbols['barb'],offset)==before,'Blood render changed canonical state'
                n=memory(symbols['nextSprite'],1)[0]
                check_actor_pixels(memory(symbols['spr'],n*6),capture=f'blood-{age}.png')
                ground=ground_view()
                samples.append(dict(age=age,red_pixels=sum((b>>4==3)+(b&15==3) for b in ground)))
                if age==84:late=ground
                if age==180:assert ground!=late,'Final corpse did not continue pooling'
                if age==186:assert ground!=pristine,'Settled blood was lost'
                if age==18:assert ground==pristine,('Rewound death left permanent blood',
                    memory(symbols['bloodFrame'],1)[0],memory(symbols['bloodNext'],1)[0],
                    sum(a!=b for a,b in zip(ground,pristine)))
            run_to('BloodUpdate');set_state(dict(joueurA=0,joueurB=0,GOTOU=101,decorS=2,chronometre=45))
            run_to('BarbarianRenderFrame');assert ground_view()==pristine
            report['blood']=dict(passed=True,samples=samples,late_pool=True,rewind_cleanup=True)
            results.append(dict(name='blood_spray_pool_and_rewind',passed=True))
            effects=[]
            for name,attack,damage,bloody,life in [
                    ('sword_high',48,68,1,2),('sword_low',50,72,1,2),
                    ('kick',54,72,0,2),('headbutt',56,72,0,2),
                    ('fatal_sword',48,68,1,1),('fatal_kick',54,72,0,1),
                    ('fatal_headbutt',56,72,0,1)]:
                run_to('BarbarianLogicPostAPreB')
                old_blades=memory(symbols['bladeLevel'],2) if 'bladeLevel' in symbols else None
                set_state(dict(frame=4000,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=26,decorS=2,chronometre=45,partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,
                    sens=6,joueurA=damage,joueurB=attack,spriteA=44,spriteB=0,vieA=life,vieB=12,
                    lancerfin=1,decapiteA=1,xSPRt=321,xFA=16,xTA=16,xMA=16,xGA=16,
                    xFB=25,xTB=25,xMB=25,xGB=25,yTA=16,yTB=16,yMA=18,yMB=18,yGA=20,yGB=20,
                    yAttA=14,yAttB=14,xAttA=1,xAttB=25))
                run_to('BarbarianLogicPostB')
                assert read_field('sangA')==bloody,(name,read_field('sangA'))
                if old_blades is not None:
                    assert memory(symbols['bladeLevel'],2)==bytes([old_blades[0],3 if read_field('joueurA') in (80,81) else min(3,old_blades[1]+bloody)]),(name,'stain assigned to wrong fighter')
                run_to('BloodUpdate');run_to('BarbarianRenderFrame')
                before=memory(symbols['barb'],offset);run_to('BarbarianReadInput')
                assert memory(symbols['barb'],offset)==before
                assert memory(symbols['bloodEffect'],1)[0]==bloody*2,(name,
                    memory(symbols['bloodEffect'],1)[0],{k:read_field(k,sizes[k]) for k in
                    ('joueurA','joueurB','sangA','sangB','temps','reftemps','reftempsB','frame','ySPRt','xSPRt')})
                n=memory(symbols['nextSprite'],1)[0]
                check_actor_pixels(memory(symbols['spr'],n*6),capture=f'{name}-blood.png')
                results.append(dict(name=f'blood_{name}_source_damage',passed=True))
                effects.append(dict(name=name,emits_blood=bool(bloody)))
            for name,pose,y in [('air',1,135),('bounce',3,159),('offscreen',3,159)]:
                run_to('BloodUpdate')
                set_state(dict(frame=4106,temps=1006,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,
                    sens=6,joueurA=80,joueurB=64,spriteA=51,spriteB=42,vieA=0,vieB=12,
                    xSPRt=321 if name=='offscreen' else 144,ySPRt=y,numerotete=pose))
                run_to('BarbarianRenderFrame');before=memory(symbols['barb'],offset)
                run_to('BarbarianReadInput');assert memory(symbols['barb'],offset)==before
                assert memory(symbols['bloodEffect'],1)[0]==(name!='offscreen')
                n=memory(symbols['nextSprite'],1)[0]
                check_actor_pixels(memory(symbols['spr'],n*6),capture=f'head-{name}-blood.png')
                results.append(dict(name=f'blood_head_{name}',passed=True))
            report['blood_effects']=dict(passed=True,source_damage=effects,head_drips=True,bounce_splash=True,
                offscreen_cleanup=True,gameplay_immutable=True)
            if 'bladeLevel' in symbols:
                for player in range(2):
                    for level in range(4):
                        run_to('BloodUpdate')
                        set_state(dict(frame=4200+level,temps=1200,reftemps=1000,reftempsB=1000,chrono=1200,
                            GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,xA=12,xB=25,yFA=15,yFB=15,
                            sens=6,spriteA=0,spriteB=0,xSPRt=321))
                        levels=[0,0];levels[player]=level
                        command(f'WRITE_MEM SRAM {symbols["bladeLevel"]&4095} '+' '.join(map(str,levels)))
                        run_to('BarbarianRenderFrame');before=memory(symbols['barb'],offset)
                        run_to('BarbarianReadInput');assert memory(symbols['barb'],offset)==before
                        check_actor_pixels(memory(symbols['spr'],12),capture=f'blade-{player}-{level}.png')
                        assert [((memory(symbols['spr']+i*6+5,1)[0]>>2)&3) for i in range(2)]==levels
                        results.append(dict(name=f'blade_player_{player}_level_{level}',passed=True))
                run_to('BarbarianTick')
                set_state(dict(GOTOU=8,decorS=2,partie=2,jeu=1))
                run_to('BarbarianLogicPostAPreB');assert memory(symbols['bladeLevel'],2)==bytes(2)
                results.append(dict(name='blade_round_reload_clears_both',passed=True))
                report['blade_stains']=dict(passed=True,levels=4,players=2,source_damage=True,round_reset=True)
        if args.drag:
            palettes=json.loads((ROOT/'data/enemy-palettes.json').read_text())
            for level in range(8):
                run_to('BloodUpdate')
                set_state(dict(frame=1500+level,temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,
                    GOTOU=101,decorS=2,chronometre=45,partie=1,IA=level,jeu=1,xA=12,xB=24,yFA=15,yFB=15,sens=6))
                run_to('BarbarianRenderFrame');before=memory(symbols['barb'],offset)
                run_to('BarbarianReadInput');assert memory(symbols['barb'],offset)==before
                pal=memory(symbols['walk_palette'],16)
                assert [pal[6],pal[9]]==palettes[level]['dac'],(level,list(pal))
                n=memory(symbols['nextSprite'],1)[0]
                check_actor_pixels(memory(symbols['spr'],n*6),capture=f'enemy-{level}.png')
                results.append(dict(name=f'enemy_palette_{level}',observed=[pal[6],pal[9]]))
            motion=[];floor_before=None;floor_half=None
            for step in range(145):
                run_to('BloodUpdate')
                cell=12 if step==0 else 13+(step-1)//12
                set_state(dict(frame=2000+step,temps=1400+step,reftemps=1000 if step==0 else 1400+(step//25)*25,reftempsB=1000,chrono=1400,
                    GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,xA=cell,xB=30,yFA=15,yFB=15,sens=6,
                    joueurA=80,joueurB=64,spriteA=54,spriteB=42,gnome=1,gnometire=1 if step==0 else 0,
                    xGNOME=cell+6,numerognome=1+(step//6)%4,xSPRt=321))
                run_to('BarbarianRenderFrame');before=memory(symbols['barb'],offset)
                run_to('BarbarianReadInput');assert memory(symbols['barb'],offset)==before
                actor=memory(symbols['spr'],6);motion.append(int.from_bytes(actor[:2],'little',signed=True))
                if step==0:floor_before=ground_view()
                if step==48:floor_half=ground_view()
            floor_after=ground_view()
            red=lambda data:sum(int(b>>4==3)+int(b&15==3) for b in data)
            extra=red(floor_after)-red(floor_before)
            assert 0<extra<=128,('Bounded three-droplet trail density',extra)
            differences=[b-a for a,b in zip(motion,motion[1:])]
            assert min(differences)>=0 and max(differences)<=1 and sum(d!=0 for d in differences)>=30,motion
            n=memory(symbols['nextSprite'],1)[0]
            check_actor_pixels(memory(symbols['spr'],n*6),capture='drag-trail.png')
            run_to('BloodUpdate')
            set_state(dict(frame=2048,temps=1448,reftemps=1000,reftempsB=1000,chrono=1400,
                GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,xA=16,xB=30,yFA=15,yFB=15,sens=6,
                joueurA=80,joueurB=64,spriteA=54,spriteB=42,gnome=1,gnometire=0,xGNOME=22,xSPRt=321))
            run_to('BarbarianRenderFrame');run_to('BarbarianReadInput')
            assert ground_view()==floor_half,'Drag rewind retained future droplets'
            report['drag']=dict(passed=True,ticks=144,position_changes=sum(d!=0 for d in differences),
                maximum_pixel_jump=max(differences),new_blood_pixels=extra,rewind_cleanup=True)
            results.append(dict(name='smooth_drag_sparse_trail_and_rewind',passed=True))
            run_to('BloodUpdate');set_state(dict(GOTOU=101,decorS=2,chronometre=45,jeu=1))
            run_to('BarbarianRenderFrame')
            ko_motion=[];ko_half=None;ko_before=None
            for step in range(49):
                run_to('BloodUpdate');cell=12 if step==0 else 13+(step-1)//12
                set_state(dict(frame=3000+step,temps=2400+step,reftemps=2000 if step==0 else 2400+(step//25)*25,
                    reftempsB=2000,chrono=2400,GOTOU=101,decorS=2,chronometre=45,partie=2,jeu=1,
                    xA=cell,xB=30,yFA=15,yFB=15,sens=6,joueurA=78,joueurB=66,spriteA=50,spriteB=42,
                    gnome=1,gnometire=1 if step==0 else 0,xGNOME=cell+6,numerognome=1+(step//6)%4,xSPRt=321))
                run_to('BarbarianRenderFrame');before=memory(symbols['barb'],offset)
                run_to('BarbarianReadInput');assert memory(symbols['barb'],offset)==before
                ko_motion.append(int.from_bytes(memory(symbols['spr'],2),'little',signed=True))
                if step==0:
                    ko_before=ground_view()
                    assert ko_before==b''.join(raw_spi(FLOOR_BACKUP,856)[y*107+13:y*107+93] for y in range(8)),'Knockout emitted a decapitation pool'
                if step==24:ko_half=ground_view()
            extra=red(ground_view())-red(ko_before)
            delta=[b-a for a,b in zip(ko_motion,ko_motion[1:])]
            assert 0<extra<=64 and min(delta)>=0 and max(delta)<=1,(extra,ko_motion)
            n=memory(symbols['nextSprite'],1)[0]
            check_actor_pixels(memory(symbols['spr'],n*6),capture='drag-knockout.png')
            run_to('BloodUpdate')
            set_state(dict(frame=3024,temps=2424,reftemps=2400,reftempsB=2000,chrono=2400,GOTOU=101,
                decorS=2,chronometre=45,partie=2,jeu=1,xA=14,xB=30,yFA=15,yFB=15,sens=6,joueurA=78,
                joueurB=66,spriteA=50,spriteB=42,gnome=1,gnometire=0,xGNOME=20,xSPRt=321))
            run_to('BarbarianRenderFrame');run_to('BarbarianReadInput')
            assert ground_view()==ko_half,'KO rewind emitted a decapitation pool'
            report['knockout_drag']=dict(passed=True,maximum_pixel_jump=max(delta),new_blood_pixels=extra,rewind_cleanup=True)
            results.append(dict(name='knockout_drag_sparse_trail_without_spray',passed=True))
        report['avr_gameplay_cases']=results
    if args.consistent_motion:
        command('SET_INPUT 0 0 1');command('SET_INPUT 1 0 1')
        base=dict(temps=1000,reftemps=1000,reftempsB=1000,chrono=1000,GOTOU=101,
            partie=2,jeu=1,demo=0,xA=11,xB=23,yFA=15,yFB=15,sens=6,
            vieA=12,vieB=12,chronometre=45,xSPRt=321)
        def motion_draw(values,reset=False):
            run_to('BarbarianRenderFrame');set_state(dict(base,**values))
            if reset:command(f'WRITE_MEM SRAM {symbols["walkValid"]&4095} 0')
            saved=memory(symbols['barb'],offset);run_to('BarbarianReadInput')
            assert memory(symbols['barb'],offset)==saved,'Motion changed canonical gameplay'
            return memory(symbols['spr'],memory(symbols['nextSprite'],1)[0]*6)
        def point(actors,player):
            return tuple(int.from_bytes(actors[player*6+k:player*6+k+2],'little',signed=True)-(26 if k==0 else 0) for k in (0,2))
        maximum_x=maximum_y=0;motion_cases=0
        for player in range(2):
            side='AB'[player]
            for state in (0,24,26,32,48,58,69,71,73,75,76,77):
                old=point(motion_draw(dict(frame=1000),True),player)
                change={'joueur'+side:state,'x'+side:base['x'+side]+1}
                if state==24:change['yF'+side]=14
                same=point(motion_draw(dict(frame=1000,**change)),player)
                assert same==old,('Zero time advanced motion',side,state,old,same)
                for tick in range(1,5):
                    current=point(motion_draw(dict(frame=1000+tick,**change)),player)
                    dx,dy=abs(current[0]-old[0]),abs(current[1]-old[1])
                    assert dx<=2 and dy<=4,(side,state,tick,old,current)
                    maximum_x=max(maximum_x,dx);maximum_y=max(maximum_y,dy);old=current
                assert old[0]==(base['x'+side]+1-6)*16//3
                if state==24:
                    assert old[1]==24
                    change['joueur'+side]=0;change['yF'+side]=15
                    for tick in (5,6):
                        current=point(motion_draw(dict(frame=1000+tick,**change)),player)
                        assert abs(current[1]-old[1])<=4;old=current
                    assert old[1]==32
                motion_cases+=1
        old=point(motion_draw(dict(frame=1000,gnome=1,xGNOME=18,numerognome=1),True),2)[0]
        gnome_max=0
        for tick in range(1,13):
            current=point(motion_draw(dict(frame=1000+tick,gnome=1,xGNOME=19,numerognome=1)),2)[0]
            gnome_max=max(gnome_max,abs(current-old));old=current
        assert gnome_max<=1 and old==69
        report['consistent_motion']=dict(passed=True,cases=motion_cases,
            canonical_immutable=True,unfiltered_cell_jump=6,maximum_x_per_tick=maximum_x,
            maximum_y_per_tick=maximum_y,gnome_maximum_step=gnome_max,zero_time_stable=True)
    if 'sidPackets' in symbols:
        report['sid_music'].update(final_underruns=memory(symbols['audio_music_underruns'],1)[0],
            final_loops=int.from_bytes(memory(symbols['sidLoops'],2),'little'))
        assert not report['sid_music']['final_underruns'],report['sid_music']
    stack_at=stack_low;canary=bytearray()
    while stack_at<stack_high:
        n=min(128,stack_high-stack_at,4096-(stack_at&4095))
        canary.extend(memory(stack_at,n));stack_at+=n
    untouched=next((i for i,v in enumerate(canary) if v!=165),len(canary))
    report['stack_watermark']=dict(static_headroom=4352-stack_low,untouched_margin=untouched,
        observed_stack_bytes=4352-stack_low-untouched)
    assert untouched>=128,report['stack_watermark']
    report.update(passed=True, simulation_before=first, simulation_after=second,
                  rom_first_sector=sector, observed_video_fields=780+(660 if args.performance else 0))
    print(json.dumps({key:value for key,value in report.items() if key!='avr_gameplay_cases'} |
                     {'avr_cases_passed':len(report.get('avr_gameplay_cases',[]))}))
finally:
    (work / 'results.json').write_text(json.dumps(report, indent=2) + '\n')
    if stream:
        stream.close()
    if sock:
        sock.close()
    proc.terminate()
    proc.wait(timeout=10)

