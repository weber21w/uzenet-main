#!/usr/bin/env python3
"""Execute actual C inventory/journal code with power cut at every byte write."""
import ctypes as C
import json
from pathlib import Path
import subprocess
import tempfile
from party_wire import Party,sample_party
ROOT=Path(__file__).resolve().parents[1]
class Exchange(C.LittleEndianStructure):
    _pack_=1
    _fields_=[('id',C.c_uint32),('peer',C.c_uint16),('give',C.c_uint8),('give_count',C.c_uint16),
              ('take',C.c_uint8),('take_count',C.c_uint16),('before_give',C.c_uint16),
              ('before_take',C.c_uint16),('phase',C.c_uint8)]
WRAPPER='''#include <stdint.h>
#include "party_state.h"
uint8_t memory[2048];int cut=-1,writes;
uint8_t ReadEeprom(uint16_t address){return memory[address];}
void WriteEeprom(uint16_t address,uint8_t value){if(cut<0 || writes<cut)memory[address]=value;writes++;}
uint8_t OregonPartyValid(const OregonPartyState *p){return p->version==5 && p->occupation==1;}
'''
def main():
    with tempfile.TemporaryDirectory(prefix='oregon-journal-') as d:
        d=Path(d);(d/'stub.c').write_text(WRAPPER);so=d/'test.so'
        subprocess.run(['cc','-std=c11','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),
            str(d/'stub.c'),str(ROOT/'online/oregon_exchange.c'),str(ROOT/'online/oregon_exchange_journal.c'),'-o',str(so)],check=True)
        lib=C.CDLL(str(so));mem=(C.c_uint8*2048).in_dll(lib,'memory');cut=C.c_int.in_dll(lib,'cut');writes=C.c_int.in_dll(lib,'writes')
        for name in ('Confirm','Load','Save'):getattr(lib,'OregonExchange'+name).argtypes=[C.POINTER(Exchange),C.POINTER(Party)]
        lib.OregonExchangeDecision.argtypes=[C.POINTER(Exchange),C.POINTER(Party),C.c_uint8]
        def initial():
            p=sample_party();p.phase=0;p.occupation=1;p.items[2]=100;p.items[6]=700
            x=Exchange();x.id=12;x.peer=43;x.give=2;x.take=6;x.give_count=20;x.take_count=30
            return x,p
        x,p=initial();before=bytes(p);mem[:]=bytes([255])*2048
        assert lib.OregonExchangeConfirm(C.byref(x),C.byref(p))==1
        assert bytes(p)==before and x.phase==1
        prepared=bytes(mem);writes.value=0
        assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)==1
        count=writes.value;assert p.items[2]==80 and p.items[6]==730 and x.phase==2
        after=bytes(p)
        for _ in range(20):assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)==1 and bytes(p)==after
        for n in range(count+1):
            mem[:]=prepared;cut.value=-1;x=Exchange();p=Party()
            assert lib.OregonExchangeLoad(C.byref(x),C.byref(p))==1
            writes.value=0;cut.value=n
            lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
            # A reboot can choose old pre-state or new post-state, never partial.
            cut.value=-1;x=Exchange();p=Party()
            assert lib.OregonExchangeLoad(C.byref(x),C.byref(p))==1
            assert bytes(p) in (before,after)
            assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)==1
            assert bytes(p)==after
        mem[:]=prepared;x=Exchange();p=Party();lib.OregonExchangeLoad(C.byref(x),C.byref(p))
        assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),0)==0 and bytes(p)==before
        assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),2)==1 and bytes(p)==before
        # Prepare publication is also atomic: a rejected/partial confirmation
        # cannot leave an unrecoverable party or expose modified inventory.
        prepares=0
        for n in range(count+1):
            mem[:]=bytes([255])*2048;cut.value=n;writes.value=0;x,p=initial()
            accepted=lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            assert bytes(p)==before
            cut.value=-1;rx=Exchange();rp=Party()
            loaded=lib.OregonExchangeLoad(C.byref(rx),C.byref(rp))
            assert bool(loaded)==bool(accepted)
            if loaded:assert bytes(rp)==before and rx.phase==1
            prepares+=1
        clears=0
        for extra_prepare in (False,True):
            mem[:]=bytes([255])*2048;cut.value=-1;x,p=initial()
            assert lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            if extra_prepare:assert lib.OregonExchangeSave(C.byref(x),C.byref(p))
            assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
            applied=bytes(mem)
            for n in range(3):
                mem[:]=applied;cut.value=n;writes.value=0;lib.OregonExchangeClear()
                cut.value=-1;rx=Exchange();rp=Party()
                if lib.OregonExchangeLoad(C.byref(rx),C.byref(rp)):
                    assert lib.OregonExchangeDecision(C.byref(rx),C.byref(rp),1)
                    assert bytes(rp)==after
                else:assert n==2
                clears+=1
        for item,total in ((6,2000),(3,3),(0,20),(2,65535)):
            mem[:]=bytes([255])*2048;cut.value=-1;x,p=initial();x.take=item
            if x.give==item:x.give=1;p.items[1]=20
            p.items[item]=total;baseline=bytes(p)
            assert not lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            assert bytes(p)==baseline and bytes(mem)==bytes([255])*2048
        # A cleared CRC-valid post-state is a durable replay barrier. Even a
        # stale OPEN packet followed by an old COMMIT cannot debit a new party.
        mem[:]=bytes([255])*2048;cut.value=-1;x,p=initial()
        assert lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
        assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
        assert lib.OregonExchangeClear()
        completed=bytes(mem);baseline=bytes(p);writes.value=0
        for stale in (12,11,1):
            x.phase=0;x.id=stale
            assert not lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            assert bytes(p)==baseline and bytes(mem)==completed and writes.value==0
        # The replay barrier is read from EEPROM, including when confirming a
        # subsequent legitimate transaction after a cold-started new party.
        x.id=13;x.phase=0
        assert lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
        assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
        assert (p.items[2],p.items[6])==(60,760)
        assert lib.OregonExchangeClear()
        baseline=bytes(p);x.id=12;x.phase=0
        assert not lib.OregonExchangeConfirm(C.byref(x),C.byref(p)) and bytes(p)==baseline
        capacities=0
        for item,start,amount,half,allowed in (
            (6,1970,30,0,True),(6,1971,30,0,False),
            (3,2,1,0,True),(4,2,1,0,True),(5,2,1,0,True),
            (0,19,1,0,True),(0,19,1,1,False),(0,18,1,1,True),
            (2,65515,20,0,True),(2,65516,20,0,False),(1,65515,20,0,True)):
            mem[:]=bytes([255])*2048;cut.value=-1;x,p=initial()
            x.take=item;x.take_count=amount;p.items[item]=start;p.simulation_flags=half
            if x.give==item:x.give=6;p.items[6]=700
            baseline=bytes(p);ok=lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            assert bool(ok)==allowed and bytes(p)==baseline,(item,start,amount,half)
            if allowed:
                assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
                assert p.items[item]==start+amount and (p.simulation_flags&1)==half
            else:assert bytes(mem)==bytes([255])*2048
            capacities+=1
        # The replay comparison uses unsigned 32-bit server IDs, including
        # the sign-bit transition and the final allocatable wire ID.
        mem[:]=bytes([255])*2048;cut.value=-1;x,p=initial()
        for tid in (0x7fffffff,0x80000000,0xffffffff):
            x.id=tid;x.phase=0
            assert lib.OregonExchangeConfirm(C.byref(x),C.byref(p))
            assert lib.OregonExchangeDecision(C.byref(x),C.byref(p),1)
            assert lib.OregonExchangeClear()
        baseline=bytes(p);x.id=0x80000000;x.phase=0
        assert not lib.OregonExchangeConfirm(C.byref(x),C.byref(p)) and bytes(p)==baseline
        report={'status':'PASS','torn_commit_write_boundaries':count+1,'duplicate_commit_receipts':20,'torn_prepare_boundaries':prepares,'torn_clear_boundaries':clears,
                'unsigned_transaction_id_boundaries':4,'capacity_boundary_cases':capacities,'completed_transaction_replays_rejected':4,'subsequent_transaction_allowed':True,'pending_inventory_changes':0,'aborted_inventory_changes':0,
                'scope':'actual portable C inventory and two-slot EEPROM journal; paired AVR integration checked by test_exchange_emulator.py'}
        (ROOT/'tests/results/exchange_journal.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
