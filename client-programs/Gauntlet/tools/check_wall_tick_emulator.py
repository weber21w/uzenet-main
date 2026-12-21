"""Compare the full queued redraw: real SPI maps, panorama and descriptors."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT


def capture(firmware,label):
    folder=ROOT/'build/wall-tick'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    assert not list(folder.glob('*.DAT'))
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    # Only this test fixture redirects drawing. Dispatcher, WallPresent,
    # Stamp, Descriptor, tile expansion and SPI functions stay unmodified.
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['LevelWallTick']//2)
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
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        rows=api.memory('FLASH',sym['s240_map_rows'],50)
        rows=[int.from_bytes(rows[i:i+2],'little') for i in range(0,50,2)]
        masks=(0,1,2,3,7,15,16,31,63,85,127,128,170,240,254,255)
        inputs=[(x,y,1,mask,kind) for x,y in ((16,16),(62,58),(63,0))
                for kind in (4,5) for mask in masks]
        # Empty queue, exhausted searches, solid extra rows and byte wrapping.
        inputs += [(16,16,0,0,0),(16,16,8,0,0),(16,60,1,0,4),(63,62,1,255,5),
                   (16,255,1,0,4),(255,255,8,85,4)]
        for index,(x,y,pending,mask,kind) in enumerate(inputs):
            api.command('STEP_INTO');run('LevelWallTick');put('s240_busy',1);put('monster_tiles',0,2)
            spi(97088+0xc6,bytes([128]))
            neighbors=((-2,-2),(0,-2),(2,-2),(-2,0),(2,0),(-2,2),(0,2),(2,2))
            for i,(dx,dy) in enumerate(neighbors):
                cell=((y+dy)&62)*64+((x+dx)&62)
                spi(11840+cell,bytes([i+2 if mask&(128>>i) else 0]))
                spi(15808+i+1,bytes([4]))
            center=(y&62)*64+(x&62)
            spi(11840+center,bytes([1 if kind else 0]));spi(15808,bytes([kind]))
            if y<60:spi(11840+y*64+(x&63),bytes([1 if kind else 0]))
            spi(120236,bytes([(x+2)&255,(y+2)&255,pending]))
            sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            assert not before['sreg']&128
            guard_start=sym['__bss_end']&65535;guard_end=before['sp']+1
            api.command(f'WRITE_MEM SRAM {guard_start&4095} '+' '.join(['165']*(guard_end-guard_start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            cycles.append(after['cycle']-before['cycle'])
            if y<60 and pending==1:
                world=b''.join(api.memory('SPIRAM',base+y*64,128) for base in (4128,7968,80704,84544))
                world+=api.memory('SPIRAM',16384+y*8*134,16*134)
            else:world=api.memory('SPIRAM',0,108225)
            world+=api.memory('SPIRAM',120236,3)
            world+=api.memory('SRAM',sym['monster_tiles'],2)
            descriptors=b''.join(api.memory('SRAM',row,31) for row in rows)
            cases.append((after['regs'][24],hashlib.sha256(world+descriptors).hexdigest()))
            guard=api.memory('SRAM',guard_start,guard_end-guard_start)
            guards.append(next((i for i,v in enumerate(guard) if v!=165),len(guard)))
            assert guards[-1]>=32,(index,'stack guard',guards[-1])
            api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()


before,old_cycles,old_guard=capture(ROOT/'build/wall-tick/before','emulator-before')
after,new_cycles,new_guard=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
saved=[a-b for a,b in zip(old_cycles,new_cycles)]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Complete production wall redraw after level initialization: real bitmap/object probes, ordinary and brick art, base/visible maps, attributes, panorama including seam mirrors, descriptors, queue state, tile count and return ABI; interrupt masking only in timing fixture; test-only drawing entry redirect')
(ROOT/'build/wall-tick/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
