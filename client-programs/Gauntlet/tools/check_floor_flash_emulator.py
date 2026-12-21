"""Compare complete floor edits, overlap masks and clipped production calls."""
import hashlib,json,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/floor-flash'/label;folder.mkdir(exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['LevelFloorFlash']//2)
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
        def spi(address,data):api.command(f'WRITE_MEM SPIRAM {address} '+' '.join(map(str,data)))
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        run('PlayerSpritesDraw');put('cached_x',0);put('cached_y',0)
        # An explicitly clipped initial call avoids uninitialized writes.
        for r,v in ((24,0),(22,255),(20,0),(18,0)):api.command(f'WRITE_REG R{r} {v}')
        run('gauntlet_frame_ready');put('monster_paused',2);put('player_enabled',0)
        rows=api.memory('FLASH',sym['s240_map_rows'],50)
        rows=[int.from_bytes(rows[i:i+2],'little') for i in range(0,50,2)]
        inputs=[(x,y,max(0,x-4),max(0,y-1),mode,mask,False)
            for x,y in ((0,0),(1,30),(62,58),(63,0)) for mode in (0,1,2) for mask in range(16)]
        edges=((30,25,0,1),(31,25,0,1),(63,25,0,1),(62,25,0,1),
               (0,0,0,2),(0,0,0,1),(0,24,0,0),(0,25,0,0),
               (0,254,0,255),(0,255,0,255),(0,253,0,255),(0,255,0,250))
        inputs += [(x,y,cx,cy,mode,15,False) for x,y,cx,cy in edges for mode in (0,1,2)]
        inputs += [(*case[:-1],True) for case in inputs[32:48]]
        for index,(x,y,cx,cy,mode,mask,interrupts) in enumerate(inputs):
            api.command('STEP_INTO');run('LevelFloorFlash')
            put('cached_x',cx);put('cached_y',cy);put('s240_busy',1);put('monster_tiles',0,2)
            kind=9;art_address=107424+(kind if mode else 0)*5
            spi(art_address,bytes(((index*13+c*7)&255 for c in range(4)))+bytes(((index&3)|(4 if index&4 else 0),)))
            for row in range(2):
                cell=(y+row)*64+x
                old=bytes(((index*31+row*7+c)&255 for c in range(2)))
                pal=bytes(((index+row+c)&7 for c in range(2)))
                now=bytes(v^(1 if not mask&(1<<(row*2+c)) and index&1 else 0) for c,v in enumerate(old))
                nowpal=bytes(v^(1 if not mask&(1<<(row*2+c)) and not index&1 else 0) for c,v in enumerate(pal))
                for base,data in ((80704,old),(84544,pal),(4128,now),(7968,nowpal)):spi(base+cell,data)
            for r,v in ((24,x),(22,y),(20,kind),(18,mode)):api.command(f'WRITE_REG R{r} {v}')
            if not interrupts:
                sreg=api.command('READ_REGS')['sreg'];api.command(f'WRITE_MEM IO 95 {sreg&127}')
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            start=sym['__bss_end']&65535;end=before['sp']+1
            api.command(f'WRITE_MEM SRAM {start&4095} '+' '.join(['165']*(end-start)))
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(index,'ABI')
            data=b''.join(api.memory('SPIRAM',base+y*64,192) for base in (4128,7968,80704,84544))
            data+=api.memory('SPIRAM',(16384+y*8*134)%131072,16*134)
            data+=api.memory('SRAM',sym['monster_tiles'],2)
            data+=b''.join(api.memory('SRAM',address,31) for address in rows)
            cases.append(hashlib.sha256(data).hexdigest())
            guard=api.memory('SRAM',start,end-start);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
            assert untouched>=32,(index,'stack guard',untouched)
            if not interrupts:
                cycles.append(after['cycle']-before['cycle']);guards.append(untouched)
                api.command(f'WRITE_MEM IO 95 {after["sreg"]|128}')
        return cases,cycles,min(guards)
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old,old_guard=capture(ROOT/'build/floor-flash/before','emulator-before')
after,new,new_guard=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
saved=[a-b for a,b in zip(old,new)]
report=dict(passed=True,cases=len(after),timed_cases=len(saved),before_cycles=old,after_cycles=new,
 cycles_saved=dict(min=min(saved),max=max(saved),average=sum(saved)/len(saved)),
 before_stack_guard=old_guard,after_stack_guard=new_guard,
 scope='Real art/visibility/metadata/restore/stamp/descriptor/SPI pipeline; modes0/1/2, all16 masks, seam and vertical clipping boundaries through y255, real tile and palette-only mismatches, CHR phases, panorama bytes, descriptors, tile count and return ABI;228 ISR-free calls plus16 interrupt-enabled calls. Only the fixture redirects drawing.')
(ROOT/'build/floor-flash/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('before_cycles','after_cycles')},indent=2))
