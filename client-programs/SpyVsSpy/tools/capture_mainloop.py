#!/usr/bin/env python3
"""Capture whole original work iterations after a fresh NES reset.

Spans with NMI/video-tick or direct device effects are filtered for pure-call
replay. This does not verify full timing or replace user gameplay movies.
"""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import select
import shutil
import struct
import subprocess
import time
from rom import ROOT,Rom,source_rom,write_if_changed


def main(args):
    out=ROOT/'data/reference-mainloop';out.mkdir(parents=True,exist_ok=True)
    rom=Rom.read(source_rom());shim=out/'realpath.so'
    subprocess.run(['cc','-shared','-fPIC','-Wall','-Wextra','-Werror',str(ROOT/'tools/fceux_realpath.c'),'-o',str(shim)],check=True)
    lua='local root='+json.dumps(str(out))+'\n'+(ROOT/'tools/reference_mainloop.lua').read_text()
    write_if_changed(out/'capture.lua',lua);(out/'done').unlink(missing_ok=True)
    shutil.copyfile(source_rom(),out/'source.nes')
    fceux=Path(args.fceux).resolve()
    xvfb=Path(args.xvfb or shutil.which('Xvfb') or ROOT/'data/reference/host-tools/unpacked/usr/bin/Xvfb').resolve()
    process=display=None
    with (out/'xvfb.log').open('w') as xlog,(out/'fceux.log').open('w') as log:
        try:
            display=subprocess.Popen([str(xvfb),'-displayfd','1','-screen','0','800x600x24','-nolisten','tcp'],stdout=subprocess.PIPE,stderr=xlog)
            if not select.select([display.stdout],[],[],5)[0]:raise TimeoutError('Private Xvfb startup')
            number=display.stdout.readline().decode().strip();assert number.isdecimal()
            env=dict(os.environ,DISPLAY=':'+number,QT_QPA_PLATFORM='xcb',SDL_VIDEODRIVER='x11',LD_PRELOAD=str(shim))
            process=subprocess.Popen([str(fceux),'--no-config','1','--sound','0','--pal','0','--loadlua',str(out/'capture.lua'),str(out/'source.nes')],cwd=out,env=env,stdout=log,stderr=log)
            while not (out/'done').exists():
                if process.poll() is not None:raise RuntimeError('FCEUX exited before capture completion')
                time.sleep(.05)
        finally:
            if process is not None and process.poll() is None:process.kill();process.wait(timeout=5)
            if display is not None:display.terminate();display.wait(timeout=5);display.stdout.close()
    raw=(out/'mainloop.bin').read_bytes();assert raw[:8]==b'SPYLOP01'
    count=0;start=8
    while start<len(raw):
        pads=struct.unpack_from('<H',raw,start+12)[0]
        start+=14+8256+3*pads;count+=1
    assert start==len(raw)
    counts={k:int(v) for line in (out/'counts.txt').read_text().splitlines() for k,v in [line.split()]}
    assert count==counts['written'] and count
    digest=lambda p:sha256(p.read_bytes()).hexdigest()
    report={'passed':True,'scope':__doc__,'rom_sha256':rom.digest,'emulator_sha256':digest(fceux),
        'generator_sha256':digest(Path(__file__)),'hook_sha256':digest(ROOT/'tools/reference_mainloop.lua'),
        'script_sha256':digest(out/'capture.lua'),'capture_sha256':digest(out/'mainloop.bin'),'counts':counts,
        'source':'Fresh reset and generated inputs; not a user-provided gameplay capture.',
        'input_plan':['idle 300','Start 20, idle 180','Start 20, idle 180','A 20, idle 120','Right 120','Down 120','Left 120']}
    write_if_changed(out/'report.json',json.dumps(report,indent=2)+'\n')
    print('PASS: original whole-iteration captures',counts)


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--fceux',default='/usr/games/fceux');p.add_argument('--xvfb')
    main(p.parse_args())
