"""Debugger observation of actual hero-art inputs, not a deadline benchmark."""
import hashlib,json,re,shutil,socket,subprocess,time
from pathlib import Path
import check_emulator as em
import emulator_host
ROOT=em.ROOT


def main():
    game=ROOT/'default';out=ROOT/'build/128k-hero-art-boundary-study/workload';out.mkdir(parents=True,exist_ok=True)
    for name in ('GAUNT128.UZE','Gauntlet.sym'):shutil.copy2(game/name,out/name)
    symbols={v[2]:int(v[0],16) for line in (out/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    disassembly=subprocess.check_output(['avr-objdump','-d',str(game/'Gauntlet.elf')],text=True)
    body=disassembly[disassembly.index('<PlayerSpritesDraw>:'):].split('\n\n')[0]
    lines=body.splitlines();calls=[lines[i+1] for i,line in enumerate(lines) if re.search(r'ldi\s+r20, 0x80',line)]
    assert len(calls)==1 and '<SpiReadSmall1>' in calls[0],calls
    breakpoint=int(calls[0].strip().split(':')[0],16)//2
    em.OUT=out
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nFrameMerge=0\nSpiRamPagesMode=3\nAudioMasterVolume=0\n')
    log=(out/'emulator.log').open('w');proc=emulator_host.launch(out/'GAUNT128.UZE',out,log);api=None
    report=dict(passed=False,cartridge_sha256=hashlib.sha256((out/'GAUNT128.UZE').read_bytes()).hexdigest(),
        scope='128 actual main-hero artwork call inputs, controller-driven level1 movement/fire in both axes. Breakpoints observe renderer coordinates including preview. Not a deadline benchmark, multiplayer test, or clipping frequency estimate for the whole game.',samples=[])
    try:
        end=time.monotonic()+25
        while api is None:
            try:api=em.Api(port,skip_frontend=False,resident_bootloader=True)
            except OSError:
                if proc.poll() is not None or time.monotonic()>end:raise
                time.sleep(.1)
        assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(out/'GAUNT128.UZE').resolve()
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
        def advance(n):api.frames(n);assert not read('s240_error')
        def tap(mask,settle=120):
            api.command(f'SET_INPUT 0 {mask} 7');advance(6);api.command('SET_INPUT 0 0 1');advance(settle)
        for _ in range(20):
            advance(60)
            if read('gauntlet_frontend')==1 and read('s240_enabled')==1:break
        assert read('gauntlet_frontend')==1
        advance(90);tap(8);assert read('gauntlet_frontend')==2
        tap(8);assert read('gauntlet_frontend')==3
        tap(128);tap(8,180);assert read('render_lines_count')==8
        tap(1,1)
        for _ in range(30):
            advance(60)
            if read('gauntlet_ready'):break
        assert read('gauntlet_ready');advance(240)
        # Four directions, alternate movement and aimed fire every sixteen draws.
        masks=(128,128|256,64,64|256,32,32|256,16,16|256)
        for index in range(128):
            mask=masks[index//16]
            if index%16==0:api.command(f'SET_INPUT 0 {mask} 100000')
            if index:api.command('STEP_INTO')
            api.command(f'RUN_TO {breakpoint}');api.wait()
            regs=api.command('READ_REGS')['regs'];py=regs[16]|(regs[17]<<8);cached_y=read('cached_y')
            assert regs[20]==128 and regs[8]==0 and not regs[11]
            relative=py-(cached_y+1)*8;assert -15<=relative<192,relative
            first=max(0,-relative);last=min(16,192-relative)
            assert read('gauntlet_ready') and read('player_health',2) and not read('s240_error')
            shots=api.memory('SRAM',symbols['shots'],12)
            report['samples'].append(dict(index=index,controller=mask,px=(regs[14]|(regs[15]<<8))&511,
                py=py,cached_y=cached_y,relative_top=relative,active_shots=sum(bool(shots[n]) for n in (5,11)),
                drawable_rows=last-first,fields=read('vsync_counter',2)))
        for mask,axis in ((128,'px'),(64,'px'),(32,'py'),(16,'py')):
            assert len({s[axis] for s in report['samples'] if s['controller']==mask})>1,(mask,axis)
        assert any(s['active_shots'] for s in report['samples'] if s['controller']&256)
        report.update(passed=True,draws=len(report['samples']),clipped_draws=sum(s['drawable_rows']<16 for s in report['samples']),
            source_bytes_saved=sum((16-s['drawable_rows'])*8 for s in report['samples']))
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10);log.close()
        (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='samples'},indent=2))


if __name__=='__main__':main()
