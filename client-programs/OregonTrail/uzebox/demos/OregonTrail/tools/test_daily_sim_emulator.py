#!/usr/bin/env python3
"""Exercise actual rest UI and version-1 checkpoint migration in the release."""
import argparse
import binascii
import ctypes
import hashlib
import json
from pathlib import Path
import struct
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
ROOT=Path(__file__).resolve().parents[1]

def main():
    ap=argparse.ArgumentParser(description=__doc__);ap.add_argument('--emulator',required=True);args=ap.parse_args()
    rom=ROOT/'default/OREGON85.UZE';elf=ROOT/'default/journey-stage/stage.elf'
    programs=ReleasePrograms(ROOT)
    address=symbol(elf,'oregon_party');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted')
    def put(emu,raw):
        crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
        emu.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
    def read(emu):return Party.from_buffer_copy(emu.read('SRAM',address,ctypes.sizeof(Party)))
    report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sd_input_files':['OREGON85.UZE']}
    for version,length in ((1,105),(2,116),(3,122),(4,123)):
        with Emulator(args.emulator,rom) as emu:
            expected=sample_party()
            if version>=2:
                expected.health_frac=77;expected.snow_q8=640;expected.fatigue_q8=205
                expected.weather=6;expected.temperature=2;expected.precip=1;expected.weather_ready=1
            if version>=3:
                expected.random_state[:]=bytes.fromhex('806fc5089f');expected.random_ready=1
            legacy=bytearray(bytes(expected)[:length]);legacy[0]=version
            put(emu,legacy);emu.wait(lambda:programs.active(emu,'journey',consumed=True),frames=1600);emu.run(140)
            assert bytes(read(emu))==bytes(expected)
            assert emu.read('EEPROM',0x700,1)==b'\0'
    report['legacy_migration']='PASS: actual AVR loads version-1/2/3/4 records as version 5, preserves all available state and clears consumed handoff'
    with Emulator(args.emulator,rom) as emu:
        p=sample_party();p.health=36;p.rations=0;p.pace=2;p.landmark=3;p.next_landmark=4;p.route=3;p.leg_remaining=10
        p.condition[:]=[1,0,0,0,0];p.duration[:]=[1,0,0,0,0]
        p.weather=2;p.temperature=2;p.weather_ready=1
        put(emu,bytes(p));emu.wait(lambda:programs.active(emu,'journey',consumed=True),frames=1600);emu.run(140);assert bytes(read(emu))==bytes(p)
        for c in '6\r1\r':
            emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300)
            emu.write('SRAM',shift,bytes((ord(c),)));emu.write('SRAM',key,bytes((ord(c),)))
            emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
        emu.wait(lambda:read(emu).day==18,step=1,frames=80);emu.run(20)
        q=read(emu)
        assert q.items[6]==715 and (q.health,q.health_frac)==(33,102)
        assert q.condition[0]==0 and q.duration[0]==0
        assert q.miles==p.miles and q.leg_remaining==p.leg_remaining
        assert q.ar_q8==825 and q.weather==2 and q.pace==2
        emu.screenshot(ROOT/'tests/results/rest_daily.png')
        report['rest_menu']={'result':'PASS','food_before':730,'food_after':q.items[6],
                            'health_before':36,'health_after':q.health+q.health_frac/256,
                            'expired_condition_cleared':True,'movement':0,'pace_preserved':True}
        unchanged=bytes(read(emu));flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
        emu.command('BREAK SET 0x7818');emu.flash_guard_addresses={0x7818}
        emu.press(1);emu.run(30)
        emu.write('SRAM',shift,b'\x1b');emu.write('SRAM',key,b'\x1b');emu.run(30)
        assert programs.active(emu,'journey',consumed=True) and bytes(read(emu))==unchanged
        assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
        assert not emu.command('RUN_STATUS')['break_hit']
        report['no_menu_reflash']='PASS: B/Escape stay in the journey; no bootloader entry or FLASH/EEPROM change'
    (ROOT/'tests/results/daily_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
