#!/usr/bin/env python3
"""Profile split video timing, native text/blank paths and foreground SRAM margin."""
import argparse,json,os,subprocess,sys,tempfile,time
from pathlib import Path
from test_pair_rom import ROOT,layout
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',required=True,type=Path)
p.add_argument('--output',type=Path,default=ROOT/'build/text-raster-result.json')
a=p.parse_args();sys.path.insert(0,str(a.emulator_root/'tools'))
from cuzebox_api import CUzeBoxApi
from test_uzenet_room import port
offsets=layout()
with tempfile.TemporaryDirectory(prefix='minigolf-text-') as tmp:
    work=Path(tmp);(work/'config.cfg').write_text('ResidentBootloader=0\n');apiport=port()
    log=(work/'emulator.log').open('w')
    process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--api-port',str(apiport),str(ROOT/'build/MINIGOLF.UZE')],cwd=work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
    api=CUzeBoxApi(port=apiport)
    try:
        api.wait_ready(15)
        def cmd(text):
            r=api.command(text);assert r.get('ok'),(text,r);return r
        cmd('LOAD_SYMBOLS '+str(ROOT/'build/MiniGolf.elf'));time.sleep(.5)
        base=cmd('READ_SYMBOL mg_game')['addr'];entry=cmd('READ_SYMBOL render_text_row')['addr'];tick=cmd('READ_SYMBOL MgTick')['addr']
        def write(field,data):cmd('WRITE_MEM SRAM '+str(base+offsets[field])+' '+' '.join(str(n) for n in data))
        def run(frames):cmd('RUN_FRAMES '+str(frames));api.wait_run_complete(10)
        def hits(addr):return cmd(f'READ_PROFILE {addr} 1')['samples'][0]['hits']
        def measure(expected):
            run(8);assert cmd('READ_SYMBOL render_lines_count')['value']==expected
            cmd('PROFILE CLEAR');cmd('PROFILE ON');cmd('SCANLINE_PROFILE ENABLE');run(60)
            rows=cmd('SCANLINE_PROFILE ROWS 174 60')['rows']
            assert all(r['valid'] and r['line_cycles']==1820 and not r['overrun'] for r in rows)
            return {'active_scanlines':expected,'text_row_calls':hits(entry),'game_ticks_per_60_frames':hits(tick),'scanline_cycles':1820,'overruns':0}
        result={'passed':True,'empty':measure(128)}
        assert result['empty']['text_row_calls']==0
        def button(mask):cmd(f'SET_INPUT 0 {mask} 6');run(10);cmd('CLEAR_INPUT 0');run(10)
        button(256);button(256)
        result['hud']=measure(144);assert abs(result['hud']['text_row_calls']-60*16)<=16
        cmd('SCREENSHOT '+str(ROOT/'build/text-hud.bmp'))
        # A presentation fixture exposes all six text rows without matchmaking;
        # the separate paired test exercises real entry/editing and transport.
        write('online',[1]);write('chatEditing',[1]);write('chatLength',[3]);write('chatDraft',list(b'www\0'))
        result['input']=measure(176);assert abs(result['input']['text_row_calls']-60*48)<=48
        assert 56<=result['input']['game_ticks_per_60_frames']<=64
        cmd('SCREENSHOT '+str(ROOT/'build/text-input.bmp'))
        write('chatEditing',[0]);write('online',[0]);write('state',[0,0])
        result['closed']=measure(128);assert result['closed']['text_row_calls']==0
        a.output.write_text(json.dumps(result,indent=2)+'\n')
        print(json.dumps(result),flush=True)
    finally:
        api.close();process.terminate();process.wait(5);log.close()
