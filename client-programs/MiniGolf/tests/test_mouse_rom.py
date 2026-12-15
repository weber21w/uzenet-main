#!/usr/bin/env python3
"""Exercise actual GPIO polling and game controls with full 32-bit reports."""
import argparse
import json
import os
from pathlib import Path
import struct
import subprocess
import sys
import time
from test_pair_rom import ROOT,layout,wire_packet

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator-root',type=Path,required=True)
    parser.add_argument('--work',type=Path,required=True)
    args=parser.parse_args();sys.path.insert(0,str(args.emulator_root/'tools'))
    from cuzebox_api import CUzeBoxApi
    from test_uzenet_room import port
    offsets=layout();work=args.work.resolve();work.mkdir(exist_ok=False)
    (work/'config.cfg').write_text('ResidentBootloader=0\nRenderPath=3\n')
    apiport=port();log=(work/'emulator.log').open('w')
    proc=subprocess.Popen([str(args.emulator_root/'cuzebox'),'--headless','--api-port',str(apiport),str(ROOT/'build/MINIGOLF.UZE')],cwd=work,
        env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
    api=CUzeBoxApi(port=apiport);checks=[]
    try:
        api.wait_ready(20)
        def cmd(text):
            r=api.command(text);assert r.get('ok'),(text,r);return r
        cmd('LOAD_SYMBOLS '+str(ROOT/'build/MiniGolf.elf'))
        base=cmd('READ_SYMBOL mg_game')['addr'];reports=cmd('READ_SYMBOL reports')['addr']
        tick=cmd('READ_SYMBOL MgTick')['addr']
        def read(address,n):return bytes(cmd(f'READ_MEM SRAM {address} {n}')['values'])
        def field(name,n=1):return read(base+offsets[name],n)
        def paused():
            until=time.monotonic()+10
            while not cmd('GET_STATE')['paused']:
                assert time.monotonic()<until,'breakpoint not reached';time.sleep(.01)
        def capture(words,expected):
            for p,word in enumerate(words):cmd(f'SET_INPUT {p} {word} 60')
            for attempt in range(10):
                cmd(f'RUN_TO {tick}');paused()
                actual=[struct.unpack('<HbbB',read(reports+p*offsets['reportSize'],5)) for p in range(2)]
                if all(actual[p][:4]==expected[p] for p in range(2)):
                    cmd('STEP_OUT');paused();return actual
                cmd('STEP_OUT');paused()
            raise AssertionError(('32-bit GPIO report mismatch',actual,expected))
        # The snapshot is at the actual game tick, after the real latch/clock
        # transaction. No game-memory replacement or synthetic decoder call.
        capture([wire_packet(16|64,7,-5),wire_packet(0x8200,-3,2)],[(16|64,7,-5,1),(256,-3,2,1)])
        checks.append('both ports: simultaneous button word and signed X/Y through GPIO')
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        cmd('RESET');cmd('RESUME');time.sleep(.5)
        def button(mask,p=0):
            cmd(f'SET_INPUT {p} {mask} 6');time.sleep(.15);cmd(f'CLEAR_INPUT {p}');time.sleep(.15)
        def wait(state):
            until=time.monotonic()+25
            while field('state')[0]!=state:
                assert time.monotonic()<until,(state,field('state'));time.sleep(.05)
        button(256);wait(3);button(256);wait(4)
        cmd('PAUSE')
        original=field('balls',offsets['ballSize']*2)[offsets['direction']]
        capture([wire_packet(64,5,-7),0],[(64,5,-7,1),(0,0,0,0)])
        input_state=field('input',8)
        assert struct.unpack_from('<H',input_state)[0]&64 and struct.unpack_from('bb',input_state,4)==(5,-7)
        direction=field('balls',offsets['ballSize']*2)[offsets['direction']]
        assert direction!=original
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        assert field('balls',offsets['ballSize']*2)[offsets['direction']]==direction
        checks.append('combined mouse aiming plus D-pad in one update; no replayed motion')
        capture([0x8200,0],[(256,0,0,1),(0,0,0,0)]);assert field('state')[0]==5
        capture([0x8000,0],[(0,0,0,1),(0,0,0,0)]);assert field('state')[0]==8
        assert field('strokes',18)[0]==1
        checks.append('legacy SNES/Hyperkin report: left-button power and release-to-putt')
        cmd('RESUME');wait(4);cmd('SCREENSHOT '+str(work/'mouse-aim.bmp'))
        # Mouse GUI navigation and D-pad GUI navigation share the same menu.
        cmd('RESET');cmd('RESUME');time.sleep(.5);cmd('PAUSE')
        capture([wire_packet(0,-40,-9),0],[(0,-40,-9,1),(0,0,0,0)])
        assert field('startScreenOptionIdx')[0]==2
        capture([16,0],[(16,0,0,0),(0,0,0,0)]);assert field('startScreenOptionIdx')[0]==1
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        capture([0x8200,0],[(256,0,0,1),(0,0,0,0)]);assert field('state')[0]==1
        checks.append('mouse hover, then D-pad menu navigation, then mouse click')
        capture([0x8100,0],[(1,0,0,1),(0,0,0,0)]);assert field('state')[0]==0
        capture([0x8000,0],[(0,0,0,1),(0,0,0,0)])
        capture([32,0],[(32,0,0,0),(0,0,0,0)]);assert field('startScreenOptionIdx')[0]==2
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        capture([256,0],[(256,0,0,0),(0,0,0,0)]);assert field('state')[0]==11
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        capture([256,0],[(256,0,0,0),(0,0,0,0)]);assert field('state')[0]==3
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        capture([256,0],[(256,0,0,0),(0,0,0,0)]);assert field('state')[0]==4
        capture([0,0],[(0,0,0,0),(0,0,0,0)])
        capture([0x8200,0],[(256,0,0,1),(0,0,0,0)]);assert field('state')[0]==5
        capture([0x8000,0],[(0,0,0,1),(0,0,0,0)]);assert field('state')[0]==8
        cmd('RESUME');wait(4);assert field('activePlayer')[0]==1;cmd('PAUSE')
        capture([wire_packet(64,50,0),wire_packet(0x8000,6,3)],[(64,50,0,1),(0,6,3,1)])
        current=field('input',8)
        assert current[6]==1 and current[:2]==b'\0\0' and struct.unpack_from('bb',current,4)==(6,3)
        capture([0,0x8200],[(0,0,0,0),(256,0,0,1)]);assert field('state')[0]==5
        capture([0,0x8000],[(0,0,0,0),(0,0,0,1)]);assert field('state')[0]==8
        assert field('strokes',18)[9]==1
        cmd('RESUME');wait(4);assert field('activePlayer')[0]==0
        cmd('SCREENSHOT '+str(work/'local-mouse-play.bmp'))
        checks.append('local P2 mouse aim/putt with inactive P1 pad/mouse ignored')
        (work/'result.json').write_text(json.dumps({'passed':True,'checks':checks,'hardware':'emulated serial reports; physical devices untested'},indent=2)+'\n')
        print('PASS:', '; '.join(checks),flush=True)
    finally:
        api.close();proc.terminate();proc.wait(timeout=5);log.close()
if __name__=='__main__':main()
