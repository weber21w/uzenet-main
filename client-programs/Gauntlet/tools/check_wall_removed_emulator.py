"""Check production bitmap/queue writes, untouched world, ABI and cycles."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/wall-removed'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['LevelWallRemoved']//2)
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
        def put(name,v):api.command(f'WRITE_MEM SRAM {sym[name]&4095} {v}')
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        # This write-only helper has no no-op input. Use a known bitmap
        # cell and queue before the first drawing redirect, then snapshot.
        run('PlayerSpritesDraw')
        for reg in (24,22):api.command(f'WRITE_REG R{reg} 0')
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        expected=bytearray(api.memory('SPIRAM',0,131072))
        def spi(address,data):
            api.command(f'WRITE_MEM SPIRAM {address} '+' '.join(map(str,data)))
            expected[address:address+len(data)]=data
        xs=(0,1,2,14,15,16,30,31,62,63,64,127,128,254,255)
        ys=(0,1,58,59,60,127,254,255)
        inputs=[(x,y,(x*173+y*31)&255,False) for x in xs for y in ys]
        inputs += [(bit*2,58,bits,False) for bit in range(8) for bits in (0,1,128,85,170,255)]
        inputs += [(*case[:-1],True) for case in inputs[40:56]]
        for index,(x,y,bits,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('LevelWallRemoved')
            address=97088+0x300+(y>>1)*4+(x>>4)
            spi(address-1,bytes((165,bits,90)));spi(120236,bytes((255,165,90)))
            api.command(f'WRITE_REG R24 {x}');api.command(f'WRITE_REG R22 {y}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            guard_start=sym['__bss_end']&65535;guard_end=before['sp']+1
            api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            expected[address]&=~(1<<((x>>1)&7))
            expected[120236:120239]=bytes((x,y,8))
            neighborhood=api.memory('SPIRAM',address-1,3);queue=api.memory('SPIRAM',120236,3)
            assert neighborhood==expected[address-1:address+2] and queue==bytes((x,y,8)),index
            cases.append((neighborhood+queue).hex())
            guard=api.memory('SRAM',guard_start,guard_end-guard_start)
            untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=32
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        world=api.memory('SPIRAM',0,131072);assert world==expected,'Unexpected writes outside bitmap and queue'
        return cases,cycles,min(guards),hashlib.sha256(world).hexdigest()
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old,old_guard,old_world=capture(ROOT/'build/wall-removed/before','emulator-before')
after,new,new_guard,new_world=capture(OUT,'emulator-after')
assert before==after and old_world==new_world
saved=[a-b for a,b in zip(old,new)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old,after_cycles=new,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,world_sha256=new_world,
 scope='Real SPI read/clear/write and raw three-byte queue; coordinate seams, bounds and full bytes, all bitmap bits, neighboring sentinels, unchanged remainder of complete128KiB world, preserved registers/SP/r1;168 ISR-free calls plus16 interrupt-enabled calls. Only the fixture redirects drawing.')
(ROOT/'build/wall-removed/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
