"""Compare wall probes using real SPI and measure foreground call cycles."""
import json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT


def capture(firmware,label):
    folder=ROOT/'build/wall-present'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    assert not list(folder.glob('*.DAT'))
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    # Test-only drawing redirect. WallPresent, SPI reader and SD assets are
    # unmodified; arguments are injected after level initialization.
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['WallPresent']//2)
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
        def put(name,value):api.command(f'WRITE_MEM SRAM {sym[name]&4095} {value}')
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        objects=((0,0),(1,0),(1,4),(1,5),(128,6),(128,7),(255,8),(255,9),(255,10),(1,255))
        inputs=[(x,y,flags,bitmap,object,kind,False)
                for x,y in ((0,0),(14,58),(63,60),(255,255))
                for flags in (0,127,128,255)
                for i,(object,kind) in enumerate(objects)
                for bitmap in ((0,1,128,85,170,255)[i%6],)]
        inputs += [(*case[:-1],True) for case in inputs[:16]]
        for index,(x,y,flags,bits,object,kind,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('WallPresent')
            mx=x&62;my=y&62
            fixtures=((97088+0xc6,flags),(97088+0x300+(my>>1)*4+(mx>>4),bits),
                      (11840+my*64+mx,object),(15808+object-1,kind))
            for address,value in fixtures:api.command(f'WRITE_MEM SPIRAM {address} {value}')
            for reg,value in ((24,x),(22,y)):api.command(f'WRITE_REG R{reg} {value}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            if not interrupts:
                assert not before['sreg']&128
                guard_start=sym['__bss_end']&65535;guard_end=before['sp']+1
                api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            actual=after['regs'][24]
            expected=int((not flags&128 and bool(bits&(1<<((mx>>1)&7)))) or
                         (object!=0 and kind in (4,5,7,8,9)))
            assert actual==expected,(index,actual,expected)
            cases.append(actual)
            assert all(api.memory('SPIRAM',address,1)==bytes([value]) for address,value in fixtures)
            if not interrupts:
                cycles.append(after['cycle']-before['cycle'])
                guard=api.memory('SRAM',guard_start,guard_end-guard_start)
                guards.append(next((i for i,v in enumerate(guard) if v!=165),len(guard)))
                assert guards[-1]>=32,(index,'stack guard',guards[-1])
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()


before,old_cycles,old_guard=capture(ROOT/'build/wall-present/before','emulator-before')
after,new_cycles,new_guard=capture(OUT,'emulator-after')
assert before==after
saved=[a-b for a,b in zip(old_cycles,new_cycles)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old_cycles,after_cycles=new_cycles,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Real SPI wall predicate and return ABI; four coordinate pairs including seam/bottom/out-of-range bytes, room flags, bitmap hits/misses and removable/non-wall/absent objects; 160 ISR-free timings plus 16 interrupt-enabled calls; test-only drawing entry redirect')
(ROOT/'build/wall-present/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
