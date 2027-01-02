#!/usr/bin/env python3
"""Four real AVR instances through private local Identity + Room TLS/UDP.
Requires the existing CUzeBoxEX and uzenet checkout, never production access.
"""
import argparse
import json
import os
from pathlib import Path
import shutil
import socket
import subprocess
import sys
import time

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--build',type=Path,required=True)
    parser.add_argument('--trace',action='store_true',help='Log coprocessor request headers for UART diagnosis')
    parser.add_argument('--emulator',type=Path,default=Path('/home/datastream/dev/cuzebox-ex'))
    parser.add_argument('--server-root',type=Path,default=Path('/home/datastream/dev/uzenet-main-quickfixes'))
    args=parser.parse_args();build=args.build.resolve();emu=args.emulator.resolve()
    sys.path.insert(0,str(emu/'tools'))
    from uzenet_local import LocalNetwork
    from cuzebox_api import CUzeBoxApi
    out=build/('four-'+str(int(time.time())));network=LocalNetwork(args.server_root,out,4,9600)
    syms={}
    for line in subprocess.check_output(['avr-nm','-S',str(build/'NHL94.elf')],text=True).splitlines():
        p=line.split()
        if len(p)==4 and p[2].lower() in ('b','d'):syms[p[3]]=(int(p[0],16)-0x800000,int(p[1],16))
        elif len(p)==3 and p[1].lower() in ('b','d'):syms[p[2]]=(int(p[0],16)-0x800000,1)
    apis=[]
    try:
        network.start()
        for i,record in enumerate(network.identities):
            folder=record['config'].parent
            cfg=record['config'].read_text().replace('ResidentBootloader=1','ResidentBootloader=0').replace('SpiRamPagesMode=8','SpiRamPagesMode=0')
            record['config'].write_text(cfg);shutil.copyfile(build/'NHL94.UZE',folder/'NHL94.UZE')
            with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
            network.launch([emu/'cuzebox','--headless','--no-update-check','--config',record['config'],
                '--data-dir',folder/'user-data','--api-port',port,folder/'NHL94.UZE'],cwd=folder,
                env={**os.environ,**({'CU_COPROC_TRACE':'1'} if args.trace else {}),'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'},name='emulator-'+str(i))
            api=CUzeBoxApi(port=port);api.wait_ready(20);apis.append(api)
        def command(api,text):
            r=api.command(text)
            if not r.get('ok'):raise RuntimeError((text,r))
            return r
        def read(i,name):
            a,n=syms[name];return b''.join(bytes(command(apis[i],f'READ_MEM SRAM {a+at} {min(128,n-at)}')['values']) for at in range(0,n,128))
        def state(i):
            return {n:int.from_bytes(read(i,n),'little') for n in ('nhl_scene','nhl_presented','nhl_error','nhl_net_error','nhl_ready','nhl_running','nhl_fields','nhl_logic_ticks','nhl_net_mask','nhl_net_local','nhl_net_checks','nhl_uart_faults','video_misses','net_open')}
        def states():return [state(i) for i in range(4)]
        def wait(check,seconds=45):
            end=time.monotonic()+seconds;last=None
            while time.monotonic()<end:
                last=states()
                if any(s['nhl_error'] or s['nhl_net_error'] or s['nhl_uart_faults'] for s in last):raise AssertionError(last)
                if check(last):return last
                time.sleep(.15)
            raise AssertionError(('timeout',last))
        menu=wait(lambda ss:all(s['nhl_presented']>0 for s in ss));print('menus',menu,flush=True)
        for api in apis:command(api,'SET_INPUT 0 8 600')
        wait(lambda ss:all(s['net_open'] for s in ss),30)
        for api in apis:command(api,'CLEAR_INPUT 0')
        joined=wait(lambda ss:all(s['nhl_scene']==2 and s['nhl_net_mask']==15 for s in ss),90);print('lobby',joined,flush=True)
        for api in apis:command(api,'SET_INPUT 0 8 60')
        time.sleep(1.2)
        for api in apis:command(api,'CLEAR_INPUT 0')
        started=wait(lambda ss:all(s['nhl_ready'] and s['nhl_running'] for s in ss),300);print('started',started,flush=True)
        wait(lambda ss:all(s['nhl_logic_ticks']>=180 for s in ss),120)
        for i,api in enumerate(apis):command(api,f'SET_INPUT 0 {[128|1024,16|1024,64|1024,32|1024][i]} 180')
        wait(lambda ss:all(s['nhl_logic_ticks']>=300 for s in ss),120)
        for i,api in enumerate(apis):command(api,f'SET_INPUT 0 {[1024|1,1024|256,1024|2,1024|512][i]} 100')
        ended=wait(lambda ss:all(s['nhl_logic_ticks']>=500 and s['nhl_net_checks']>=4 for s in ss),120);print('playing',ended,flush=True)
        hashes=[list(read(i,'nhl_check_hash')) for i in range(4)]
        assert all(h==hashes[0] for h in hashes),'Four-console state hashes diverged'
        for api in apis:command(api,'CLEAR_INPUT 0')
        for i,api in enumerate(apis):command(api,f'SCREENSHOT {out/("player-"+str(i+1)+".png")}')
        result=dict(passed=True,players=4,identity='private local test accounts',transport='real Room TLS + authenticated UDP + UART-v4 + AVR/coproc mux',
            menu=menu,lobby=joined,started=started,ended=ended,checkpoint_hashes=hashes,checkpoint_frames=[119,239,359,479],hardware_tested=False,
            icon_passing_inputs=['L+B','L+A','L+Y','L+X'],native_delay_assumption_us=int(os.environ.get('CU_NHL94_NATIVE_US','1000')),scope='Four actual AVR instances and compiled profiles join, play with separate controls, and agree at four network state checkpoints.')
        (build/'four-check.json').write_text(json.dumps(result,indent=2)+'\n')
    except Exception:
        if apis:
            diagnostic=[]
            for i,api in enumerate(apis):
                diagnostic.append(dict(state=state(i),cpu=api.command('READ_REGS'),fault=list(read(i,'nhl_reply_fault')),game_input=list(read(i,'input')),transport=list(read(i,'serial')),serial=api.command('SERIAL_STATUS'),esp=api.command('ESP_STATUS')))
            (out/'failure.json').write_text(json.dumps(diagnostic,indent=2)+'\n')
        raise
    finally:
        for api in apis:api.close()
        network.stop()

if __name__=='__main__':main()
