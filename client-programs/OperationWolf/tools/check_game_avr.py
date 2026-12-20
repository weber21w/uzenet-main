"""Compare the real AVR combat RAM to source instructions at each tick."""
import argparse,hashlib,json
from check import Emulator,OUT,skip_presentation
from source_game import SourceGame
from check_game_30 import logical_diffs

def main():
    parser=argparse.ArgumentParser();parser.add_argument('--samples',type=int,default=3600);args=parser.parse_args()
    e=Emulator(OUT/'game-avr');a=e.api;source=SourceGame()
    try:
        a.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));a.frames(500)
        e.write('wolf_test_override',1);e.write('wolf_test_inputs',[96,64,4,0,160,64,0,0])
        a.frames(120);e.write('wolf_test_inputs',[96,64,16,0,160,64,0,0])
        entry=next(v for k,v in e.sym.items() if k=='WolfGameSample' or k.startswith('WolfGameSample.'))
        for tick in range(args.samples):
            a.command('STEP_INTO');a.command(f'RUN_TO {entry//2}');a.wait()
            values=a.memory('SRAM',e.sym['wolf_inputs'],4)
            source.tick(values[0],values[1],values[2])
            a.command('STEP_OUT');a.wait()
            expected=bytes(source.sms.ram[:0x580]);actual=a.memory('SRAM',e.sym['wolf_game'],0x580)
            # The first input remains pending until its partner arrives.
            diffs=[] if not tick&1 else logical_diffs(expected,actual)
            assert not diffs,('AVR/source divergence',tick,diffs[:20])
            if tick==10:e.write('wolf_test_inputs',[96,64,0,0,160,64,0,0])
            if tick==120:e.write('wolf_test_inputs',[120,82,1,0,160,64,0,0])
            if tick in (240,480):e.write('wolf_test_inputs',[218,96,3,0,160,64,0,0])
            if tick in (241,481):e.write('wolf_test_inputs',[218,96,1,0,160,64,0,0])
            if tick%120==0:print('AVR/source tick',tick,'matches',flush=True)
        assert e.read('wolf_lost_inputs')==0
        assert e.read('video_misses')==0
        a.screenshot(e.folder/'combat.png')
        report={'status':'passed','source_ram_bytes':0x580,'comparison':'All logical RAM and visible sprites; inactive SAT X/pattern ignored',
                'source_samples':args.samples,'committed_30_hz_updates':args.samples//2,
                'uze_sha256':hashlib.sha256((e.folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'raster_misses':e.read('video_misses'),'lost_input_fields':e.read('wolf_lost_inputs')}
        (OUT/'game-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
    finally:e.close()
if __name__=='__main__':main()
