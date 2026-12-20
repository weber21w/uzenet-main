#!/usr/bin/env python3
"""Prepare an identified, verified single-ROM automatic release."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import shutil
import subprocess
from package_uze import verify_uze

ROOT=Path(__file__).resolve().parents[1]
CLIENT='client-programs/3dBilliards'
WORKFLOW='.github/workflows/3dbilliards.yml'

def git(*args):
    return subprocess.check_output(['git','-C',str(ROOT),*args],text=True).strip()

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--commit',required=True);p.add_argument('--repository',default='')
    a=p.parse_args()
    if not re.fullmatch(r'[0-9a-f]{40}',a.commit):p.error('--commit must be a full Git SHA')
    if a.repository and not re.fullmatch(r'[A-Za-z0-9_.-]+/[A-Za-z0-9_.-]+',a.repository):p.error('--repository must be owner/name')
    if git('rev-parse','HEAD')!=a.commit:raise SystemExit('Source commit does not match checkout')
    # Ignore generated files, but refuse attribution to a commit with edited inputs.
    if subprocess.run(['git','-C',str(ROOT),'diff','--quiet','HEAD','--','.']).returncode:
        raise SystemExit('Commit source changes before preparing an attributed release')
    image=ROOT/'default/3dBilliards.uze'
    verify_uze(image,ROOT/'default/dep/uze8ball-data.bin')
    subprocess.run(['python3',str(ROOT/'tools/verify_bitmap_memory.py'),str(ROOT/'default/3dBilliards.elf')],check=True)
    text=subprocess.check_output(['avr-size','-A',str(ROOT/'default/3dBilliards.elf')],text=True)
    sections={k:int(n)for k,n in re.findall(r'^(\.[\w.]+)\s+(\d+)\s+',text,re.M)}
    flash=sections.get('.text',0)+sections.get('.data',0)
    sram=sum(sections.get(k,0)for k in ('.data','.bss','.noinit'))
    if not 0<flash<=61440 or not 0<sram<=3328-64:
        raise SystemExit(f'Memory limits exceeded: flash={flash}, static SRAM={sram}')
    info=dict(source_commit=a.commit,source_tree=git('rev-parse',f'{a.commit}:{CLIENT}'),
        workflow_blob=git('rev-parse',f'{a.commit}:{WORKFLOW}'),
        source_url=(f'https://github.com/{a.repository}/tree/{a.commit}/{CLIENT}' if a.repository else None),
        rom_sha256=hashlib.sha256(image.read_bytes()).hexdigest(),rom_bytes=image.stat().st_size,
        flash_bytes=flash,flash_limit_bytes=61440,static_sram_bytes=sram,
        compiler=subprocess.check_output(['avr-gcc','--version'],text=True).splitlines()[0],
        checks=['host gameplay/audio/art/geometry/mouse tests','UART metadata/lockstep tests',
                'SPI framebuffer restoration and camera/pocket/stripe checks','single-file dependency, padding and CRC',
                'flash limit and guarded SRAM/stack layout','frozen kernel SHA-256'],
        crossplay_baseline=json.loads((ROOT/'shared-core.json').read_text())['baseline'],qualification='Automatic source build; full WAN/emulator/hardware release qualification is separate.')
    out=ROOT/'build/ci-release';out.mkdir(parents=True,exist_ok=True)
    shutil.copyfile(image,out/'3DBILLRD.UZE')
    (out/'build.json').write_text(json.dumps(info,indent=2)+'\n')
    (out/'SHA256SUMS.txt').write_text(''.join(hashlib.sha256((out/name).read_bytes()).hexdigest()+'  '+name+'\n'for name in ('3DBILLRD.UZE','build.json')))
    print(json.dumps(info,indent=2))
if __name__=='__main__':main()
