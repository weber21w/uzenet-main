#!/usr/bin/env python3
"""Observe an RCP_TEST_PLAYER_AI build in a running cuzeBox (local API)."""
import json
from pathlib import Path
import re
import socket
import time
ROOT=Path(__file__).resolve().parents[1]
symbols=(ROOT/'default/RcProAm.map').read_text()
def address(name):
    match=re.search(r'\.bss\.'+name+r'\s+0x([0-9a-f]+)',symbols)
    if not match: match=re.search(r'0x([0-9a-f]+)\s+'+name+r'\s*$',symbols,re.M)
    assert match,name
    return int(match[1],16)-0x800000
with socket.create_connection(('127.0.0.1',24680),timeout=5) as connection:
    stream=connection.makefile('rwb'); json.loads(stream.readline())
    def command(text):
        stream.write((text+'\n').encode()); stream.flush()
        result=json.loads(stream.readline()); assert result.get('ok'),result
        return result
    def read(name,n): return command(f'READ_MEM SRAM {address(name)} {n}')['values']
    command('LOAD_ROM RUN '+(ROOT/'default/RcProAm.uze').as_posix())
    laps=set(); quiet=False; expired=False; seen_notice=False
    deadline=time.monotonic()+180
    while time.monotonic()<deadline:
        warmlo,warmhi,lap,notice=read('feedback',4)
        warm=warmlo+256*warmhi
        if lap==1 and 0<warm<=600:
            assert not any(read('pos_flash',4)),'position badges during warmup'
            quiet=True
        if lap>=2 and notice and lap not in laps:
            laps.add(lap); seen_notice=True
            assert read('rcproam_vm_band_rows',1)==[1]
            time.sleep(0.1)
            command('SCREENSHOT '+(ROOT/f'default/lap-{lap}-emulator.bmp').as_posix())
            print(f'PASS lap {lap}: top strip active, {notice} frames remaining',flush=True)
        if seen_notice and not notice and read('rcproam_vm_band_rows',1)==[0]: expired=True
        if laps=={2,3,4} and expired and not notice:
            assert quiet
            print('PASS actual race: 10-second badge suppression, lap/final/finish strips and full-view return',flush=True)
            break
        time.sleep(0.2)
    else: raise SystemExit(f'FAIL race feedback timeout; observed laps {laps}, latest lap={lap}, warmup={warm}')
