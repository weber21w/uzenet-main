"""Compare actual movement, collisions and interactions in old/new firmware."""
import hashlib,json,os,shutil,socket,struct,subprocess,time,zlib
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/player-axis'/label;folder.mkdir(exist_ok=True)
    for p in OUT.glob('*.DAT'):
        dest=folder/p.name
        if dest.exists() and not os.path.samefile(p,dest):dest.unlink()
        if not dest.exists():os.link(p,dest)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    # Test-only entry redirect after the level and actors have initialized.
    # PlayerAxis itself and every collision/interaction callee stay untouched.
    rom=bytearray((folder/'GAUNT128.UZE').read_bytes())
    struct.pack_into('<HH',rom,512+sym['PlayerSpritesDraw'],0x940c,sym['PlayerAxis']//2)
    struct.pack_into('<I',rom,334,zlib.crc32(rom[512:]));(folder/'GAUNT128.UZE').write_bytes(rom)
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[]
    fields={'player_px':2,'player_py':2,'player_moves':2,'player_health':2,
        'player_keys':1,'player_bombs':1,'player_treasure':2,'player_attack':1,
        'player_attacks':2,'player_hits':2,'player_kills':2,'player_rank':1,
        'player_notice':1,'player_transition':1,'player_teleport':1,'player_exit':1,
        'interaction_work':1,'gauntlet_level_request':1,'monster_tiles':2,'monster_active':1,
        'player_direction':1,'player_dirty':1,'player_invulnerable':1,'player_firing':1}
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def put(name,value,n=1):api.command(f'WRITE_MEM SRAM {sym[name]&4095} '+' '.join(map(str,value.to_bytes(n,'little'))))
        origins=((144,80),(145,81),(15,16),(0,0),(496,80),(240,200))
        for px,py in origins:
            for x,y in ((-1,0),(1,0),(0,-1),(0,1)):
                for speed in (1,3):
                    api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
                    api.command(f'RUN_TO {sym["PlayerAxis"]//2}');api.wait()
                    for name,value in (('player_px',px),('player_py',py),('player_moves',65534),('player_health',9999)):
                        put(name,value,2)
                    for name,value in (('player_attack',0),('player_transition',0),('interaction_work',0),('player_keys',3),('player_bombs',3)):
                        put(name,value)
                    for reg,value in ((24,x&255),(22,y&255),(20,speed),(18,1),(16,0)):
                        api.command(f'WRITE_REG R{reg} {value}')
                    before=api.command('READ_REGS');ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
                    api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
                    assert after['regs'][1]==0 and after['sp']==before['sp']+2
                    assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(px,py,x,y,speed,'ABI')
                    state=b''.join(api.memory('SRAM',sym[name],n) for name,n in fields.items())
                    world=api.memory('SPIRAM',0,108225)
                    cases.append((state.hex(),hashlib.sha256(world).hexdigest()))
                    cycles.append(after['cycle']-before['cycle'])
            print(label,px,py,'passed',flush=True)
        return cases,cycles
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old_cycles=capture(ROOT/'build/player-axis/before','emulator-before')
after,new_cycles=capture(OUT,'emulator-after')
assert before==after,[(i,a,b) for i,(a,b) in enumerate(zip(before,after)) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 scope='Actual PlayerAxis/collision/interaction calls after level initialization, player state, first 108225 SPI bytes, complete return ABI; test-only drawing entry redirect')
(ROOT/'build/player-axis/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
