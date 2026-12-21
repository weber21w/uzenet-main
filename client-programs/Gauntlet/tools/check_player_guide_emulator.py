"""Compare actual corridor probes/state/ABI and cycles in old/new firmware."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT


def capture(firmware,label):
    folder=ROOT/'build/player-guide'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    assert not list(folder.glob('*.DAT'))
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    # Redirect only the drawing entry in the isolated test UZE. The actual
    # guidance, obstruction/actor/terrain routines and all assets are intact.
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['PlayerGuide']//2)
    size=struct.unpack_from('<I',rom,8)[0]
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
    (folder/'GAUNT128.UZE').write_bytes(rom)
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nResidentBootloader=1\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[];guards=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        world=hashlib.sha256(api.memory('SPIRAM',0,108225)).hexdigest()
        origins=((144,80),(145,81),(15,16),(0,0),(496,80),(240,200))
        inputs=[(px,py,x,y,hero,gear,False) for px,py in origins
                for x,y in ((-1,0),(1,0),(0,-1),(0,1)) for hero in range(4) for gear in (0,4)]
        inputs += [(*case[:-1],True) for case in inputs[:16]]
        for index,(px,py,x,y,hero,gear,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('PlayerGuide')
            for name,value in (('player_px',px),('player_py',py),('player_moves',65534)):
                put(name,value,2)
            for name,value in (('player_attack',17),('player_direction',6),('player_class',hero),('player_upgrades',gear)):
                put(name,value)
            for reg,value in ((24,x&255),(22,y&255)):api.command(f'WRITE_REG R{reg} {value}')
            if not interrupts:
                # Timing-only fixture: remove ISR variation for this one call,
                # then restore I before returning to the normal main loop.
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            if not interrupts:assert not before['sreg']&128
            guard_start=sym['__bss_end']&65535;guard_end=before['sp']-16
            api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            state=b''.join(api.memory('SRAM',sym[name],n) for name,n in (
                ('player_px',2),('player_py',2),('player_moves',2),('player_attack',1),
                ('player_direction',1),('player_class',1),('player_upgrades',1)))
            cases.append((after['regs'][24],state.hex()))
            if not interrupts:cycles.append(after['cycle']-before['cycle'])
            guard=api.memory('SRAM',guard_start,guard_end-guard_start)
            guards.append(next((i for i,v in enumerate(guard) if v!=165),len(guard)))
            assert guards[-1]>=32,(index,'stack guard',guards[-1])
            if not interrupts:api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        assert hashlib.sha256(api.memory('SPIRAM',0,108225)).hexdigest()==world
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()


before,old_cycles,old_guard=capture(ROOT/'build/player-guide/before','emulator-before')
after,new_cycles,new_guard=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
saved=[a-b for a,b in zip(old_cycles,new_cycles)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old_cycles,after_cycles=new_cycles,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Production guidance and collision calls on loaded level 1; all classes with/without speed equipment, six origins and four axes; world image unchanged, return ABI; 192 ISR-free timings plus 16 interrupt-enabled calls; test-only drawing entry redirect')
(ROOT/'build/player-guide/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
