"""Compare complete flashing-floor updates with actual SPI in CUzeBox."""
import hashlib,json,os,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/floor-visible'/label;folder.mkdir(exist_ok=True)
    for p in OUT.glob('*.DAT'):
        dest=folder/p.name
        if dest.exists() and not os.path.samefile(p,dest):dest.unlink()
        if not dest.exists():os.link(p,dest)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    # Floor flashing is not naturally reached during idle level-1 startup.
    # In these test-only firmware copies, redirect the first LevelMonster
    # entry (same four-byte-argument ABI) to the unmodified LevelFloorFlash.
    # Pause before its body, replace arguments, and reset after each call.
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['LevelMonster'],0x940c,sym['LevelFloorFlash']//2)
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:]))
    (folder/'GAUNT128.UZE').write_bytes(rom)
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def put(address,data):api.command(f'WRITE_MEM SPIRAM {address} '+' '.join(map(str,data)))
        for visible in (0,1,2):
            for mask in range(16):
                api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
                api.command(f'RUN_TO {sym["LevelFloorFlash"]//2}');api.wait()
                x=(0,2,12,63)[mask%4];y=10
                for reg,value in ((24,x),(22,y),(20,9),(18,visible)):api.command(f'WRITE_REG R{reg} {value}')
                for row in range(2):
                    cell=(y+row)*64+x
                    old=api.memory('SPIRAM',80704+cell,2);pal=api.memory('SPIRAM',84544+cell,2)
                    # Exercise tile mismatches and palette-only mismatches.
                    now=bytes(v^(1 if not(mask&(1<<(row*2+c))) and (mask&1) else 0) for c,v in enumerate(old))
                    nowpal=bytes(v^(1 if not(mask&(1<<(row*2+c))) and not(mask&1) else 0) for c,v in enumerate(pal))
                    put(4128+cell,now);put(7968+cell,nowpal)
                before=api.command('READ_REGS')
                ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
                api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
                cycles.append(after['cycle']-before['cycle'])
                assert after['regs'][1]==0 and after['sp']==before['sp']+2
                assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(visible,mask,'callee ABI')
                data=b''.join(api.memory('SPIRAM',base+y*64,192) for base in (4128,7968,80704,84544))
                data+=api.memory('SPIRAM',16384+y*8*134,16*134)
                data+=api.memory('SRAM',sym['monster_tiles'],1)
                cases.append(hashlib.sha256(data).hexdigest())
            print(label,visible,'passed',flush=True)
        return cases,cycles
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old_cycles=capture(ROOT/'build/floor-visible/before','emulator-before')
after,new_cycles=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 scope='Test-only LevelMonster entry redirects to unchanged LevelFloorFlash; actual SPI base/visible maps and palettes, panorama bytes, tile count and complete return ABI; all 16 redraw masks, modes 0/1/2 and seam column 63')
(ROOT/'build/floor-visible/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
