"""Profile an unchanged EX ROM. Camera probes are explicit debugger fixtures.

Usage: python3 Tools/profile_frame_budget.py OUTPUT_FOLDER SEED
Stage elapsed cycles include interrupts; instruction attribution is exclusive.
"""
import bisect, collections, hashlib, json, os, re, shutil, socket, subprocess, sys, time
from pathlib import Path
ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT.parent/'SFA2/tools'))
from emulator_api import Api
HZ = 28636360
out = Path(sys.argv[1]).resolve(); out.mkdir(parents=True, exist_ok=True)
seed = int(sys.argv[2], 0)
floor=int(os.environ.get('COTD_FLOOR','1'))
stress=bool(os.environ.get('COTD_STRESS'))
focus = int(sys.argv[3]) if len(sys.argv)>3 else None
focus_scene=os.environ.get('COTD_FOCUS_SCENE','camera_sweep')
for name in ('CATACMEX.UZE', 'CatacombsOfTheDamned.elf'):
    shutil.copy2(Path(os.environ.get('COTD_ROM_DIR',ROOT/'default'))/name, out/name)
elf = out/'CatacombsOfTheDamned.elf'
nm = subprocess.check_output(['avr-nm', str(elf)], text=True)
sym = {p[2]: int(p[0],16) for line in nm.splitlines() if len(p:=line.split()) == 3}
if stress:
    sized=subprocess.check_output(['avr-nm','-S',str(elf)],text=True)
    sizes={p[3]:int(p[1],16) for line in sized.splitlines() if len(p:=line.split())==4}
    assert {n:sizes[n] for n in ('Game_players','EnemyManager_enemies','ParticleSystemManager_systems','ProjectileManager_projectiles')} == {
        'Game_players':32,'EnemyManager_enemies':171,'ParticleSystemManager_systems':116,'ProjectileManager_projectiles':28}
assert 'front_buffer' in sym and 'vm23_spi_ready' not in sym
dis = subprocess.check_output(['avr-objdump','-d',str(elf)], text=True)
main = dis.split('<main>:',1)[1].split('\n\n',1)[0]
tail = main.split('<Game_Draw>',1)[1]
m = re.search(r'^\s*([0-9a-f]+):\s*((?:[0-9a-f]{2} )+).*<(?:ArduboyDisplay|Display)>', tail, re.M)
assert m, 'Cannot find gameplay Display call'
display_return = int(m[1],16) + len(m[2].split())
with socket.socket() as s:
    s.bind(('127.0.0.1',0)); port = s.getsockname()[1]
(out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nSpiRamPagesMode=8\nAudioMasterVolume=0\n')
log = (out/'emulator.log').open('w')
args=[os.environ.get('COTD_EMULATOR',str(ROOT/'default/network-live/emulator/cuzebox'))]
if not os.environ.get('COTD_LEGACY_EMULATOR'):
    args+=['--headless','--paused','--config',str(out/'config.cfg'),'--api-port',str(port)]
proc = subprocess.Popen(args+[str(out/'CATACMEX.UZE')], cwd=out,
    stdout=log, stderr=log, env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',SDL_RENDER_DRIVER='software'))
api = None
try:
    for _ in range(100):
        try: api = Api(port,False); break
        except OSError: time.sleep(.1)
    assert api
    try:
        api.command('STACK_PROBE CLEAR')
        stack_supported=True
    except RuntimeError:
        stack_supported=False
    api.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
    def read(name,n=1): return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    def write(name,data): api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,data)))
    def run(address):
        api.command('BREAK CLEAR ALL')
        api.command('STEP_INTO'); api.wait()
        api.command(f'RUN_TO {address//2}'); api.wait()
        regs=api.command('READ_REGS')
        assert regs['pc'] & 32767 == address//2
        return regs['cycle']
    def delta(a,b): return (b-a)&0xffffffff
    api.command(f'RUN_TO {sym["Menu_Draw"]//2}'); api.wait()
    write('Game_localRandomState',seed.to_bytes(2,'little'))
    api.command('SET_INPUT 0 256 4')
    if floor!=1:
        run(sym['Game_StartLevel']); write('Game_floor',bytes([floor]))
    else:
        api.frames(4)
    api.command('SET_INPUT 0 0 1')
    for _ in range(500):
        run(sym['Game_Draw'])
        if read('Game_state') == 3: break
    assert read('Game_state') == 3
    assert read('Game_floor') == floor
    if os.environ.get('COTD_RENDER_STACK_ONLY') and stack_supported:
        api.command('STACK_PROBE CLEAR') # Exclude map generation from this diagnostic.
    packed=api.memory('SRAM',sym['Map_level'],384)
    def cell(x,y): return (packed[(y*32+x)//2] >> (4*(x&1))) & 15
    # Empty cells avoid exits and pickups that would change the test level.
    candidates=[(x,y) for y in range(2,22) for x in range(2,30) if cell(x,y)==0]
    # Widely separated walkable locations, beginning with the most open neighborhood.
    first=max(candidates,key=lambda p:sum(cell(p[0]+dx,p[1]+dy)<13 for dx in (-1,0,1) for dy in (-1,0,1)))
    points=[first]
    while len(points)<4:
        points.append(max(candidates,key=lambda p:min((p[0]-q[0])**2+(p[1]-q[1])**2 for q in points)))
    frames=[]; profiles=[]
    def histogram(label,elapsed,count):
        api.command('PROFILE OFF'); samples=[]
        commands=[f'READ_PROFILE {a} {min(48,32768-a)}' for a in range(0,32768,48)]
        for i in range(0,len(commands),8):
            for r in api.commands(commands[i:i+8]): samples.extend(s for s in r['samples'] if s['hits'])
        total=sum(s['cycles'] for s in samples)
        assert abs(total-elapsed)<30,(total,elapsed)
        lines=subprocess.check_output(['avr-addr2line','-f','-e',str(elf)],
            input=''.join(f'{s["pc"]*2:x}\n' for s in samples),text=True).splitlines()
        labels=sorted((int(p[0],16),p[2]) for l in nm.splitlines() if len(p:=l.split())==3 and p[1] in ('t','T'))
        starts=[p[0] for p in labels]; funcs=collections.Counter(); sources=collections.Counter()
        for i,s in enumerate(samples):
            name,loc=lines[2*i:2*i+2]
            if name=='??': name=labels[bisect.bisect_right(starts,s['pc']*2)-1][1]
            funcs[name]+=s['cycles']; sources[loc]+=s['cycles']
        result=dict(scene=label,frames=count,total_cycles=total,
                    functions=funcs.most_common(),source_lines=sources.most_common())
        (out/f'{label}-instructions.json').write_text(json.dumps(dict(result,samples=samples)))
        profiles.append(result)
    scenes=[('stationary',0,60),('turning',128,60),('firing',256,60),('camera_sweep',0,32)]
    if stress: scenes += [('crowded',0,32),('crowded_two_player_render',0,32)]
    def crowd(index):
        # Explicit debugger fixture: pack all enemy/effect slots into empty
        # nearby cells, including close-up and boss sprites. Never alter walls.
        x,y=points[(index//8)%4];angle=(index%8)*32
        p=bytearray(api.memory('SRAM',sym['Game_players'],16))
        p[:4]=(x*256+128).to_bytes(2,'little')+(y*256+128).to_bytes(2,'little')
        p[4]=angle;p[5:14]=bytes(9);p[14:16]=bytes([100,100])
        write('Game_players',p)
        nearby=sorted(candidates,key=lambda q:(q[0]-x)**2+(q[1]-y)**2)[:8]
        locations=[]
        for i in range(19):
            cx,cy=nearby[i%len(nearby)]
            # Offsets keep actors inside walkable cells, not on grid edges.
            locations.append((cx*256+64+(i%3)*64,cy*256+64+((i//3)%3)*64))
        enemies=bytearray()
        for i,(ex,ey) in enumerate(locations):
            flags=(i%4)|(0x80 if floor==10 and i==0 else 0)
            enemies+=ex.to_bytes(2,'little')+ey.to_bytes(2,'little')+bytes([flags,0,200,ex>>8,ey>>8])
        write('EnemyManager_enemies',enemies)
        particles=bytearray()
        for i in range(4):
            ex,ey=locations[i+1]
            particles+=ex.to_bytes(2,'little')+ey.to_bytes(2,'little')+bytes([22|(128 if i&1 else 0)])
            for j in range(6):particles+=bytes([(j*23-60)&255,(j*17-50)&255,0,0])
        write('ParticleSystemManager_systems',particles)
        projectiles=bytearray()
        for i in range(4):
            ex,ey=locations[i+4]
            projectiles+=ex.to_bytes(2,'little')+ey.to_bytes(2,'little')+bytes([angle,30,255])
        write('ProjectileManager_projectiles',projectiles)
        remote=bytearray(p);ex,ey=locations[1]
        remote[:4]=ex.to_bytes(2,'little')+ey.to_bytes(2,'little')
        write('Game_players',p+remote)
        return dict(cell=[x,y],angle=angle,injected_enemies=19,particle_systems=4,projectiles=4)
    for label,buttons,count in scenes:
        start=run(sym['Input_Poll']); api.command('PROFILE CLEAR'); api.command('PROFILE ON')
        previous=start
        for index in range(count):
            if label==focus_scene and index==focus:
                api.command('PROFILE CLEAR'); api.command('PROFILE ON')
            fixture=None
            if label.startswith('crowded'): fixture=crowd(index)
            if label=='camera_sweep':
                x,y=points[index//8]; angle=(index%8)*32
                player=bytearray(api.memory('SRAM',sym['Game_players'],16))
                player[:4]=(x*256+128).to_bytes(2,'little')+(y*256+128).to_bytes(2,'little')
                player[4]=angle; player[5:11]=bytes(6); player[14]=100
                write('Game_players',player)
                fixture=dict(cell=[x,y],angle=angle)
            api.command(f'SET_INPUT 0 {buttons} 30')
            tick=run(sym['Game_Tick']); draw=run(sym['Game_Draw'])
            assert read('Game_state')==3, ('Game ended; stop rather than profile a menu', read('Game_state'), fixture)
            enemies=api.memory('SRAM',sym['EnemyManager_enemies'],19*9)
            if label=='crowded_two_player_render':
                saved_mode=api.memory('SRAM',sym['Game_runMode'],1)
                write('Game_runMode',bytes([1]))
            display=run(sym['Display'])
            if label=='crowded_two_player_render': write('Game_runMode',saved_mode)
            pixels=hashlib.sha256(api.memory('SRAM',sym['sBuffer'],1024)).hexdigest() if os.environ.get('COTD_CAPTURE_PIXELS') else None
            end=run(display_return); following=run(sym['Input_Poll'])
            record=dict(scene=label,index=index,fixture=fixture,
                input_cycles=delta(previous,tick),simulation_cycles=delta(tick,draw),
                render_cycles=delta(draw,display),presentation_cycles=delta(display,end),
                pacing_and_audio_cycles=delta(end,following),total_cycles=delta(previous,following),
                active_enemies=sum((enemies[i*9+4]&7)!=4 for i in range(19)))
            if stress:
                record['queued_drawables']=read('Renderer_numQueuedDrawables')
                record['work_through_display_cycles']=delta(previous,end)
                record['nominal_headroom_cycles']=HZ/30-delta(previous,end)
            frames.append(record); previous=following
            if pixels: record['framebuffer_sha256']=pixels
            if label==focus_scene and index==focus:
                histogram(f'{label}-focus-{index}',record['total_cycles'],1)
                break
        if focus is None:
            histogram(label,delta(start,previous),count)
        else:
            api.command('PROFILE OFF')
        (out/'frames.json').write_text(json.dumps(frames,indent=2))
        api.screenshot(out/f'{label}.png')
        part=[f for f in frames if f['scene']==label]
        print(json.dumps(dict(seed=seed,scene=label,fps=len(part)*HZ/sum(f['total_cycles'] for f in part),
              worst_ms=max(f['total_cycles'] for f in part)*1000/HZ)),flush=True)
    stack=api.command('STACK_PROBE') if stack_supported else None
    report=dict(seed=seed,floor=floor,stress=stress,stack_probe=stack,
                stack_gap=stack['minimum_sp']+1-(sym['__bss_end']&65535) if stack else None,
                rom_sha256=hashlib.sha256((out/'CATACMEX.UZE').read_bytes()).hexdigest(),
                target_cycles=HZ/30,map_sha256=hashlib.sha256(packed).hexdigest(),
                note='Wall-cycle stages include interrupts. Camera sweep teleports within the generated map and restores health; it is a fixture, not a playthrough.',
                frames=frames,profiles=profiles)
    (out/'result.json').write_text(json.dumps(report,indent=2))
finally:
    if api:
        try: api.command('QUIT'); api.close()
        except Exception: pass
    try: proc.wait(timeout=5)
    except subprocess.TimeoutExpired: proc.terminate(); proc.wait()
    log.close()
