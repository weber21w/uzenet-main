from emulator_fixture import startup_info
"""Isolated, reproducible loading/parallax experiment; never publishes a ROM.

Flat mode is a frozen stage snapshot, not a gameplay-parity implementation.
All variants retain the existing full redraw on camera movement.
"""
import hashlib, json, os, shutil, socket, subprocess, sys, time
from pathlib import Path
import numpy as np
from emulator_api import Api

ROOT = Path(__file__).resolve().parents[1]
BASE = ROOT / 'build/actors'
STUDY = ROOT / 'build/render-loading-study'
WORK = STUDY / 'project'
OUT = WORK / 'build/actors'
HZ = 28636360
MARKS = ['begin', 'graphics', 'resident_audio', 'music', 'arena', 'bosses', 'throws', 'done']

def marker(name):
    return '__asm__ __volatile__(".global study_' + name + '\\nstudy_' + name + ':" ::: "memory");\n    '

def prepare(mode):
    OUT.mkdir(parents=True, exist_ok=True)
    for folder in ('tools', 'actor_video'):
        shutil.copytree(ROOT / folder, WORK / folder, dirs_exist_ok=True)
    for p in BASE.iterdir():
        if p.is_file() and p.suffix in ('.h', '.json', '.DAT'):
            shutil.copy2(p, OUT / p.name)
    path = WORK / 'actor_video/main.c'
    source = path.read_text()
    if 'static u8 Load(u8 frontend){' in source:
        start = source.index('static u8 Load(u8 frontend){')
        end = source.index('static void Simulation(void)', start)
        part = source[start:end]
        boundaries = [
            ('begin', 'if(frontend==1&&boss_music_overwritten)'),
            ('graphics', 'for(u32 a=graphics_hidden;'),
            ('resident_audio', 'if(!mk_audio_loaded){'),
            ('music', 'if(music_size){'),
            ('arena', 'if(arena_size){'),
            ('bosses', 'if(frontend==0&&(mk_roster[0]>=7'),
            ('throws', 'if(frontend==0){'),
            ('done', 'if(frontend!=2)Read(0,walk_palette,16);'),
        ]
        for name, needle in boundaries:
            assert part.count(needle) == 1, needle
            part = part.replace(needle, marker(name) + needle)
        path.write_text(source[:start] + part + source[end:])
    path = WORK / 'actor_video/world.inc'
    world = path.read_text()
    if mode == 'locked_depth':
        world = world.replace('s16 x=world_offsets[speed];', 's16 x=mk_camera;')
        world = world.replace('if(stage==2&&!layer&&line>=18&&line<78)', 'if(0)')
    elif mode == 'flat_snapshot':
        a = world.index('    u8 n=(hi-lo)/2;', world.index('static void WorldRow'))
        b = world.index('\nstatic u8 WorldDirty', a)
        world = world[:a] + '''    /* Host precombines both planes into scratch space in the arena bank. */
    Read(60UL*65536+(u16)line*128+(mk_camera+lo)/2,row,(hi-lo)/2);
}
''' + world[b:]
        a = world.index('static u8 WorldDirty')
        world = world[:a] + 'static u8 WorldDirty(void){return 0;}\n'
    path.write_text(world)
    env = dict(os.environ, UZENET_FIRMWARE=str(ROOT.parents[1] / 'custom-firmware'))
    p = subprocess.run([sys.executable, str(WORK / 'tools/build_actors.py')], env=env,
                       capture_output=True, text=True)
    if p.returncode: raise RuntimeError(p.stdout + p.stderr)

def measure(mode):
    sym = {p[-1]: int(p[0], 16) for l in (OUT/'MK.sym').read_text().splitlines()
           if len(p := l.split()) in (3,4)}
    run_dir = STUDY / mode
    run_dir.mkdir(exist_ok=True)
    shutil.copy2(ROOT/'default/cuzebox-sfa2.exe', run_dir/'cuzebox.exe')
    shutil.copy2(OUT/'MORTALK1.UZE', run_dir/'MORTALK1.UZE')
    shutil.copy2(OUT/'MK.sym', run_dir/'MK.sym')
    with socket.socket() as s:
        s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
    (run_dir/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nDisplayGameOnly=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=8\nFrameMerge=0\nRenderPath=3\nAudioMasterVolume=100\n')
    startup=startup_info()
    proc=subprocess.Popen([str(run_dir/'cuzebox.exe'),str(run_dir/'MORTALK1.UZE')],cwd=run_dir,startupinfo=startup,stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL)
    api=None
    result={'mode':mode,'rom_sha256':hashlib.sha256((OUT/'MORTALK1.UZE').read_bytes()).hexdigest()}
    try:
        for _ in range(125):
            try: api=Api(port,False);break
            except OSError:time.sleep(.2)
        assert api
        def run(name):
            api.command('STEP_INTO');api.wait()
            api.command(f'RUN_TO {sym[name]//2}');api.wait()
            assert api.command('READ_REGS')['pc'] & 0x7fff == sym[name]//2, name
        def write(name,values):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,values)))
        def number(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name]&4095,n),'little')
        def cycles():return api.command('READ_REGS')['cycle']
        def load_times():
            if 'mk_graphics_loaded' in sym:
                points=[]
                for name in ('mk_loading_ready','mk_graphics_loaded','mk_assets_loaded'):
                    run(name);points.append(cycles())
                return dict(graphics_and_setup=((points[1]-points[0])&0xffffffff)/HZ,
                            remaining=((points[2]-points[1])&0xffffffff)/HZ)
            points=[]
            for name in MARKS:
                run('study_'+name);points.append(cycles())
            return {MARKS[i]:((points[i+1]-points[i])&0xffffffff)/HZ for i in range(len(points)-1)}
        result['boot_load_seconds']=load_times()
        run('mk_front_ready');write('mk_front_state',[4]);write('mk_game_mode',[1])
        result['match_load_seconds']=load_times()
        run('mk_presented');api.fight_ready(sym)
        write('mk_hold',[1,1]);write('mk_x',[44,68]);write('mk_camera',[48])
        meta=json.loads((BASE/'world.json').read_text());data=(BASE/'WORLD.DAT').read_bytes()
        result['render']=[]
        for stage,desc in enumerate(meta['stages']):
            write('mk_stage',[stage]);run('mk_presented')
            if mode=='flat_snapshot':
                planes=[]
                for layer in desc['layers']:
                    a=desc['disk']+layer['base'];raw=np.frombuffer(data[a:a+16384],np.uint8).reshape(128,128)
                    planes.append(np.stack((raw>>4,raw&15),axis=-1).reshape(128,256))
                flat=np.where(planes[1]!=0,planes[1],planes[0]);packed=((flat[:,::2]<<4)|flat[:,1::2]).tobytes()
                for a in range(0,len(packed),128):api.command(f'WRITE_MEM SPIRAM {60*65536+a} '+' '.join(map(str,packed[a:a+128])))
                write('valid',[0,0]);write('buffer_stage',[255,255])
            for moving in (False,True):
                write('mk_camera',[32]);write('mk_x',[44,68]);write('mk_game_ticks',[0,0])
                for _ in range(4):run('mk_presented')
                if mode=='flat_snapshot':
                    camera=number('mk_camera');bank=number('walk_front')
                    expected=packed[16*128+camera//2:16*128+camera//2+80]
                    assert api.memory('SPIRAM',bank*65536+16*80,80)==expected, 'flat background pixels'
                before=number('mk_presentations',2)
                start=cycles()
                for i in range(16):
                    if moving:write('mk_camera',[34+i*2])
                    run('mk_presented')
                elapsed=(cycles()-start)&0xffffffff
                count=(number('mk_presentations',2)-before)&65535
                assert count==16, ('publication count',mode,stage,moving,count)
                assert number('walk_error')==number('walk_missed')==number('mk_audio_underflows')==0
                result['render'].append({'stage':desc['name'],'camera':'moving' if moving else 'fixed','publications':count,'cycles':elapsed,'updates_per_second':count*HZ/elapsed})
            print(mode,desc['name'],result['render'][-1]['updates_per_second'],flush=True)
        (run_dir/'results.json').write_text(json.dumps(result,indent=2))
        return result
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate();proc.wait(timeout=10)

if __name__=='__main__':
    STUDY.mkdir(parents=True,exist_ok=True)
    original=hashlib.sha256((BASE/'MORTALK1.UZE').read_bytes()).hexdigest()
    results=[]
    for mode in ('layered','locked_depth','flat_snapshot'):
        prepare(mode);results.append(measure(mode))
        (STUDY/'results.json').write_text(json.dumps({'production_sha256':original,'variants':results},indent=2))
    assert hashlib.sha256((BASE/'MORTALK1.UZE').read_bytes()).hexdigest()==original
    print('Study complete; production build unchanged.',flush=True)
