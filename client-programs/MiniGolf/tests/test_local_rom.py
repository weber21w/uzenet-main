#!/usr/bin/env python3
"""Verify solo and both local controller seats in the packaged AVR ROM."""
import argparse
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time
from test_pair_rom import ROOT,layout
def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator-root',required=True,type=Path)
    args=parser.parse_args();sys.path.insert(0,str(args.emulator_root/'tools'))
    from cuzebox_api import CUzeBoxApi
    from test_uzenet_room import port
    offsets=layout()
    with tempfile.TemporaryDirectory(prefix='minigolf-local-') as tmp:
        work=Path(tmp);(work/'config.cfg').write_text('ResidentBootloader=0\n')
        apiport=port();log=(work/'emulator.log').open('w')
        process=subprocess.Popen([str(args.emulator_root/'cuzebox'),'--headless','--api-port',str(apiport),str(ROOT/'build/MINIGOLF.UZE')],cwd=work,
            env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},stdout=log,stderr=log)
        api=CUzeBoxApi(port=apiport)
        try:
            api.wait_ready(15)
            def cmd(text):
                r=api.command(text);assert r.get('ok'),(text,r);return r
            cmd('LOAD_SYMBOLS '+str(ROOT/'build/MiniGolf.elf'));base=cmd('READ_SYMBOL mg_game')['addr']
            def field(name):return cmd(f'READ_MEM SRAM {base+offsets[name]} 1')['values'][0]
            def button(mask,player=0):
                cmd(f'SET_INPUT {player} {mask} 6');time.sleep(.15);cmd(f'CLEAR_INPUT {player}');time.sleep(.15)
            def wait(state):
                until=time.monotonic()+30
                while field('state')!=state:
                    assert time.monotonic()<until,(state,field('state'));time.sleep(.05)
            time.sleep(.4);button(256);wait(3);button(256);wait(4)
            button(256);wait(4);assert field('activePlayer')==0
            # Reset into the title to exercise the actual local-mode menu.
            cmd('RESET');time.sleep(.5)
            button(32);button(32);button(256);wait(11);button(256);wait(3);button(256);wait(4)
            button(256);wait(4);assert field('activePlayer')==1
            # P1 must not be able to aim or shoot on P2's turn.
            button(256,0);assert field('state')==4
            button(256,1);wait(4);assert field('activePlayer')==0
            cmd('SCREENSHOT '+str(ROOT/'build/local-play.bmp'))
            print('PASS: packaged AVR solo putt, local menu, P1/P2 shots and rejection of the inactive controller')
        finally:
            api.close();process.terminate();process.wait(timeout=5);log.close()
if __name__=='__main__':main()
