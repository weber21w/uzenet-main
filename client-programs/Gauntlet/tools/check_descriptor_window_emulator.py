"""Compare real Prepare calls, descriptor reuse and raster setup across views."""
import hashlib,json,os,shutil,socket,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/descriptor-window'/label;folder.mkdir(exist_ok=True)
    for p in OUT.glob('*.DAT'):
        dest=folder/p.name
        if dest.exists() and not os.path.samefile(p,dest):dest.unlink()
        if not dest.exists():os.link(p,dest)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        def get(name,n=1):return api.memory('SRAM',sym[name],n)
        def run(name):api.command(f'RUN_TO {sym[name]//2}');api.wait()
        def table(name,n):
            data=api.memory('FLASH',sym[name],n*2)
            return [int.from_bytes(data[i:i+2],'little') for i in range(0,len(data),2)]
        api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix());run('gauntlet_frame_ready')
        put('monster_paused',2)
        rows=table('s240_map_rows',25);mixers=table('w_mixers',3);entries=table('w_entries',30)
        positions=[(x,0) for x in range(8)]
        positions += [(x*8+3,232) for x in range(64)]
        positions += [((496+x)&511,232+x%3) for x in range(64)]
        positions += [(504,y) for y in range(0,281,8)]
        positions += [(0,y) for y in range(280,-1,-8)]
        for i,(x,y) in enumerate(positions):
            api.command('STEP_INTO');run('Prepare')
            put('s240_x',x,2);put('s240_y',y,2);put('s240_busy',1)
            if i%37==0:put('cached_x',255);put('cached_y',255)
            before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
            api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
            assert after['regs'][1]==0 and after['sp']==before['sp']+2
            assert all(after['regs'][j]==before['regs'][j] for j in (*range(2,18),28,29)),(i,'ABI')
            data=b''.join(api.memory('SRAM',row,31) for row in rows)
            state=b''.join(get(name,n) for name,n in (
                ('cached_x',1),('cached_y',1),('gauntlet_vram_updates',2),('s240_busy',1),
                ('s240_address',3),('s240_stride_lo',1),('s240_stride_hi',1),
                ('s240_fine',1),('s240_yfine',1),('w_delta',1),('w_head',1)))
            # These fields contain firmware addresses; compare table indices.
            if x>272:
                phase=(x>>3)%3;entry=(x>>3)-34
                assert int.from_bytes(get('w_mixer',2),'little')==mixers[phase]
                assert int.from_bytes(get('w_entry_bg',2),'little')==entries[entry]
            cases.append((hashlib.sha256(data).hexdigest(),state.hex()))
            cycles.append(after['cycle']-before['cycle'])
        return cases,cycles
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old_cycles=capture(ROOT/'build/descriptor-window/before','emulator-before')
after,new_cycles=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 scope='Actual Prepare and descriptor kernels: 25 row contents, cache/budget/raster state, wrapped table targets and return ABI; fine/coarse scroll, seam, vertical reuse, lower clamp, forced refills')
(ROOT/'build/descriptor-window/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
