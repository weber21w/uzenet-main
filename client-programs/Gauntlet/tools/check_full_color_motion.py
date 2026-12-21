"""Sustained controller-only motion sample; no code breakpoints/state writes.

Optional older cartridges use the same native SRAM symbol layout (all renderer
variants in this experiment add no BSS). Runtime/menu assertions check those
bindings. Reports include every segment and physical-field counter deltas.
"""
import argparse,hashlib,json,shutil,socket,time
from pathlib import Path
import check_emulator as em
import emulator_host
ROOT=em.ROOT
GAME=ROOT/'build/full-color-256k/game'


def main():
    parser=argparse.ArgumentParser()
    parser.add_argument('--cartridge',type=Path)
    parser.add_argument('--normal',action='store_true',help='Exercise the normal128K renderer')
    parser.add_argument('--axis',choices=('horizontal','vertical'),default='horizontal')
    parser.add_argument('--segments',type=int,default=8)
    parser.add_argument('--fire',action='store_true',help='Alternate20 fields moving and20 fields firing')
    parser.add_argument('--out',type=Path,default=ROOT/'build/full-color-256k/motion-check')
    options=parser.parse_args()
    game=ROOT/'default' if options.normal else GAME
    rom='GAUNT128.UZE' if options.normal else 'GAUNT256.UZE'
    options.cartridge=options.cartridge or game/rom
    if options.segments<2 or options.segments%2:parser.error('--segments must be a positive even count of at least 2')
    out=options.out.resolve();out.mkdir(parents=True,exist_ok=True)
    shutil.copy2(options.cartridge,out/rom);shutil.copy2(game/'Gauntlet.sym',out/'Gauntlet.sym')
    symbols={v[2]:int(v[0],16) for line in (out/'Gauntlet.sym').read_text().splitlines() if len(v:=line.split())==3}
    em.OUT=out
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nFrameMerge=0\nSpiRamPagesMode={3 if options.normal else 4}\nAudioMasterVolume=0\n')
    log=(out/'emulator.log').open('w');proc=emulator_host.launch(out/rom,out,log);api=None
    report=dict(passed=False,controller_only=True,axis=options.axis,fire=options.fire,cartridge_sha256=hashlib.sha256((out/rom).read_bytes()).hexdigest(),segments=[])
    try:
        end=time.monotonic()+25
        while api is None:
            try:api=em.Api(port,skip_frontend=False,resident_bootloader=True,rom_name=rom)
            except OSError:
                if proc.poll() is not None or time.monotonic()>end:raise
                time.sleep(.1)
        assert Path(api.command('GET_ROM_INFO')['path']).resolve()==(out/rom).resolve(),'API belongs to a different cartridge'
        def read(name,n=1):return int.from_bytes(api.memory('SRAM',symbols[name],n),'little')
        def state():return dict(x=read('player_px',2),y=read('player_py',2),health=read('player_health',2),frontend=read('gauntlet_frontend'),ready=read('gauntlet_ready'))
        def advance(n):
            api.frames(n);assert not read('s240_error'),('Game error',read('s240_error'),state())
        def tap(mask,settle=120):
            api.command(f'SET_INPUT 0 {mask} 7');advance(6);api.command('SET_INPUT 0 0 1');advance(settle)
        for _ in range(20):
            advance(60)
            if read('gauntlet_frontend')==1 and read('s240_enabled')==1:break
        assert read('gauntlet_frontend')==1,state()
        advance(90);tap(8);assert read('gauntlet_frontend')==2,state()
        tap(8);assert read('gauntlet_frontend')==3,state()
        tap(128);tap(8,180);assert read('render_lines_count')==8,state()
        tap(1,1)
        for _ in range(30):
            advance(60)
            if read('gauntlet_ready'):break
        assert read('gauntlet_ready'),state()
        advance(240);report['start']=state()
        directions=(128,64) if options.axis=='horizontal' else (32,16)
        for index,mask in enumerate(directions*(options.segments//2)):
            fields=read('vsync_counter',2);misses=read('s240_missed');pictures=read('s240_frames',2);before=state()
            if options.fire:
                # PlayerTick intentionally stops movement while firing.
                api.command(f'SET_INPUT 0 {mask} 21');advance(20)
                api.command(f'SET_INPUT 0 {mask|256} 21');advance(20)
            else:
                api.command(f'SET_INPUT 0 {mask} 41');advance(40)
            api.command('SET_INPUT 0 0 1')
            shots=api.memory('SRAM',symbols['shots'],12) if options.fire else bytes(12)
            report['segments'].append(dict(direction={128:'right',64:'left',32:'down',16:'up'}[mask],
                fields=(read('vsync_counter',2)-fields)&65535,missed_fields=(read('s240_missed')-misses)&255,
                published_fields=(read('s240_frames',2)-pictures)&65535,before=before,after=state(),
                active_shots=sum(bool(shots[n]) for n in (5,11))))
        assert all(s['after']['health'] and s['after']['ready'] and not s['after']['frontend'] for s in report['segments']),report
        assert sum((s['before']['x'],s['before']['y'])!=(s['after']['x'],s['after']['y']) for s in report['segments'])>=min(6,options.segments),report
        axis='x' if options.axis=='horizontal' else 'y'
        assert sum(s['before'][axis]!=s['after'][axis] for s in report['segments'])>=min(6,options.segments),('Requested motion axis did not move',options.axis,report)
        if options.fire:assert any(s['active_shots'] for s in report['segments']),'Expected live projectiles while holding fire'
        report.update(passed=True,fields=sum(s['fields'] for s in report['segments']),
            missed_fields=sum(s['missed_fields'] for s in report['segments']),published_fields=sum(s['published_fields'] for s in report['segments']))
    finally:
        if api:api.close()
        proc.terminate();proc.wait(timeout=10);log.close()
        (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))


if __name__=='__main__':main()
