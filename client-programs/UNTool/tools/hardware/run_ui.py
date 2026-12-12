#!/usr/bin/env python3
"""Run an instrumented production startup/installer and read its screen snapshot."""
import argparse
import binascii
import json
import os
from pathlib import Path
import subprocess
import time
from siglent_scope import Scope
from run_action import avr, write_ihex


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('kind',choices=['startup','installer'])
    p.add_argument('--elf',type=Path,required=True)
    p.add_argument('--original-flash',type=Path,required=True)
    p.add_argument('--eeprom-base',type=Path,required=True)
    p.add_argument('--backup-result',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--expected-version')
    p.add_argument('--timeout',type=int,default=600)
    p.add_argument('--capture',action='store_true')
    a=p.parse_args()
    backup=json.loads(a.backup_result.read_text())
    if not (backup.get('action')=='backup' and backup.get('success') and backup.get('completed_bytes')==4194304):
        p.error('A successful full ESP backup is required')
    original=a.original_flash.read_bytes();e=bytearray(a.eeprom_base.read_bytes())
    if len(original)!=65536 or len(e)!=2048:p.error('Expected complete AVR backups')
    a.output.mkdir(parents=True,exist_ok=False,mode=0o700)
    app=a.output/'application.bin'
    subprocess.run(['avr-objcopy','-O','binary','-j','.text','-j','.data',str(a.elf),str(app)],check=True)
    data=app.read_bytes()
    if not 0<len(data)<=61440:raise ValueError('Application exceeds boot boundary')
    image=a.output/'with-original-boot.bin'
    image.write_bytes(data+bytes([255])*(61440-len(data))+original[61440:])
    e[2047]=0xa5
    ep=a.output/'entry-eeprom.hex';write_ihex(ep,[(2040,e[2040:2048])])
    with Scope() as s:
        (a.output/'scope-armed.json').write_text(json.dumps(s.arm_completion(),indent=2)+'\n')
        print('Programming instrumented '+a.kind+'; original bootloader preserved',flush=True)
        avr(['-U',f'flash:w:{image}:r'],a.output/'program.log')
        avr(['-U',f'eeprom:w:{ep}:i'],a.output/'entry.log')
        start=time.monotonic();last=0
        while s.query('TRMD?')!='TRMD STOP':
            elapsed=time.monotonic()-start
            if elapsed>a.timeout:raise TimeoutError('No screen completion; AVR left running')
            if elapsed-last>=30:
                print(json.dumps({'kind':a.kind,'elapsed_s':round(elapsed),'waiting_for_screen':True}),flush=True);last=elapsed
            time.sleep(1)
        print('Stable result screen captured',flush=True)
        if a.capture:print(s.capture(a.output/'scope'),flush=True)
    dest=a.output/'snapshot-eeprom.bin'
    avr(['-n','-U',f'eeprom:r:{dest}:r'],a.output/'read-snapshot.log')
    b=dest.read_bytes();meta=b[1984:2048]
    if len(b)!=2048 or meta[:8]!=b'UZSNAP01':raise ValueError('Screen snapshot marker missing')
    if meta[8] != (1 if a.kind=='startup' else 2):raise ValueError('Wrong instrumentation kind in snapshot')
    n=int.from_bytes(meta[59:61],'little')
    if n!=1978 or binascii.crc_hqx(b[:n],0xffff)!=int.from_bytes(meta[57:59],'little'):
        raise ValueError('Screen snapshot checksum mismatch')
    lines=[''.join(chr(v) if 32<=v<127 else '?' for v in b[i:i+86]).strip() for i in range(0,n,86)]
    version=meta[13:45].split(b'\0')[0].decode('ascii',errors='replace')
    report={'layout':meta[49],'id_read':meta[50],'erase_sent':meta[51],'erase_acked':meta[52],
            'data_sent':meta[53],'stage':meta[54],'blocks_acked':int.from_bytes(meta[55:57],'little')}
    stock_detected=any('ESP AT firmware detected' in line for line in lines)
    tls_absent=any('UzeNet TLS firmware not detected' in line for line in lines)
    success=((version.startswith(a.expected_version) if a.expected_version else True) and
             stock_detected and tls_absent) if a.kind=='startup' else (
        any('SUCCESS: runtime UzeNet firmware verified' in line for line in lines) and
        report['id_read']==1 and report['erase_acked']==1 and report['data_sent']==1 and report['blocks_acked']>0)
    result={'kind':a.kind,'success':success,'version':version,'at_baud':int.from_bytes(meta[9:13],'little'),
            'tool_build':int.from_bytes(meta[45:49],'little'),'stock_detected':stock_detected,'tls_firmware_absent':tls_absent,'report':report,'screen':lines,'elapsed_s':round(time.monotonic()-start)}
    (a.output/'result.json').write_text(json.dumps(result,indent=2)+'\n')
    (a.output/'screen.txt').write_text('\n'.join(lines)+'\n')
    # Version, baud and flash counters are safe; keep raw UI details private.
    print(json.dumps({k:v for k,v in result.items() if k!='screen'}),flush=True)
    if not success:raise SystemExit(1)


if __name__=='__main__':
    os.umask(0o077)
    main()
