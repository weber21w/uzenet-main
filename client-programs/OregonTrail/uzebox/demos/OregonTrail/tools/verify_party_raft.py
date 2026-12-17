#!/usr/bin/env python3
"""Execute party serialization and original FLOAT rule boundaries on the host."""
import binascii
import ctypes
import hashlib
import json
from pathlib import Path
import shutil
import struct
import subprocess
import tempfile
from party_wire import Party, Raft, sample_party

ROOT = Path(__file__).resolve().parents[1]


class Loss(ctypes.Structure):
    _fields_ = [('drowned', ctypes.c_uint8), ('items', ctypes.c_uint16*7), ('destroyed', ctypes.c_uint8)]


def main():
    compiler = shutil.which('cc')
    assert compiler, 'host C compiler required'
    assert ctypes.sizeof(Party) == 165 and Party.money.offset == 66 and Party.health.offset == 88
    with tempfile.TemporaryDirectory(prefix='oregon-party-raft-') as directory:
        work = Path(directory)
        (work/'uzebox.h').write_text('#include <stdint.h>\nvoid WriteEeprom(uint16_t,uint8_t);\nuint8_t ReadEeprom(uint16_t);\n')
        (work/'stub.c').write_text('''
#include <assert.h>
#include <stdint.h>
uint8_t test_eeprom[2048];
void WriteEeprom(uint16_t a,uint8_t b){assert(a<2048);test_eeprom[a]=b;}
uint8_t ReadEeprom(uint16_t a){assert(a<2048);return test_eeprom[a];}
''')
        library = work/'raft.so'
        subprocess.run([compiler,'-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC',
                        '-I',str(work),'-I',str(ROOT),str(ROOT/'party_state.c'),
                        str(ROOT/'stage_handoff.c'),str(ROOT/'raft_game.c'),str(ROOT/'oregon_float.c'),str(ROOT/'oregon_random.c'),str(work/'stub.c'),
                        '-o',str(library)],check=True)
        lib = ctypes.CDLL(str(library))
        lib.OregonPartyValid.argtypes = [ctypes.POINTER(Party)]
        lib.OregonPartySave.argtypes = [ctypes.c_uint8,ctypes.POINTER(Party)]
        lib.OregonPartyLoad.argtypes = [ctypes.c_uint8,ctypes.POINTER(Party)]
        lib.OregonRaftInit.argtypes = [ctypes.POINTER(Raft)]
        lib.OregonRaftTick.argtypes = [ctypes.POINTER(Raft),ctypes.POINTER(Party),ctypes.c_int8]
        lib.OregonRaftApplyLoss.argtypes = [ctypes.POINTER(Party),ctypes.c_uint8,ctypes.POINTER(Loss)]
        lib.OregonArrivalScore.argtypes = [ctypes.POINTER(Party)]; lib.OregonArrivalScore.restype = ctypes.c_uint32
        lib.OregonBarlowToll.argtypes = [ctypes.POINTER(Party)]; lib.OregonBarlowToll.restype = ctypes.c_uint32
        lib.OregonBarlowPay.argtypes = [ctypes.POINTER(Party)]
        eeprom = (ctypes.c_uint8*2048).in_dll(lib,'test_eeprom')
        party = sample_party()
        party.leg_month=4
        party.health_frac=127;party.snow_q8=1234;party.fatigue_q8=205
        party.weather=6;party.temperature=2;party.precip=1;party.weather_ready=1
        party.miles_frac=33;party.leg_frac=128
        party.random_state[:]=bytes.fromhex('806fc5089f');party.random_ready=1
        for phase in range(6):
            party.phase = phase
            assert lib.OregonPartySave(1,ctypes.byref(party)) == 1
            restored = Party()
            assert lib.OregonPartyLoad(1,ctypes.byref(restored)) == 1
            assert bytes(restored) == bytes(party)
            assert lib.OregonPartyLoad(0,ctypes.byref(restored)) == 0
            assert lib.OregonPartySave(0,ctypes.byref(restored)) == 1
            assert lib.OregonPartyLoad(0,ctypes.byref(restored)) == 1
        for field, value in (('version',6),('leg_month',13),('phase',6),('occupation',0),('occupation',4),
                             ('month',0),('day',32),('alive',32),('health',140),('route',19),
                             ('sound',2),('barlow_paid',2),('rng',0),('year',1847),
                             ('random_ready',2),('weather',10),('temperature',6),('precip',2),('weather_ready',2)):
            bad = Party.from_buffer_copy(bytes(party)); setattr(bad,field,value)
            assert lib.OregonPartyValid(ctypes.byref(bad)) == 0, field
        bad=Party.from_buffer_copy(bytes(party));bad.random_state[0]=130
        assert lib.OregonPartyValid(ctypes.byref(bad))==0
        bad=Party.from_buffer_copy(bytes(party));bad.random_state[1]|=128
        assert lib.OregonPartyValid(ctypes.byref(bad))==0
        for month, day in ((2,30),(4,31),(6,31)):
            bad = sample_party(); bad.month=month; bad.day=day
            assert lib.OregonPartyValid(ctypes.byref(bad)) == 0
        bad=sample_party(); bad.names[0].raw=b'ABCDEFGHIJ'
        assert lib.OregonPartyValid(ctypes.byref(bad)) == 0
        # A semantically invalid but CRC-correct wire record must not touch
        # the caller's state. This is distinct from generic CRC rejection.
        bad=sample_party(); bad.version=6
        raw=bytes(bad); crc=binascii.crc_hqx(bytes((1,len(raw)))+raw,0xffff)
        record=b'OSH\x01'+bytes((1,len(raw)))+struct.pack('<H',crc)+raw
        eeprom[0x700:0x700+len(record)]=record
        output=sample_party(); before=bytes(output)
        assert lib.OregonPartyLoad(1,ctypes.byref(output)) == 0 and bytes(output)==before
        lib.OregonHandoffClear(); assert lib.OregonPartyLoad(1,ctypes.byref(output)) == 0
        # Existing version-1 checkpoints retain all prefix fields and acquire
        # zeroed daily carries; unknown versions/lengths remain rejected.
        legacy=bytearray(bytes(sample_party())[:105]);legacy[0]=1
        crc=binascii.crc_hqx(bytes((0,105))+legacy,0xffff)
        record=b'OSH\x01'+bytes((0,105))+struct.pack('<H',crc)+legacy
        eeprom[0x700:0x700+len(record)]=record
        output=sample_party();assert lib.OregonPartyLoad(0,ctypes.byref(output))==1
        expected=bytearray(legacy)+bytearray(60);expected[0]=5;expected[Party.leg_month.offset]=output.month
        assert bytes(output)==bytes(expected)

        legacy2=sample_party();legacy2.snow_q8=640;legacy2.health_frac=55;legacy2.weather=6
        legacy2.temperature=2;legacy2.precip=1;legacy2.weather_ready=1
        payload=bytearray(bytes(legacy2)[:116]);payload[0]=2
        crc=binascii.crc_hqx(bytes((0,116))+payload,0xffff)
        record=b'OSH\x01'+bytes((0,116))+struct.pack('<H',crc)+payload
        eeprom[0x700:0x700+len(record)]=record
        output=sample_party();assert lib.OregonPartyLoad(0,ctypes.byref(output))==1
        expected=bytearray(payload)+bytearray(49);expected[0]=5;expected[Party.leg_month.offset]=output.month
        assert bytes(output)==bytes(expected)

        legacy3=Party.from_buffer_copy(bytes(party));legacy3.leg_month=4
        payload=bytearray(bytes(legacy3)[:122]);payload[0]=3
        crc=binascii.crc_hqx(bytes((0,122))+payload,0xffff)
        record=b'OSH\x01'+bytes((0,122))+struct.pack('<H',crc)+payload
        eeprom[0x700:0x700+len(record)]=record
        output=sample_party();assert lib.OregonPartyLoad(0,ctypes.byref(output))==1
        expected=bytearray(payload)+bytearray(43);expected[0]=5;expected[Party.leg_month.offset]=legacy3.month
        assert bytes(output)==bytes(expected)

        payload=bytearray(bytes(party)[:123]);payload[0]=4
        crc=binascii.crc_hqx(bytes((0,123))+payload,0xffff)
        record=b'OSH\x01'+bytes((0,123))+struct.pack('<H',crc)+payload
        eeprom[0x700:0x700+len(record)]=record
        assert lib.OregonPartyLoad(0,ctypes.byref(output))==1
        expected=bytearray(payload)+bytearray(42);expected[0]=5
        assert bytes(output)==bytes(expected)

        # Logical movement/landing windows are directly from FLOAT 1030–1170.
        for position in range(1,17):
            for direction in (-1,0,1):
                p=sample_party(); r=Raft(); lib.OregonRaftInit(ctypes.byref(r))
                r.position=position; r.direction=direction
                lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
                assert r.position == position+direction
                assert r.collision == int(r.position in (0,17))
                assert r.direction == (-direction if r.collision else direction)
        for tick, expected in ((204,0),(205,1)):
            p=sample_party(); r=Raft(); lib.OregonRaftInit(ctypes.byref(r))
            r.tick=tick; r.position=16; r.direction=1
            lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
            assert r.outcome==expected
        p=sample_party(); r=Raft(); lib.OregonRaftInit(ctypes.byref(r))
        r.tick=225; r.position=8; r.direction=0
        lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
        assert r.outcome==2 and list(p.items)==list(sample_party().items)
        for sign_tick in (60,120,170):
            p=sample_party(); r=Raft(); lib.OregonRaftInit(ctypes.byref(r))
            r.tick=sign_tick-1; r.position=8; r.direction=0
            lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
            assert r.sign_active and (r.sign_x,r.sign_y)==(68,186)
        p=sample_party(); r=Raft(); lib.OregonRaftInit(ctypes.byref(r))
        r.tick=174; r.position=8; r.direction=0
        lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
        assert r.trail_active and (r.trail_x,r.trail_y)==(-2,215)
        for boundary in (97,157):
            r.tick=boundary-1; r.sign_active=1
            lib.OregonRaftTick(ctypes.byref(r),ctypes.byref(p),0)
            assert r.sign_active==0

        # Missed landing affects supplies only; repeated shore/rock losses
        # retain stable member names, leader protection and exact cash/date.
        for kind in range(3):
            for seed in range(1,256):
                p=sample_party(); p.rng=seed; loss=Loss()
                original=bytes(p); items=list(p.items)
                lib.OregonRaftApplyLoss(ctypes.byref(p),kind,ctypes.byref(loss))
                assert all(p.items[i]+loss.items[i]==items[i] for i in range(7))
                assert p.money==9415 and p.month==9 and p.day==17 and p.year==1848
                assert bytes(p.names)==bytes(sample_party().names)
                assert p.health==71
                if kind==2: assert p.alive==31 and not loss.drowned and p.items[0]==8
                elif not loss.destroyed: assert p.alive & 1
                for member in range(5):
                    if loss.drowned & (1<<member): assert p.condition[member]==-2
        for health in (0,34,35,69,70,104,105,139):
            for occupation in (1,2,3):
                p=sample_party(); p.health=health; p.occupation=occupation
                expected=(5*(500-100*(health//35))+50+8*4+12*2+6*2+120//50+730//25+9415//100)*occupation
                assert lib.OregonArrivalScore(ctypes.byref(p))==expected
        p=sample_party(); p.items[:]=[65535]*7
        assert lib.OregonArrivalScore(ctypes.byref(p))>65535
        p=sample_party(); toll=lib.OregonBarlowToll(ctypes.byref(p)); assert toll==180
        for money in (179,180):
            p.money=money; before=bytes(p)
            assert lib.OregonBarlowPay(ctypes.byref(p))==0 and bytes(p)==before
        p.money=181
        assert lib.OregonBarlowPay(ctypes.byref(p))==1 and p.money==1 and p.barlow_paid==1 and p.phase==0

    assets=ROOT/'data/generated/raft'; data=(assets/'RAFT.BIN').read_bytes()
    manifest=json.loads((assets/'manifest.json').read_text())
    assert hashlib.sha256(data).hexdigest()==manifest['sha256']
    for item in manifest['parts']:
        assert hashlib.sha256(data[item['offset']:item['offset']+item['length']]).hexdigest()==item['sha256']
    original=(ROOT/manifest['sprite_source']).read_bytes()
    assert data[manifest['sprite_offset']:]==original
    end=(assets/'END.LIB.basic.txt').read_text(); source=(assets/'FLOAT.basic.txt').read_text()
    assert 'MY > V' in end and 'I(2)' in end and 'RNH,"FLOAT"' in end
    for token in ('TC > 205','TC > 225','TC = 170','HP = 16','DIR =  - 1','RNH,"WIN"'):
        assert token in source, token
    print('Party transfer: PASS (165-byte versioned state, all phases, CRC and semantic validation)')
    print('Raft rules: PASS (steering, 3 signs, landing window, losses, Barlow toll, WIN score)')
    print('Raft assets: PASS (exact disk PCK screens and six raw-row ORSPRITE records)')


if __name__=='__main__': main()
