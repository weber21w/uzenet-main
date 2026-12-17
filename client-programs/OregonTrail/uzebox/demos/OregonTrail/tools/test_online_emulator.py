#!/usr/bin/env python3
"""Two released AVR ROMs, saved ESP TLS, local Room/Identity and resident chat UI."""
import argparse
import binascii
import contextlib
import ctypes as C
import hashlib
import json
from pathlib import Path
import socket
import struct
import sys
import tempfile
import threading
import time
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,sample_party
from verify_uzenet import View,ROOT
sys.path.insert(0,str(ROOT/'server'))
from oregon_service import OregonService,serve

def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--emulator',type=Path,required=True)
    p.add_argument('--server-root',type=Path,required=True)
    p.add_argument('--fixture-tools',type=Path,required=True)
    a=p.parse_args();sys.path.insert(0,str(a.fixture_tools))
    from uzenet_local import LocalNetwork
    rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey']
    symbols={n:symbol(elf,n) for n in ('oregon_online','bufferedKey','bufferedKeyShifted')}
    out=ROOT/'tests/results';report={'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest()}
    def view(e):return View.from_buffer_copy(e.read('SRAM',symbols['oregon_online'],C.sizeof(View)))
    def party(e):return e.read('SRAM',programs.party['journey'],C.sizeof(Party))
    def keys(e,text):
        for ch in text:
            e.wait(lambda:e.read('SRAM',symbols['bufferedKey'],1)==b'\0',step=1,frames=300)
            e.write('SRAM',symbols['bufferedKeyShifted'],bytes((ord(ch),)))
            e.write('SRAM',symbols['bufferedKey'],bytes((ord(ch),)))
            e.wait(lambda:e.read('SRAM',symbols['bufferedKey'],1)==b'\0',step=1,frames=300);e.run(8)
    with tempfile.TemporaryDirectory(prefix='oregon-net-avr-') as d,contextlib.ExitStack() as stack:
        fixture=LocalNetwork(a.server_root,Path(d)/'network',players=2,baud=9600)
        stack.callback(fixture.stop);fixture.start()
        bus=socket.socket(socket.AF_UNIX);bus.connect(str(Path(fixture.runtime.name)/'room.sock'))
        service=OregonService();errors=[]
        def dispatch():
            try:serve(bus,service)
            except (OSError,EOFError):pass
            except Exception as error:errors.append(repr(error))
        worker=threading.Thread(target=dispatch,daemon=True);worker.start()
        def end_bus():
            bus.shutdown(socket.SHUT_RDWR);bus.close();worker.join(timeout=2)
        stack.callback(end_bus)
        emus=[];expected=[]
        for i,record in enumerate(fixture.identities):
            config='\n'.join(line for line in record['config'].read_text().splitlines()
                             if line.startswith(('Serial','Esp','Baud','Uart','Wifi','Ssl')))+'\n'
            e=stack.enter_context(Emulator(a.emulator,rom,config_text=config));emus.append(e)
            q=sample_party();q.route=7;q.landmark=7;q.next_landmark=9;q.leg_remaining=40-5*i
            q.month=4+5*i;q.names[0].value=('Alice','Bob')[i].encode();expected.append(bytes(q))
            raw=bytes(q);crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
            e.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
            e.wait(lambda:programs.active(e,'journey',consumed=True));e.run(140)
        for attempt in range(45):
            for e in emus:e.run(50)
            states=[view(e) for e in emus]
            if all(v.status==4 and v.peer for v in states):break
            if attempt%5==0:print('Connecting AVR clients:',[(v.status,v.peer) for v in states],flush=True)
        assert not errors,errors
        assert [v.status for v in states]==[4,4],[(v.status,v.peer) for v in states]
        assert [v.name for v in states]==[b'Bob',b'Alice'],[(v.peer,v.name) for v in states]
        assert [party(e) for e in emus]==expected,'online ticks changed gameplay/RNG'
        flash=[];eeprom=[];trail_screens=[]
        for e in emus:
            f=e.read('FLASH',0,65536);flash.append(f);eeprom.append(e.read('EEPROM',0,2048));trail_screens.append(e.read('SPIRAM',0,7680))
            guards={0xf030//2}|{n//2 for n in range(0xf000,65536,2) if f[n:n+2] in (b'\xe8\x95',b'\xf8\x95')}
            for pc in guards:e.command(f'BREAK SET {pc}')
            e.flash_guard_addresses=guards
        alice,bob=emus
        keys(alice,'o3\r');alice.run(30);alice.screenshot(out/'online_alice.png')
        alice.press(8);alice.run(30);bob.run(90)
        assert view(bob).received and view(bob).phrase==0,'greeting was not delivered'
        bob.press(4);bob.press(32);bob.press(32);bob.press(8);bob.run(30)
        bob.screenshot(out/'online_bob.png')
        bob.press(1);bob.run(20);bob.press(1);bob.run(20) # Travelers -> Options -> original trail menu.
        keys(alice,'\x1b');alice.run(20);keys(alice,'\x1b');alice.run(20)
        assert [party(e) for e in emus]==expected,'chat/options changed party state'
        for i,e in enumerate(emus):
            assert e.read('FLASH',0,65536)==flash[i]
            assert e.read('EEPROM',0,2048)==eeprom[i]
        for i,e in enumerate(emus):
            assert e.read('SPIRAM',0,7680)==trail_screens[i],'Back did not restore the original trail menu'
        # Preference changes are the only network EEPROM writes, initiated by UI.
        keys(alice,'o2\r');alice.run(20)
        assert view(alice).status==0
        pref=alice.read('EEPROM',0x6f0,3);assert pref==b'N\0\xff'
        changed=alice.read('EEPROM',0,2048)
        assert changed[:0x6f0]==eeprom[0][:0x6f0] and changed[0x6f3:]==eeprom[0][0x6f3:]
        assert alice.read('FLASH',0,65536)==flash[0]
        with Emulator(a.emulator,rom) as reboot:
            raw=expected[0];crc=binascii.crc_hqx(bytes((0,len(raw)))+raw,65535)
            reboot.write('EEPROM',0x6f0,pref)
            reboot.write('EEPROM',0x700,b'OSH\1'+bytes((0,len(raw)))+struct.pack('<H',crc)+raw)
            reboot.wait(lambda:programs.active(reboot,'journey',consumed=True));reboot.run(140)
            assert view(reboot).status==0 and party(reboot)==raw
        report.update(status='PASS',transport='two actual AVR ROMs with emulated saved ESP TLS + real local Room/Identity',
                      nearby_names=[v.name.decode() for v in states],different_months=True,
                      resident_chat='keyboard + joypad menus; greeting received',
                      unchanged_party_rng=True,flash_writes=0,eeprom_writes_during_chat=0,off_preference_survives_reboot=True,back_restores_original_menu=True,
                      sd_input_files=['OREGON85.UZE'])
        (out/'uzenet_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
