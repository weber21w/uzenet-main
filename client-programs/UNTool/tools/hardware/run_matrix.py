#!/usr/bin/env python3
"""Run the backed-up four-MiB stock-AT matrix and restore the original ESP.

This intentionally uses ISP for the temporary test applications. Only the two
self-contained .uze files already staged on SD are runtime inputs.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
from run_action import avr, restore_eeprom

HERE=Path(__file__).resolve().parent
PUBLIC_SHA='bb01d4439c4b5ac2e98b91059c8f68d0de1224e3692a1cbd6b8fb293d9857296'


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--root',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--isolated-spi',action='store_true')
    p.add_argument('--public-uze',type=Path,required=True)
    a=p.parse_args();root=a.root.resolve();out=a.output.resolve()
    if not a.isolated_spi:p.error('This matrix requires separately verified SD/ISP bus isolation; do not run on the directly connected bench.')
    backup=root/'full-esp-backup/result.json';r=json.loads(backup.read_text())
    if not(r.get('success') and r.get('action')=='backup' and r.get('completed_bytes')==4194304):
        p.error('Full ESP backup has not verified')
    public=a.public_uze.read_bytes()
    if hashlib.sha256(public).hexdigest()!=PUBLIC_SHA:p.error('Public ROM does not match staged release')
    original=root/'avr-backup/flash-verified.bin'
    eeprom=root/'bench/eeprom-before-full-test.bin'
    bench=root/'bench/slow-sd-restore-with-original-boot.bin'
    if bench.read_bytes()[61440:]!=original.read_bytes()[61440:]:p.error('Bench bootloader differs from backup')
    out.mkdir(parents=True,exist_ok=False,mode=0o700)
    state={'tests':[],'esp_restored':False,'avr_public_restored':False}
    def save(): (out/'result.json').write_text(json.dumps(state,indent=2)+'\n')
    def run(name,script,args):
        print(json.dumps({'begin':name}),flush=True)
        subprocess.run([sys.executable,'-u',str(HERE/script),*map(str,args)],check=True)
        result=json.loads((out/name/'result.json').read_text())
        if result.get('public_chip_identity') and result['public_chip_identity']!=r['public_chip_identity']:
            raise ValueError('ESP chip identity changed during matrix')
        state['tests'].append({'name':name,**{k:v for k,v in result.items() if k!='screen'}});save()
    def load_bench(name):
        print(json.dumps({'begin':name}),flush=True)
        avr(['-U',f'flash:w:{bench}:r'],out/(name+'.log'))
    failure=None
    try:
        for version in ['174','170']:
            if version=='170':load_bench('load-bench-'+version)
            name='stock'+version
            run(name,'run_action.py',[name,'--eeprom-base',eeprom,'--output',out/name,
                                      '--backup-result',backup,'--timeout','900','--capture','--isolated-spi'])
            name='startup'+version
            expected='1.7.4' if version=='174' else '1.7.0'
            run(name,'run_ui.py',['startup','--elf',root/'bench/STARTUP.elf',
                                  '--original-flash',original,'--eeprom-base',eeprom,
                                  '--backup-result',backup,'--output',out/name,
                                  '--expected-version',expected,'--timeout','180','--capture'])
            name='installer'+version
            run(name,'run_ui.py',['installer','--elf',root/'bench/INSTALLER.elf',
                                  '--original-flash',original,'--eeprom-base',eeprom,
                                  '--backup-result',backup,'--output',out/name,
                                  '--timeout','900','--capture'])
    except Exception as e:
        failure=e;state['error']=str(e);save()
    finally:
        try:
            load_bench('load-bench-for-restore')
            run('restore','run_action.py',['restore','--eeprom-base',eeprom,
                                         '--output',out/'restore','--backup-result',backup,
                                         '--timeout','1800','--capture','--isolated-spi'])
            state['esp_restored']=True;save()
            n=int.from_bytes(public[8:12],'little')
            if not 0<n<=61440:raise ValueError('Invalid public application boundary')
            image=out/'public-with-original-boot.bin'
            image.write_bytes(public[512:512+n]+bytes([255])*(61440-n)+original.read_bytes()[61440:])
            print(json.dumps({'begin':'restore-public-untool'}),flush=True)
            avr(['-U',f'flash:w:{image}:r'],out/'restore-public.log')
            state['eeprom_restore']=restore_eeprom(eeprom,out/'eeprom-restore');save()
            args=['-n']
            for fuse in ['lfuse','hfuse','efuse','lock']:args+=['-U',f'{fuse}:r:{out/(fuse+"-after.bin")}:r']
            avr(args,out/'verify-fuses.log')
            for fuse in ['lfuse','hfuse','efuse','lock']:
                if (out/(fuse+'-after.bin')).read_bytes()!=(root/'avr-backup'/(fuse+'-verified.bin')).read_bytes():
                    raise ValueError('Fuse read differs: '+fuse)
            state['avr_public_restored']=True;state['fuses_unchanged']=True;save()
        except Exception as e:
            state['restore_error']=str(e);save();raise
    state['success']=failure is None;save()
    print(json.dumps(state),flush=True)
    if failure:raise SystemExit(1)


if __name__=='__main__':
    os.umask(0o077)
    main()
