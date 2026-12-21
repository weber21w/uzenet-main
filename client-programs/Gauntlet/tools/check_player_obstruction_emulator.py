"""Compare production collision results, state, ABI, stack and cycles."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/player-obstruction'/label;folder.mkdir(parents=True,exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['PlayerObstruction']//2)
    size=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+size]))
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
        run('PlayerSpritesDraw');api.command('WRITE_REG R22 255');api.command('WRITE_REG R23 255')
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        original=hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()
        xs=(-1,0,1,7,8,15,16,17,127,128,143,144,145,255,256,495,496,503,504,511,512,513,32767)
        ys=(-1,0,1,7,8,15,16,17,79,80,81,127,128,239,240,463,464,465)
        inputs=[(px,py,x,y,False) for px,py in ((144,80),(511,464)) for x in xs for y in ys]
        inputs += [(*case[:-1],True) for case in inputs[40:56]]
        for index,(px,py,x,y,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('PlayerObstruction')
            put('player_px',px,2);put('player_py',py,2);put('player_keys',index%10)
            for reg,value in ((24,x&255),(25,(x>>8)&255),(22,y&255),(23,(y>>8)&255)):api.command(f'WRITE_REG R{reg} {value}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            guard_start=sym['__bss_end']&65535;guard_end=before['sp']+1
            api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            result=after['regs'][24]|after['regs'][25]<<8
            cases.append(result)
            untouched=next((i for i,v in enumerate(api.memory('SRAM',guard_start,guard_end-guard_start)) if v!=165),guard_end-guard_start)
            assert untouched>=32,(index,'stack guard',untouched)
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        assert hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()==original,'Read-only collision checks modified the world'
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old,old_guard=capture(ROOT/'build/player-obstruction/before','emulator-before')
after,new,new_guard=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b][:20]
saved=[a-b for a,b in zip(old,new)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old,after_cycles=new,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Real production actor lists, MovingX, ActorOverlap, DiagonalTarget, Walkover, terrain and object SPI reads; fine coordinates, seams, height limits, negative/oversized X, keys, two original player positions, read-only world, return ABI; timed cases plus16 normal-interrupt calls.')
(ROOT/'build/player-obstruction/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
