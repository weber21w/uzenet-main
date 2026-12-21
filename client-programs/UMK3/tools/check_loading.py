"""Measure actual AVR loading cycles and verify all resident graphics bytes."""
import argparse,hashlib,json,re,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api

ROOT=Path(__file__).resolve().parents[1]


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--artifacts',type=Path,default=ROOT/'build/actors');parser.add_argument('--run-dir',type=Path,required=True);parser.add_argument('--report',type=Path,required=True)
    args=parser.parse_args();art=args.artifacts.resolve();run=args.run_dir.resolve();run.mkdir(exist_ok=True,parents=True)
    rom=art/'UMK3.UZE';shutil.copy2(rom,run/'UMK3.UZE');blob=rom.read_bytes()
    symbols={p[-1].split('.lto_priv.')[0]:int(p[0],16) for l in (art/'MK.sym').read_text().splitlines() if len(p:=l.split()) in (3,4)}
    listing=(art/'MK.lss').read_text().split('<mk_loading_ready>:',1)[1]
    end=int(re.search(r'^\s*([0-9a-f]+):[^\n]*\bsts\b[^\n]*<walk_error>',listing,re.M)[1],16)+4
    config=run/'config.cfg';config.write_text('SpiRamPagesMode=8\nRenderPath=3\nFrameMerge=0\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
    with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    log=(run/'emulator.log').open('w');proc=subprocess.Popen([str(ROOT.parents[1]/'tools/CUzeboxEX/cuzebox'),'--headless','--paused','--unthrottled','--api-port',str(port),'--config',str(config),str(run/'UMK3.UZE')],cwd=run,stdout=log,stderr=log)
    api=None;report=dict(passed=False,uze_sha256=hashlib.sha256(blob).hexdigest(),loads=[])
    try:
        for _ in range(100):
            try:api=Api(port);break
            except OSError:time.sleep(.1)
        assert api
        def run_to(address):api.command('STEP_INTO');api.command(f'RUN_TO {address//2}');api.wait()
        def label(n):run_to(symbols[n])
        def value(n):return api.memory('SRAM',symbols[n],1)[0]
        def measure(name):
            label('mk_loading_ready');start=api.command('READ_REGS')['cycle'];run_to(end);stop=api.command('READ_REGS')['cycle']
            assert value('walk_error')==0
            report['loads'].append(dict(name=name,cycles=stop-start,seconds=(stop-start)/28636360))
            print(name,round((stop-start)/28636360,3),'emulated seconds',flush=True)
        def confirm():
            api.command(f'WRITE_MEM SRAM {symbols["mk_game_mode"]&4095} 0')
            api.command('SET_INPUT 0 8 1000')
        graphics_size=int(re.search(r'#define MK_ASSET_BYTES (\d+)UL',(art/'assets.h').read_text())[1])
        def menu_ready():
            if 'mk_title_ready' in symbols:
                label('mk_title_ready');api.frames(3);api.command('SET_INPUT 0 8 120');label('mk_front_ready')
                api.command('CLEAR_INPUT 0');api.frames(3)
            else:label('mk_front_ready')
        measure('cold_menu');menu_ready()
        confirm();measure('cold_match');api.command('CLEAR_INPUT 0')
        assert api.memory('SPIRAM',0,graphics_size)==blob[61952:61952+graphics_size],'cold fighter bank mismatch'
        label('mk_fight_ready');api.command(f'WRITE_MEM SRAM {symbols["mk_match_done"]&4095} 1')
        measure('return_to_menu');menu_ready();confirm();measure('warm_match');api.command('CLEAR_INPUT 0')
        assert api.memory('SPIRAM',0,graphics_size)==blob[61952:61952+graphics_size],'retained fighter bank mismatch'
        if 'graphics_loaded' in symbols:
            assert report['loads'][3]['seconds']<report['loads'][1]['seconds']/10,'warm match reloaded resident graphics'
        report['resident_graphics_bytes_verified']=graphics_size*2;report['passed']=True
    finally:
        args.report.write_text(json.dumps(report,indent=2)+'\n')
        if api:api.close()
        proc.terminate()
        try:proc.wait(timeout=5)
        except subprocess.TimeoutExpired:proc.kill();proc.wait()
        log.close()


if __name__=='__main__':main()
