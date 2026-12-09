"""Server transactions through the actual C parser and tile writer."""
import ctypes as C
from pathlib import Path
import random
import struct
import subprocess
import tempfile
from server import Service, HEADER

CLIENT=Path(__file__).resolve().parents[1]/'client-programs/UNOS'

class Backend:
    def __init__(self):
        self.pixels=bytes(random.Random(21).choices(range(4),k=64000))
        self.events=[]
    def input(self,*args):self.events.append(args)
    def frame(self):return self.pixels
    def tick(self):pass
    def close(self):pass

def run():
    with tempfile.TemporaryDirectory() as directory:
        tmp=Path(directory)
        (tmp/'uzebox.h').write_text('''#define BTN_START 1
#define BTN_SELECT 2
#define BTN_SL 4
#define BTN_SR 8
#define BTN_X 16
#define BTN_Y 32
''')
        (tmp/'stub.c').write_text('''#include <stdint.h>
#include <string.h>
#include <assert.h>
uint8_t ram[65536];
uint8_t keybody[8];
void UosSpiWrite(uint8_t bank,uint16_t addr,const void *src,uint16_t n){assert(!bank && (uint32_t)addr+n<=9920);memcpy(ram+addr,src,n);}
uint8_t UosUartWrite(uint8_t v){(void)v;return 1;}
uint8_t UosRadioActive(void){return 0;}
void UosRadioReceive(const uint8_t*p,uint8_t n){(void)p;(void)n;}
void UosCursorHide(void){}
void UosCursorShow(void){}
void UosStreamPoll(uint8_t *p){memset(p,0,4);}
int16_t UosCursorX(void){return 30;}
int16_t UosCursorY(void){return 40;}
''')
        lib=tmp/'client.so'
        subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
            '-DUOS_GUI=1','-DUZEOS_BPP=2','-I'+str(tmp),str(CLIENT/'remote/protocol.c'),
            str(CLIENT/'remote/desktop.c'),str(tmp/'stub.c'),'-o',str(lib)],check=True)
        dll=C.CDLL(str(lib))
        class Protocol(C.Structure):
            _fields_=[('session',C.c_uint32),('sequence',C.c_uint16),
                *[(x,C.c_uint8) for x in ('waiting','request_len','tx_pos','parse_state','parse_len','parse_pos')],
                ('device',C.c_uint8*6),('request',C.c_uint8*24),('reply',C.c_uint8*80)]
        p=Protocol.in_dll(dll,'uos_remote')
        ram=(C.c_uint8*65536).in_dll(dll,'ram')
        p.device[:]=b'UNTEST'
        backend=Backend();service=Service(desktop_factory=lambda:backend)
        def receive(data):
            result=0
            for b in bytes((0xf9,len(data)))+data:result=dll.UosRemoteReceive(b)
            return result
        def request(kind,body=None,uid=42):
            assert dll.UosRemoteRequest(kind,0,2)
            data=bytes(p.request[2:p.request_len])
            if body is not None:
                data=data[:8]+body
                p.request[10:10+len(body)]=body
            reply=service.handle(uid,data)
            assert reply and len(reply)<=80
            return data,reply
        data,reply=request(5)
        assert receive(reply)==0x81
        assert service.handle(43,HEADER.pack(1,6,2,p.session)+bytes(8))[8]==2
        # Lost response and exact retries do not repeat input or consume tiles.
        body=struct.pack('<BHHBBB',65,30,40,1,0,0)
        data,reply=request(6,body)
        events=len(backend.events)
        assert service.handle(42,data)==reply
        assert len(backend.events)==events
        # Validate the entire batch before any framebuffer write.
        for length in range(8,len(reply)):
            assert receive(reply[:length])==0
            assert not any(ram)
        corrupt=bytearray(reply);corrupt[9:11]=b'\xff\x7f'
        assert not receive(corrupt) and not any(ram)
        assert receive(reply)==0x85
        dll.UosDesktopApply(C.create_string_buffer(reply))
        assert not receive(reply)  # duplicated network response is not reapplied
        for _ in range(300):
            _,reply=request(6,struct.pack('<BHHBBB',0,30,40,0,0,0))
            kind=receive(reply)
            if kind==0x83:break
            assert kind==0x85
            dll.UosDesktopApply(C.create_string_buffer(reply))
        else:raise AssertionError('desktop did not converge')
        def expected(px,py):
            out=bytearray()
            for y in range(py,py+160):
                for x in range(px,px+248,4):
                    a,b,c,d=backend.pixels[y*320+x:y*320+x+4]
                    out.append(a<<6|b<<4|c<<2|d)
            return bytes(out)
        assert bytes(ram[:9920])==expected(0,0)
        # Solid fills plus bottom-right viewport; the decoder must stay bounded.
        backend.pixels=bytes((3,))*64000
        for _ in range(100):
            _,reply=request(6,struct.pack('<BHHBBB',0,247,159,2,9,5))
            kind=receive(reply)
            if kind==0x83:break
            assert kind==0x85;dll.UosDesktopApply(C.create_string_buffer(reply))
        assert bytes(ram[:9920])==b'\xff'*9920
        assert backend.events[-1]==(319,199,2,0)
        # Reconnect invalidates all acknowledged tiles, including unchanged ones.
        _,reply=request(5);assert receive(reply)==0x81
        _,reply=request(6);assert receive(reply)==0x85
        service.close()
    print('PASS: real C parser/writer, raw/fill tiles, all 620 tiles, retries, input exactly once, pan, bounds, resync')

if __name__=='__main__':run()
