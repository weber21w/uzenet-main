"""Compare actual HUD glyph bytes and complete cache/scratch write bounds."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/hud-glyph'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['HudGlyph']//2)
    n=struct.unpack_from('<I',rom,8)[0];struct.pack_into('<I',rom,334,zlib.crc32(rom[512:512+n]))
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
        def ram(address,data):
            # CUzeBox bounds each WRITE_MEM payload; initialize every row.
            for i in range(0,len(data),128):
                api.command(f'WRITE_MEM SRAM {(address+i)&4095} '+' '.join(map(str,data[i:i+128])))
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        run('PlayerSpritesDraw')
        for reg in (24,22):api.command(f'WRITE_REG R{reg} 0')
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        spi_hash=hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()
        spi_font=api.memory('SPIRAM',130690,160)
        letters=api.memory('FLASH',sym['error_font'],26*7);pairs=api.memory('FLASH',sym['hud_pair'],4)
        cache_start=sym['s240_cache']&65535
        data_start=sym['__data_start']&65535
        cache_size=data_start-cache_start
        assert cache_size==1952,'Update fixture for changed video SRAM layout'
        inputs=[(c,slot,False) for c in range(47) for slot in (0,13)]
        inputs += [(46,1,False),(46,7,False),(26,64,False),(0,65,False)]
        inputs += [(*case[:-1],True) for case in inputs[:16]]
        for index,(c,slot,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('HudGlyph');put('s240_busy',1)
            lut=bytearray((i*31+index)&255 for i in range(256))
            # The final 96 logical cache bytes belong to live globals.
            cache=bytearray((i*173+index)&255 for i in range(cache_size))
            ram(sym['s240_pair_lut'],lut);ram(sym['s240_cache'],cache)
            assert api.memory('SRAM',sym['s240_cache'],cache_size)==cache,'Incomplete fixture initialization'
            api.command(f'WRITE_REG R24 {c}');api.command(f'WRITE_REG R22 {slot}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            globals_before=api.memory('SRAM',data_start,(sym['__bss_end']&65535)-data_start) if not interrupts else None
            start=sym['__bss_end']&65535;end=before['sp']+1
            ram(start,bytes([165])*(end-start))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            bits=spi_font[c*8:c*8+8] if c<20 else bytes((v<<2)&255 for v in letters[(c-20)*7:(c-19)*7])+b'\0' if c<46 else bytes((98,100,8,16,32,76,140,0))
            lut[48:56]=bits
            left=104+((slot*4)&255)
            for y,b in enumerate(bits):cache[left+y*256:left+y*256+4]=bytes(pairs[(b>>shift)&3] for shift in (6,4,2,0))
            actual_lut=api.memory('SRAM',sym['s240_pair_lut'],256);actual_cache=api.memory('SRAM',sym['s240_cache'],cache_size)
            if globals_before is not None:
                assert api.memory('SRAM',data_start,len(globals_before))==globals_before,'Glyph changed live globals'
            if actual_lut!=lut or actual_cache!=cache:
                mismatch=dict(index=index,glyph=c,slot=slot,expected_bits=list(bits),
                    actual_bits=list(actual_lut[48:56]),pairs=list(pairs),
                    lut_differences=[(i,a,b) for i,(a,b) in enumerate(zip(actual_lut,lut)) if a!=b][:16],
                    cache_differences=[(i,a,b) for i,(a,b) in enumerate(zip(actual_cache,cache)) if a!=b][:16])
                (folder/'mismatch.json').write_text(json.dumps(mismatch,indent=2)+'\n')
                raise AssertionError(mismatch)
            cases.append(hashlib.sha256(actual_lut+actual_cache).hexdigest())
            guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=32
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        assert hashlib.sha256(api.memory('SPIRAM',0,131072)).hexdigest()==spi_hash,'Read-only glyph loader modified SPI RAM'
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old,old_guard=capture(ROOT/'build/hud-glyph/before','emulator-before')
after,new,new_guard=capture(OUT,'emulator-after')
assert before==after
saved=[a-b for a,b in zip(old,new)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old,after_cycles=new,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='All47 supported glyph IDs, first/last normal slots plus percent/byte-wrapped slots; actual SPI font, flash letters, percent and MonoTile. All1952 reserved cache bytes and256 scratch bytes match independent expected pixels with only intended writes; live globals unchanged in ISR-free calls. Complete128KiB SPI unchanged, return ABI preserved;98 ISR-free calls plus16 interrupt-enabled calls. Fixture-only drawing entry redirect.')
(ROOT/'build/hud-glyph/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
