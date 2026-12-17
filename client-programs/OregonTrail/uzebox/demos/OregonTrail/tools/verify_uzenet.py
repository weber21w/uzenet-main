#!/usr/bin/env python3
"""Exercise the production portable C client and actual Room-side game service."""
import ctypes as C
import importlib.util
import json
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
from party_wire import Party
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'server'))
from oregon_service import OregonService,PRESENCE,TAG,nearby,TTL

class View(C.Structure):
    _fields_=[('peer',C.c_uint16),('name',C.c_char*10),('status',C.c_uint8),
              ('phrase',C.c_uint8),('received',C.c_uint8),('changed',C.c_uint8)]

WRAPPER='''
#include "online/oregon_online.h"
uint8_t rx[4096],tx[4096],port,fault,ready=1;uint16_t rpos,rlen,tlen;
int16_t OregonOnlineRead(void){return rpos==rlen?-1:rx[rpos++];}
uint8_t OregonOnlineWrite(uint8_t b){if(!ready)return 0;tx[tlen++]=b;return 1;}
void OregonOnlinePort(uint8_t b){port=b;rpos=rlen=tlen=0;}
uint8_t OregonOnlineFault(void){uint8_t f=fault;if(f){fault=0;rpos=rlen=0;}return f;}
'''
class Client:
    def __init__(self, path, name):
        self.lib=C.CDLL(str(path));self.view=View.in_dll(self.lib,'oregon_online')
        self.rx=(C.c_uint8*4096).in_dll(self.lib,'rx');self.tx=(C.c_uint8*4096).in_dll(self.lib,'tx')
        self.rlen=C.c_uint16.in_dll(self.lib,'rlen');self.rpos=C.c_uint16.in_dll(self.lib,'rpos')
        self.tlen=C.c_uint16.in_dll(self.lib,'tlen');self.lib.OregonOnlineTick.argtypes=[C.POINTER(Party)]
        self.party=Party();p=self.party;p.version=5;p.phase=0;p.occupation=1;p.alive=31;p.route=7
        p.landmark=7;p.next_landmark=9;p.leg_remaining=40;p.miles=997;p.year=1848;p.month=3;p.day=1
        p.names[0].value=name.encode();self.lib.OregonOnlineInit(1);self.pending=b''
    def tick(self, n=1):
        for _ in range(n):self.lib.OregonOnlineTick(C.byref(self.party))
    def inject(self, packet):
        assert self.rlen.value+len(packet)<4096
        self.rx[self.rlen.value:self.rlen.value+len(packet)]=packet;self.rlen.value+=len(packet);self.tick()
    def sent(self):
        data=bytes(self.tx[:self.tlen.value]);self.tlen.value=0;return data
    def tunnel(self, payload):self.inject(bytes((0xf2,len(payload)))+payload)
    def connect(self):
        self.tick();assert self.sent()==b'7';assert self.view.status==1
        self.inject(b'8');self.tick(13)
        assert self.sent()==b'\x20OREGON85\x26\0\0\x35\x20'
        self.inject(b'!M\x38\x36\x36\xff\xff');self.tick(5)
        assert self.sent()==b'\xf2\x04OT\x01\x00';assert self.view.status==3
        # A different service must not authorize the game to publish its name.
        self.inject(b'\xf1\x04OT\x01\x80');assert self.view.status==3
        self.tunnel(TAG+b'\x80');assert self.view.status==4
    def presence(self, service, uid):
        self.tick(325);self.pending+=self.sent()
        while len(self.pending)>=2 and len(self.pending)>=2+self.pending[1]:
            n=2+self.pending[1];wire,self.pending=self.pending[:n],self.pending[n:]
            assert wire[:2]==b'\xf2\x16',wire
            for target,packet in service.handle(uid,2,wire[2:]):
                assert target==uid;self.tunnel(packet)
        self.pending+=self.sent()

def main():
    checks=[]
    with tempfile.TemporaryDirectory(prefix='oregon-net-') as d:
        d=Path(d);wrapper=d/'wrapper.c';wrapper.write_text(WRAPPER);lib=d/'client.so'
        subprocess.run(['cc','-std=c99','-Wall','-Wextra','-Werror','-shared','-fPIC','-I',str(ROOT),
            str(wrapper),str(ROOT/'online/oregon_online.c'),'-o',str(lib)],check=True)
        a=Client(lib,'Alice');baseline=bytes(a.party)
        # No module: neither identify, data, inventory writes nor waiting loops.
        a.tick(1000);assert a.sent()==b'7'*4;assert a.view.status==1
        assert bytes(a.party)==baseline
        a.lib.OregonOnlineEnable(0);a.tick(1000);assert a.sent()==b'' and a.view.status==0
        checks+=['absent module: bounded probes only','off: no bytes','party and RNG unchanged']
        a.lib.OregonOnlineInit(1);a.connect()
        bpath=d/'second.so';shutil.copyfile(lib,bpath);b=Client(bpath,'Bob');b.connect()
        now=[0.0];service=OregonService(lambda:now[0])
        a.presence(service,42);assert a.view.peer==0
        # Different months/years have no effect; wire intentionally omits them.
        b.party.month=12;b.party.year=1850;b.party.leg_remaining=31
        b.presence(service,43);assert b.view.peer==42 and b.view.name==b'Alice'
        a.presence(service,42);assert a.view.peer==43 and a.view.name==b'Bob'
        checks+=['PONG + identify + game-service handshake required','same branch within ten miles; dates independent']
        a.tick(24);a.sent();assert a.lib.OregonOnlineSay(2)==1;a.tick(9);wire=a.sent();assert wire[:2]==b'\xf2\x07'
        result=service.handle(42,2,wire[2:]);assert result==[(43,TAG+b'\x82\x2a\0\x02')]
        b.tunnel(result[0][1]);assert b.view.received and b.view.phrase==2
        assert not service.handle(42,2,wire[2:]),'chat rate limit'
        b.tunnel(TAG+b'\x82\xff\x00\x03');assert b.view.phrase==2,'foreign sender'
        b.tunnel(TAG+b'\x82\x2a\x00\xff');assert b.view.phrase==2,'invalid phrase'
        checks+=['phrase delivered to authenticated nearby peer','foreign/stale/invalid chat rejected']
        # Opposite fork and one mile beyond the radius cannot meet or chat.
        b.party.route=8;b.presence(service,43);assert b.view.peer==0
        a.presence(service,42);assert a.view.peer==0
        b.party.route=7;b.party.leg_remaining=29;b.presence(service,43);assert b.view.peer==0
        b.party.leg_remaining=30;b.presence(service,43);assert b.view.peer==42
        b.party.phase=1;b.presence(service,43);assert b.view.peer==0
        a.presence(service,42);assert a.view.peer==0
        checks+=['branch, radius and raft exclusion boundaries']
        # Same landmark can be reached through different route choices.
        a.party.leg_remaining=b.party.leg_remaining=0;b.party.phase=0;b.party.route=8
        a.presence(service,42);b.presence(service,43);a.presence(service,42);assert a.view.peer==43
        now[0]+=TTL+1;a.presence(service,42);assert a.view.peer==0 and 43 not in service.players
        assert not service.handle(43,2,TAG+b'\x02\x2a\0\0')
        checks+=['landmark meeting after different approaches','expired presence cannot chat']
        # Oversize/non-game frames cannot smuggle an acknowledgement/encounter.
        a.lib.OregonOnlineInit(1);a.connect()
        a.inject(b'\xf2\x40'+TAG+b'\x81'+bytes(60));a.tick(4);assert a.view.peer==0
        a.tunnel(TAG+b'\x81\xff\xff'+b'Bad\0'+bytes(6));a.tick(4);assert a.view.peer==0
        a.tunnel(TAG+b'\x81\x2a\0'+b'Bad\x1b'+bytes(6));a.tick(4);assert a.view.peer==0
        a.tick(1250);assert a.view.status!=4 and a.view.peer==0
        checks+=['malformed/oversize frames rejected','lost service times out without blocking']
        for uid in (0,65535):assert not service.handle(uid,2,TAG+b'\0')
        assert not service.handle(42,1,TAG+b'\0')
        assert not service.handle(42,2,TAG+b'\x03'+bytes(16)), 'no unimplemented inventory commands'
        checks+=['reserved identities and other tunnels rejected','inventory commands disabled']
    report={'status':'PASS','checks':checks,'implementation':'production C client + Python Room sidecar'}
    out=ROOT/'tests/results/uzenet_native.json';out.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
