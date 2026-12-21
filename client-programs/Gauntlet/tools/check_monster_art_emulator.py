"""Compare actual SPI art and Stamp inputs in old/new LevelMonster firmware."""
import json,os,shutil,socket,subprocess,time
import check_emulator as em
from check_emulator import Api,ROOT,OUT

def capture(firmware,label):
    folder=ROOT/'build/monster-art'/label;folder.mkdir(exist_ok=True)
    for p in OUT.glob('*.DAT'):
        dest=folder/p.name
        if dest.exists() and not os.path.samefile(p,dest):dest.unlink()
        if not dest.exists():os.link(p,dest)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(firmware/name,folder/name)
    em.OUT=folder
    sym={v[2]:int(v[0],16) for line in (folder/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (folder/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nSystemMessages=0\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    startup=subprocess.STARTUPINFO();startup.dwFlags|=subprocess.STARTF_USESHOWWINDOW;startup.wShowWindow=0
    log=(folder/'emulator.log').open('w')
    proc=subprocess.Popen([str(OUT/'cuzebox.exe'),str(folder/'GAUNT128.UZE')],cwd=folder,startupinfo=startup,stdout=log,stderr=log)
    api=None;cases=[];cycles=[];stack=[]
    try:
        for _ in range(200):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        for kind in (3,18,19,20,21,22,23,24,25,26,72):
            for direction in (0,7):
                api.command('LOAD_ROM WAIT '+(folder/'GAUNT128.UZE').as_posix())
                api.command(f'RUN_TO {sym["LevelMonster"]//2}');api.wait()
                api.command(f'WRITE_REG R20 {kind}');api.command(f'WRITE_REG R18 {direction}')
                # Exercise both absent and nonzero/wrapping teleporter art.
                if kind==26:api.command(f'WRITE_MEM SPIRAM 11821 {250 if direction else 0} 3')
                before=api.command('READ_REGS')
                ret=int.from_bytes(api.memory('SRAM',before['sp']+1,2),'big')
                api.command(f'RUN_TO {sym["Stamp"]//2}');api.wait()
                at=api.command('READ_REGS');r=at['regs'];word=lambda i:r[i]|r[i+1]<<8
                cases.append((kind,direction,r[24],r[22],r[16],api.memory('SRAM',word(20),4).hex(),api.memory('SRAM',word(18),4).hex()))
                cycles.append(at['cycle']-before['cycle']);stack.append(before['sp']-at['sp'])
                api.command(f'RUN_TO {ret}');api.wait();after=api.command('READ_REGS')
                assert after['regs'][1]==0 and after['sp']==before['sp']+2
                assert all(after['regs'][i]==before['regs'][i] for i in (*range(2,18),28,29)),(kind,direction,'callee ABI')
        return cases,cycles,stack
    finally:
        if api:api.close()
        if proc.poll() is None:proc.terminate()
        proc.wait();log.close()

before,old_cycles,old_stack=capture(ROOT/'build/monster-art/before','emulator-before')
after,new_cycles,new_stack=capture(OUT,'emulator-after')
assert before==after,[(a,b) for a,b in zip(before,after) if a!=b]
report=dict(passed=True,cases=len(after),before_cycles=old_cycles,after_cycles=new_cycles,
 before_stamp_stack=old_stack,after_stamp_stack=new_stack,
 scope='Actual SPI reads and Stamp tile/palette arguments; complete LevelMonster return ABI')
(ROOT/'build/monster-art/emulator.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
