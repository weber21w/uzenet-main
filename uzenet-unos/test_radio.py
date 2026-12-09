"""Real UNOS C Radio: UART multiplexing, PCM correctness, RAM bounds and idle."""
import ctypes as C
from collections import deque
from pathlib import Path
import random,struct,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[1];CLIENT=ROOT/'client-programs/UNOS'

def run():
 with tempfile.TemporaryDirectory(prefix='unos-radio-') as directory:
    tmp=Path(directory);(tmp/'avr').mkdir()
    (tmp/'avr/pgmspace.h').write_text('#define PSTR(s) (s)\n#define pgm_read_byte(p) (*(const unsigned char*)(p))\n')
    (tmp/'uzebox.h').write_text('\n'.join('#define BTN_'+name+' '+str(1<<i) for i,name in enumerate(('START','SELECT','SL','SR','X','Y'))))
    (tmp/'stub.c').write_text('''#include <stdint.h>
#include <string.h>
#include <assert.h>
uint8_t ram[0x400000],uos_spi_video_request,uos_spi_video_active,wire[4096];
uint32_t physical_limit;uint16_t wire_n,quota;
uint8_t UosSpiCanStart(void){return 1;}
void UosAudioService(void){}
void UosSpiRead(uint8_t b,uint16_t a,void*p,uint16_t n){uint32_t at=((uint32_t)b<<16)+a;assert(at+n<=physical_limit);memcpy(p,ram+at,n);}
void UosSpiWrite(uint8_t b,uint16_t a,const void*p,uint16_t n){uint32_t at=((uint32_t)b<<16)+a;assert(at+n<=physical_limit);memcpy(ram+at,p,n);}
uint8_t UosUartWrite(uint8_t b){if(!quota)return 0;--quota;assert(wire_n<sizeof wire);wire[wire_n++]=b;return 1;}
void UosCursorHide(void){}void UosCursorShow(void){}
int16_t UosCursorX(void){return 120;}int16_t UosCursorY(void){return 80;}
void UosGfxGlyph(char c,uint8_t*p){(void)c;memset(p,0,5);}
''')
    lib=tmp/'radio.so'
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DUOS_GUI=1','-DUZEOS_BPP=2',
        '-I'+str(tmp),'-I'+str(CLIENT),*[str(CLIENT/'remote'/p) for p in ('radio.c','radio_client_protocol.c','memory.c','protocol.c','desktop.c','stream.c')],
        str(ROOT/'uzenet-radio/uzenet-radio-protocol.c'),str(tmp/'stub.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib));dll.UosRemoteReceive.argtypes=[C.c_uint8];dll.UosRemoteReceive.restype=C.c_uint8
    dll.UosStreamReceive.argtypes=[C.c_void_p,C.c_uint8];dll.UosStreamReceive.restype=C.c_uint8
    dll.UosRadioRender.argtypes=[C.c_void_p,C.c_uint16]
    dll.uzenet_radio_adpcm_encode_packet.restype=C.c_size_t
    dll.uzenet_radio_adpcm_decode_packet.restype=C.c_size_t
    class Protocol(C.Structure):
        _fields_=[('session',C.c_uint32),('sequence',C.c_uint16),*[(n,C.c_uint8) for n in ('waiting','request_len','tx_pos','parse_state','parse_len','parse_pos')],('device',C.c_uint8*6),('request',C.c_uint8*24),('reply',C.c_uint8*80)]
    proto=Protocol.in_dll(dll,'uos_remote');quota=C.c_uint16.in_dll(dll,'quota');wire_n=C.c_uint16.in_dll(dll,'wire_n');wire=(C.c_uint8*4096).in_dll(dll,'wire')
    level=C.c_uint32.in_dll(dll,'uos_radio_buffered');capacity=C.c_uint32.in_dll(dll,'uos_radio_capacity');received=C.c_uint32.in_dll(dll,'uos_radio_received')
    drops=C.c_uint16.in_dll(dll,'uos_radio_drops');underruns=C.c_uint16.in_dll(dll,'uos_radio_underruns')
    ram=(C.c_uint8*0x400000).in_dll(dll,'ram');pcm=(C.c_uint8*262)()
    def deliver(payload,tid=1):
        for byte in bytes((0xf0|tid,len(payload)))+payload:dll.UosRemoteReceive(byte)
    for banks in (2,64):
        C.c_uint32.in_dll(dll,'physical_limit').value=banks*65536
        C.memset(C.addressof(proto),0,C.sizeof(proto));wire_n.value=0
        assert dll.UosMemoryInit(banks) and dll.UosStreamInit() and dll.UosRadioInit()
        assert capacity.value==(16384 if banks==2 else 1048576)
        pending=bytearray();commands=[];feedback=[]
        def tick(answer=True):
            quota.value=7;dll.UosRadioService(1)
            pending.extend(wire[:wire_n.value]);wire_n.value=0
            while len(pending)>=2 and len(pending)>=pending[1]+2:
                assert pending[0]==0xf1
                n=pending[1];command=bytes(pending[2:2+n]);del pending[:2+n];commands.append(command)
                if command[:1]==b'B' and len(command)==16:feedback.append(command)
                if not answer:continue
                if command==b'Hello 5 0FFF':deliver(bytes((ord('V'),5,5,80,255,15,1,4)))
                elif command==b'Stop':deliver(b'S\3STOPPED')
                elif command.startswith(b'ButtonPlay ') or command==b'Resume':deliver(b'S\0PLAYING 2-BIT')
                elif command==b'Pause':deliver(b'S\0PAUSED')
        # Opening and the idle desktop never start a source or send audio.
        for _ in range(300):tick()
        assert not commands
        dll.UosRadioOpen()
        for _ in range(100):tick()
        assert commands==[b'Hello 5 0FFF',b'Buttons',b'Settings',b'SetFrameSamples 240',b'G\0']
        for _ in range(300):tick()
        assert len(commands)==5
        dll.UosRadioPreset(2)
        for _ in range(100):tick()
        assert b'ButtonPlay 2' in commands and dll.UosRadioActive()
        # Graphics retain their independent serial while the shared TX buffer
        # holds a tunnel-1 control frame, including header-shaped audio bytes.
        proto.session=123
        fill=struct.pack('<BBHI',1,0x86,1,123)+bytes((2,0,0,62,0x55))
        result=0
        for byte in bytes((0xf9,len(fill)))+fill:result=dll.UosRemoteReceive(byte)
        assert result==0x86,('GUI result',result,proto.session,proto.parse_len,bytes(proto.reply[:13]))
        assert dll.UosStreamReceive(C.create_string_buffer(fill),len(fill)),('stream',C.c_uint8.in_dll(dll,'uos_stream_error').value)
        dll.UosStreamService();assert bytes(ram[:62])==bytes([0x55])*62
        expected=deque();state=(C.c_uint8*2)(128,2);randomizer=random.Random(101+banks)
        def packet(bits,count=None):
            n=count or min(240,600//bits);source=(C.c_uint8*n)(*randomizer.choices(range(256),k=n));out=(C.c_uint8*80)()
            size=dll.uzenet_radio_adpcm_encode_packet(state,bits,source,n,out,80);assert size
            decoded=(C.c_uint8*240)();end=(C.c_uint8*2)();depth=C.c_uint8()
            assert dll.uzenet_radio_adpcm_decode_packet(out,size,decoded,240,end,C.byref(depth))==n
            return bytes(out[:size]),bytes(decoded[:n])
        received.value=0xfffffff0
        for i in range(5500 if banks==64 else 800):
            p,samples=packet(1+i%4)
            if level.value+len(samples)<=capacity.value:
                before=received.value;deliver(p);assert received.value==(before+len(samples))&0xffffffff;expected.extend(samples)
            if level.value>=4096:
                dll.UosRadioRender(pcm,262);assert bytes(pcm)==bytes(expected.popleft() for _ in range(262))
        assert underruns.value==0 and drops.value==0
        for _ in range(31):tick()
        assert int.from_bytes(feedback[-1][12:16],'little')==received.value
        while level.value:
            n=min(262,level.value);reference=bytes(expected.popleft() for _ in range(n))+bytes([128])*(262-n)
            dll.UosRadioRender(pcm,262);assert bytes(pcm)==reference
        assert underruns.value==1 and not expected
        dll.UosRadioRender(pcm,262);assert bytes(pcm)==bytes([128])*262 and underruns.value==1
        # Invalid packets are rejected without touching the decoded ring.
        for malformed in (b'A\0\2\x80\2',b'A\1\0\x80\2\0',b'A\1\2\x80\1\0',b'A\1\2\x80\2',b'A\1\2\x80\2\0X'):
            old=level.value;deliver(malformed);assert level.value==old
        assert drops.value==5
        # Pause/stop flush and locally center the PWM banks. No B report or
        # stream-shaped payload keeps flowing while idle, even after minutes.
        dll.UosRadioPause()
        for _ in range(100):tick()
        assert dll.UosRadioPaused() and not level.value
        dll.UosRadioRender(pcm,262);assert bytes(pcm)==bytes([128])*262
        quiet=len(commands)
        for _ in range(4000):tick()
        assert len(commands)==quiet
        dll.UosRadioPause()
        for _ in range(100):tick()
        assert commands[-1][:1]==b'B' or b'Resume' in commands
        # Deliberate network loss also silences old audio immediately.
        dll.UosRadioService(0);dll.UosRadioRender(pcm,262);assert not level.value and bytes(pcm)==bytes([128])*262
        dll.UosRadioStop()
        for _ in range(100):tick()
        quiet=len(commands)
        for _ in range(4000):tick()
        assert len(commands)==quiet and not dll.UosRadioActive()
        assert all(len(b)==16 and int.from_bytes(b[4:7],'little')==capacity.value for b in feedback)
        assert not any(c[:1]==b'A' for c in commands)
        dll.UosRadioService(0);quiet=len(commands)
        for _ in range(500):tick(answer=False)
        assert commands[quiet:]==[b'Hello 5 0FFF']
        quiet=len(commands)
        for _ in range(500):tick(answer=False)
        assert len(commands)==quiet
        dll.UosRadioOpen()
        for _ in range(100):tick()
        assert commands[quiet]==b'Hello 5 0FFF' and not dll.UosRadioActive()
        print(f'PASS: {banks*64} KiB real native Radio: bounded fragmented UART TX, GUI/audio multiplexing, exact 1..4-bit PCM/ring wrap, credit reports, pause/stop/disconnect silence and zero idle audio/telemetry')

if __name__=='__main__':run()
