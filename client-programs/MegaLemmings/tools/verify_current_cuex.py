#!/usr/bin/env python3
"""Focused boot/API check using an explicitly selected current CUEX build.

This does not replace the paired network fixture or test a physical console.
The emulator runs in its own directory with dummy SDL video/audio drivers.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import socket
import shutil
import subprocess
import time
from emulator_api import Api

ROOT=Path(__file__).resolve().parent.parent

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True)
    p.add_argument('--bootloader',type=Path,required=True)
    p.add_argument('--output',type=Path,default=ROOT/'default/current-cuex-validation')
    p.add_argument('--fields',type=int,default=300)
    p.add_argument('--blockers',action='store_true',help='exercise focused AVR blocker fixtures after boot')
    p.add_argument('--walker-assignments',action='store_true',help='also exercise Walker/Runner/Lander assignment pauses')
    p.add_argument('--watch-level',type=int,help='run a normal UI WATCH and compare all ticks')
    p.add_argument('--watch-trace',type=Path,help='expected host JSONL trace, optionally gzipped')
    a=p.parse_args(); exe=a.emulator.resolve(); out=a.output.resolve()
    if a.watch_level is not None and (a.watch_trace is None or a.blockers or a.walker_assignments):
        p.error('--watch-level requires --watch-trace and excludes synthetic fixtures')
    out.mkdir(parents=True,exist_ok=True)
    rom=out/'MEGALEMM.uze'
    shutil.copyfile(ROOT/'default/MEGALEMM.uze',rom)
    with socket.socket() as s:
        s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
    (out/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nRenderPath=3\nFrameRateLimiter=0\nSpiRamPagesMode=3\nResidentBootloader=1\nResidentBootloaderFile={a.bootloader.resolve().as_posix()}\nAudioMasterVolume=0\n')
    sym={v[-1]:int(v[0],16) for line in (ROOT/'default/network-validation/MEGALEMM.sym').read_text().splitlines() if len(v:=line.split())==3}
    report=dict(passed=False,emulator=str(exe),emulator_sha256=hashlib.sha256(exe.read_bytes()).hexdigest(),
                rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest())
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    api=None
    with (out/'emulator.log').open('w') as log:
        process=subprocess.Popen([str(exe),'--headless','--paused','--unthrottled','--api-port',str(port),str(rom)],cwd=out,stdout=log,stderr=log,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},
            creationflags=subprocess.CREATE_NO_WINDOW if os.name=='nt' else 0)
        try:
            for _ in range(100):
                try: api=Api(port,False); break
                except OSError:
                    if process.poll() is not None: raise RuntimeError('CUEX exited; see emulator.log')
                    time.sleep(.1)
            if api is None: raise RuntimeError('CUEX API did not start')
            report['hello']=api.hello
            report['help']=api.command('HELP')
            api.command('LOAD_ROM WAIT '+rom.as_posix())
            report['eeprom_boot_choice']=api.memory('EEPROM',0x16,1).hex()
            report['debug_info']=api.command('GET_DEBUG_INFO')
            report['boot_state']=api.command('GET_STATE')
            api.frames(a.fields)
            ready=api.memory('SRAM',sym['dataReady'],1)
            report['data_ready']=ready.hex()
            report['fields']=a.fields
            report['state_after_boot']=api.command('GET_STATE')
            report['registers_after_boot']=api.command('READ_REGS')
            report['sd_status']=api.command('SD_STATUS')
            report['boot_variables']={n:api.memory('SRAM',v,1).hex() for n,v in sym.items()
                                      if n in ('gameMode','dataReady','dataError','dataLoadError','loadError','mode','gameBits','gameBits2','datafileDiagnostic')}
            assert ready==b'\1',('level pack boot failed',ready)
            actual_flash=api.memory('FLASH',0,61440)
            expected_flash=rom.read_bytes()[512:512+61440]
            report['flash_matches_rom']=actual_flash==expected_flash
            report['flash_sha256']=hashlib.sha256(actual_flash).hexdigest()
            assert actual_flash==expected_flash,'Emulated application flash differs from selected ROM'
            if a.blockers or a.walker_assignments:
                from cuex_blocker_probe import verify
                report['blockers']=verify(api,sym,setup_only=a.walker_assignments and not a.blockers)
            if a.walker_assignments:
                from cuex_blocker_probe import verify_walker_assignments
                report['walker_assignments']=verify_walker_assignments(api,sym)
            if a.watch_level is not None:
                from cuex_watch_probe import verify
                report['watch']=verify(api,sym,a.watch_level,a.watch_trace)
            report['passed']=True
            (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
            print(json.dumps({k:v for k,v in report.items() if k in ('passed','emulator','emulator_sha256','rom_sha256','hello','data_ready','blockers','walker_assignments','watch')},indent=2))
        finally:
            (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
            if api:
                try: api.command('QUIT')
                except (OSError,ValueError): pass
                api.close()
            try: process.wait(timeout=5)
            except subprocess.TimeoutExpired:
                process.terminate(); process.wait(timeout=5)

if __name__=='__main__': main()
