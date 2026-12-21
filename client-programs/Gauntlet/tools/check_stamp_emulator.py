"""Compare phase-aware tile stamping through the production SPI renderer."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT


def capture(firmware,label):
    folder=ROOT/'build/stamp'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    assert not list(folder.glob('*.DAT'))
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    # Only the isolated drawing entry is redirected; all restored routines,
    # seam reads, tile expansion and panorama writes are production code.
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['LevelRestorePart']//2)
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
        def spi(address,data):api.command(f'WRITE_MEM SPIRAM {address} '+' '.join(map(str,data)))
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        # Inject a no-op mask before the first redirected drawing call; no
        # uninitialized drawing arguments may modify the startup world.
        run('PlayerSpritesDraw')
        for reg in (24,22,20):api.command(f'WRITE_REG R{reg} 0')
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        rows=api.memory('FLASH',sym['s240_map_rows'],50)
        rows=[int.from_bytes(rows[i:i+2],'little') for i in range(0,50,2)]
        inputs=[(x,y,mask,phase,False) for x in (0,1,62,63) for y in (0,30,58) for mask in range(16) for phase in range(4)]
        inputs += [(*case[:-1],True) for case in inputs[:16]]
        for index,(x,y,mask,phase,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('LevelRestorePart');put('s240_busy',1);put('monster_tiles',0,2)
            for row in range(2):
                a=(index*13+row*7)&255
                tiles=bytes([a,a if mask&1 else a^255]);pal=bytes([((mask+row+i)&3)|(4 if phase==1 or phase==2 and i or phase==3 and row else 0) for i in range(2)])
                for base,data in ((80704,tiles),(84544,pal)):
                    if x==63:
                        spi(base+(y+row)*64+63,data[:1]);spi(base+(y+row)*64,data[1:])
                    else:spi(base+(y+row)*64+x,data)
            for reg,value in ((24,x),(22,y),(20,mask)):api.command(f'WRITE_REG R{reg} {value}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            if not interrupts:assert not before['sreg']&128
            guard_start=sym['__bss_end']&65535;guard_end=before['sp']+1
            api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            world=b''.join(api.memory('SPIRAM',base+y*64,128) for base in (4128,7968,80704,84544))
            world+=api.memory('SPIRAM',16384+y*8*134,16*134)
            world+=api.memory('SRAM',sym['monster_tiles'],2)
            descriptors=b''.join(api.memory('SRAM',row,31) for row in rows)
            cases.append(hashlib.sha256(world+descriptors).hexdigest())
            guard=api.memory('SRAM',guard_start,guard_end-guard_start)
            untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=32,(index,'stack guard',untouched)
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()


before,old_cycles,old_guard=capture(ROOT/'build/stamp/before','emulator-before')
after,new_cycles,new_guard=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
saved=[a-b for a,b in zip(old_cycles,new_cycles)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old_cycles,after_cycles=new_cycles,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Production phase-aware tile stamping, ReadWorldRow seam splitting, Stamp, tile expansion and panorama writes; all 16 masks at 12 positions and 4 CHR-phase patterns, seam/bottom and repeated/distinct tiles; backing/visible maps, attributes, pixels, descriptors, tile counts and return ABI; 768 ISR-free timings plus 16 interrupt-enabled calls; test-only drawing entry redirect')
(ROOT/'build/stamp/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
