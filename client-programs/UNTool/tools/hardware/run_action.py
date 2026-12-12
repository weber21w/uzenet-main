#!/usr/bin/env python3
"""Run a preloaded bench fixture through ISP mailbox and scope completion.

Requires the physical bench application already in the AVR and its own SD
payload present. Never poll EEPROM during work: ISP reads would reset the AVR.
"""
import argparse
import json
import os
from pathlib import Path
import subprocess
import time
from siglent_scope import Scope

ACTIONS={'backup':1,'stock174':2,'stock170':3,'restore':4,'probe':5,'probe-full':6}


def avr(arguments, log):
    clock=os.environ.get('UNTOOL_ISP_BITCLOCK','50')
    if any(x.startswith('flash:w:') for x in arguments):clock=os.environ.get('UNTOOL_ISP_FLASH_BITCLOCK',clock)
    with log.open('w') as f:
        subprocess.run(['avrdude','-c','avrispmkII','-P','usb','-p','m644','-B',clock,
                        *arguments],stdout=f,stderr=subprocess.STDOUT,check=True)


def write_ihex(path, records):
    """Only allocated, page-aligned EEPROM bytes are written by avrdude 6.3.

    See avr_write()/TAG_ALLOCATED in the upstream v6.3 avr.c implementation.
    Whole eight-byte EEPROM pages avoid filling adjacent bytes with FF.
    """
    lines=[]
    for address, data in records:
        if address%8 or len(data)%8:
            raise ValueError('EEPROM patches must cover complete 8-byte pages')
        for pos in range(0,len(data),16):
            chunk=data[pos:pos+16];a=address+pos
            record=bytes([len(chunk),a>>8,a&255,0])+bytes(chunk)
            lines.append(':'+record.hex().upper()+f'{(-sum(record))&255:02X}')
    path.write_text('\n'.join(lines)+'\n:00000001FF\n')


def restore_eeprom(original, folder):
    """Restore complete EEPROM and require an independent exact readback.

    If ISP verification fails, read again and repair only differing full pages;
    never accept a failed write merely because it was probably successful.
    """
    wanted=original.read_bytes()
    if len(wanted)!=2048:raise ValueError('Expected complete EEPROM backup')
    folder.mkdir(parents=True,exist_ok=False,mode=0o700)
    for attempt in range(4):
        current=folder/f'read-{attempt}.bin'
        avr(['-n','-U',f'eeprom:r:{current}:r'],folder/f'read-{attempt}.log')
        actual=current.read_bytes()
        if actual==wanted:
            return {'verified':True,'repair_passes':attempt}
        if len(actual)!=2048:raise ValueError('Incomplete EEPROM readback')
        if attempt==3:raise ValueError('EEPROM differs after three repair passes')
        records=[(i,wanted[i:i+8]) for i in range(0,2048,8) if actual[i:i+8]!=wanted[i:i+8]]
        patch=folder/f'patch-{attempt}.hex';write_ihex(patch,records)
        try:
            avr(['-U',f'eeprom:w:{patch}:i'],folder/f'write-{attempt}.log')
        except subprocess.CalledProcessError:
            # The next full read determines exactly what must be repaired.
            pass


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('action',choices=ACTIONS)
    p.add_argument('--eeprom-base',type=Path,required=True)
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--timeout',type=int,default=1800)
    p.add_argument('--backup-result',type=Path)
    p.add_argument('--capture',action='store_true')
    p.add_argument('--isolated-spi',action='store_true',help='Require separately verified isolation of the SD and ISP shared bus')
    p.add_argument('--expected-md5',help='Required original full-flash checksum for probe-full')
    p.add_argument('--native-reset',action='store_true',help='Read-only check with production EspBootFlash reset/probe behavior')
    p.add_argument('--idle-high',action='store_true',help='Read-only comparison: hold TX GPIO latch high during baud changes')
    a=p.parse_args()
    if a.action=='probe-full':
        try:
            if len(bytes.fromhex(a.expected_md5 or ''))!=16:raise ValueError()
        except ValueError:p.error('probe-full requires a 16-byte --expected-md5')
    if a.action in ('stock174','stock170','restore'):
        if a.backup_result is None: p.error('A verified backup result is required')
        r=json.loads(a.backup_result.read_text())
        if not (r.get('action')=='backup' and r.get('success') and r.get('completed_bytes')==4194304):
            p.error('Backup result is not a successful full-flash backup')
    if a.action in ('backup','stock174','stock170','restore') and not a.isolated_spi:
        p.error('SD actions disabled with a directly attached ISP: isolate the SPI bus first. Read-only probe/probe-full do not use SD.')
    if (a.native_reset or a.idle_high) and a.action not in ('probe','probe-full'):
        p.error('The native reset comparison is read-only')
    e=bytearray(a.eeprom_base.read_bytes())
    if len(e)!=2048: p.error('Expected a complete original ATmega644 EEPROM backup')
    e[0x700:0x708]=b'UZBENCH'+bytes([ACTIONS[a.action]])
    e[0x708:0x710]=bytes([255-ACTIONS[a.action],0xa7])+bytes(6)
    e[0x70a]=int(a.native_reset)
    e[0x70b]=int(a.idle_high)
    e[0x710:0x744]=bytes(0x34)
    a.output.mkdir(parents=True,exist_ok=False,mode=0o700)
    mailbox=a.output/'command-eeprom.hex'
    write_ihex(mailbox,[(0x700,e[0x700:0x710]),(0x710,bytes(0x70))])
    with Scope() as s:
        armed=s.arm_completion()
        (a.output/'scope-armed.json').write_text(json.dumps(armed,indent=2)+'\n')
        print('Completion capture armed; writing one-shot '+a.action+' command',flush=True)
        avr(['-U',f'eeprom:w:{mailbox}:i'],a.output/'start.log')
        start=time.monotonic();last=0
        while True:
            elapsed=time.monotonic()-start
            if s.query('TRMD?')=='TRMD STOP': break
            if elapsed>a.timeout:
                raise TimeoutError('Completion not observed; AVR left running. Do not read ISP while work may be active.')
            if elapsed-last>=30:
                print(json.dumps({'action':a.action,'elapsed_s':round(elapsed),'waiting_for_completion':True}),flush=True)
                last=elapsed
            time.sleep(1)
        print('Completion pulse captured after '+str(round(time.monotonic()-start))+' s',flush=True)
        if a.capture:
            print(s.capture(a.output/'scope'),flush=True)
    result_file=a.output/'result-eeprom.bin'
    avr(['-n','-U',f'eeprom:r:{result_file}:r'],a.output/'result-read.log')
    b=result_file.read_bytes()
    if len(b)!=2048: raise ValueError('Incomplete result EEPROM read')
    result_file.chmod(0o600)
    r={'action':a.action,'success':b[0x714]==128 and b[0x715]==1,
       'completed_bytes':int.from_bytes(b[0x710:0x714],'little'),
       'phase':b[0x714],'result':b[0x715],
       'reset_profile':'native' if b[0x798] else 'diagnostic',
       'tx_idle_high':bool(b[0x799]),
       'rom_boot_mode':None if b[0x798] else b[0x793],'boot_retry':b[0x797],'gpio0_pin_sample':None if b[0x798] else b[0x794]&128,
       'diagnostic':b[0x716],'boot_step':b[0x717],'rom_status':b[0x718],'rom_error':b[0x719],'verify_index':b[0x71a],'sd_bytes':int.from_bytes(b[0x71c:0x720],'little'),'sd_mount_result':b[0x71b],'sd_init_status':b[0x790],
       'flash_id':hex(int.from_bytes(b[0x720:0x724],'little')),
       'public_chip_identity':b[0x724:0x734].hex(),
       'boot_sector_md5':b[0x734:0x744].hex() if a.action=='probe' else None,
       'elapsed_s':round(time.monotonic()-start)}
    if a.action in ('probe','probe-full'):
        r['sd_not_used']=True
        r['sd_bytes']=r['sd_mount_result']=r['sd_init_status']=None
    if a.action=='probe-full':
        r['full_flash_read_succeeded']=r['success']
        r['full_flash_md5']=b[0x734:0x744].hex() if r['success'] else None
        r['full_flash_matches_original']=r['success'] and r['full_flash_md5']==a.expected_md5.lower()
        r['success']=r['full_flash_matches_original']
    (a.output/'result.json').write_text(json.dumps(r,indent=2)+'\n')
    print(json.dumps(r),flush=True)
    if not r['success']: raise SystemExit(1)


if __name__=='__main__':
    os.umask(0o077)
    main()
