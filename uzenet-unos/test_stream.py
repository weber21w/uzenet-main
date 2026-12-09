"""Execute the real C parser, SPI queue and line renderer against the sender."""
import ctypes as C
from pathlib import Path
import random,struct,subprocess,tempfile
from server import Service,HEADER
from line_desktop import apply_command,plan,rle_encode
from native_font import GLYPHS

ROOT=Path(__file__).resolve().parents[1]/'client-programs/UNOS'
class Backend:
    def __init__(self):self.pixels=bytes(64000);self.events=[]
    def input(self,*a):self.events.append(a)
    def frame(self):return self.pixels
    def tick(self):pass
    def close(self):pass

def run():
 with tempfile.TemporaryDirectory() as directory:
    tmp=Path(directory)
    (tmp/'avr').mkdir();(tmp/'avr/pgmspace.h').write_text('#define PSTR(s) (s)\n#define pgm_read_byte(p) (*(const unsigned char*)(p))\n')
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
uint8_t ram[0x400000];uint32_t writes,reads,frame_writes;
uint8_t uos_spi_video_request,uos_spi_video_active;
uint8_t UosSpiCanStart(void){return !uos_spi_video_request && !uos_spi_video_active;}
void UosAudioService(void){}
void UosSpiWrite(uint8_t bank,uint16_t addr,const void *p,uint16_t n){uint32_t a=((uint32_t)bank<<16)+addr;assert(a+n<=sizeof(ram));memcpy(ram+a,p,n);++writes;if(a<9920)++frame_writes;}
void UosSpiRead(uint8_t bank,uint16_t addr,void *p,uint16_t n){uint32_t a=((uint32_t)bank<<16)+addr;assert(a+n<=sizeof(ram));memcpy(p,ram+a,n);++reads;}
uint8_t UosUartWrite(uint8_t b){(void)b;return 1;}
void UosCursorHide(void){} void UosCursorShow(void){}
int16_t test_cursor_x=30,test_cursor_y=40;
int16_t UosCursorX(void){return test_cursor_x;} int16_t UosCursorY(void){return test_cursor_y;}
''')
    # Use the actual client font table, independently of the Python sender.
    (tmp/'font.c').write_text('#include <stdint.h>\n#include <string.h>\nstatic const uint8_t font[95][5]={\n#include "'+str(ROOT/'gfx/font5x7.inc')+'"\n};\nvoid UosGfxGlyph(char c,uint8_t *out){memcpy(out,font[(unsigned char)c-32],5);}\n')
    lib=tmp/'stream.so'
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC',
        '-DUOS_GUI=1','-DUZEOS_BPP=2','-I'+str(tmp),'-I'+str(ROOT),
        *[str(ROOT/'remote'/name) for name in ('stream.c','memory.c','protocol.c','desktop.c','radio.c','radio_client_protocol.c')],
        str(tmp/'stub.c'),str(tmp/'font.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib));dll.UosStreamReceive.argtypes=[C.c_void_p,C.c_uint8]
    dll.UosRemoteReceive.restype=C.c_uint8;dll.UosRemoteReceive.argtypes=[C.c_uint8]
    dll.UosStreamReceive.restype=C.c_uint8
    class Protocol(C.Structure):
        _fields_=[('session',C.c_uint32),('sequence',C.c_uint16),
            *[(n,C.c_uint8) for n in ('waiting','request_len','tx_pos','parse_state','parse_len','parse_pos')],
            ('device',C.c_uint8*6),('request',C.c_uint8*24),('reply',C.c_uint8*80)]
    p=Protocol.in_dll(dll,'uos_remote');ram=(C.c_uint8*0x400000).in_dll(dll,'ram')
    received=C.c_uint16.in_dll(dll,'uos_stream_received');applied=C.c_uint16.in_dll(dll,'uos_stream_applied')
    blocked=C.c_uint8.in_dll(dll,'uos_spi_video_active')
    def receive(data):
        result=0
        for b in bytes((0xf9,len(data)))+data:result=dll.UosRemoteReceive(b)
        return result
    for banks in (2,64):
        C.memset(C.addressof(p),0,C.sizeof(p));p.device[:]=b'STRM01';dll.UosDesktopInit()
        assert dll.UosDesktopBackend()==2 and dll.UosDesktopHello()==10
        dll.UosDesktopSelect(0);dll.UosDesktopTakeSwitch()
        assert dll.UosMemoryInit(banks) and dll.UosStreamInit()
        assert C.c_uint8.in_dll(dll,'uos_stream_slots').value==(64 if banks==2 else 128)
        backend=Backend();wide_backend=Backend();wide_backend.pixels=bytes(random.Random(99).choices(range(4),k=128000))
        service=Service(desktop_factory=lambda:backend,geos128_factory=lambda:wide_backend,workspace_root=tmp/'workspaces')
        def request(kind):
            assert dll.UosRemoteRequest(kind,0,banks)
            data=bytes(p.request[2:p.request_len]);reply=service.handle(42,data)
            assert reply and reply[1]!=255,reply
            assert receive(reply)==reply[1]
            return data,reply
        request(7);dll.UosStreamReset();request(8)
        sender=service.sessions[p.session].desktop;sender.clock=0;sender.retry_at=0
        assert service.handle(43,HEADER.pack(1,8,2,p.session)+bytes(12))[8]==2
        now=0
        def deliver(packet):
            kind=receive(packet)
            assert kind==0x86,(kind,packet[:8].hex(),p.session,p.request[3],p.parse_len)
            assert dll.UosStreamReceive(C.create_string_buffer(packet),len(packet))
        def converge():
            nonlocal now
            idle=0
            for step in range(10000):
                now+=.004;packets=sender.chunks(p.session,now)
                for packet in packets:
                    assert len(packet)<=80;deliver(packet)
                    # A replay must not consume a second slot.
                    mark=received.value;deliver(packet);assert received.value==mark
                for _ in range(8):dll.UosStreamService()
                if step%4==0:request(8)
                if not packets and not sender.pending and received.value==applied.value:
                    idle+=1
                    if idle==3:return
                else:idle=0
            raise AssertionError('stream did not converge')
        ram[:9920]=b'\xa5'*9920
        converge();assert bytes(ram[:9920])==bytes(9920)
        backend.pixels=bytes(random.Random(42).choices(range(4),k=64000));converge()
        def expected():
            px,py=sender.pan;sw=sender.source_width;pixels=sender.backend.pixels
            return bytes(pixels[(y+py)*sw+x+px]<<6|pixels[(y+py)*sw+x+px+1]<<4|
                pixels[(y+py)*sw+x+px+2]<<2|pixels[(y+py)*sw+x+px+3] for y in range(160) for x in range(0,248,4))
        assert bytes(ram[:9920])==expected()
        # Rendering pauses while video owns SPI; the advertised window bounds
        # received+in-flight packets even with a full external staging queue.
        backend.pixels=bytes(random.Random(43).choices(range(4),k=64000));blocked.value=1
        for _ in range(3000):
            now+=.004
            for packet in sender.chunks(p.session,now):deliver(packet)
            dll.UosStreamService()
        assert len(sender.outstanding)<=C.c_uint8.in_dll(dll,'uos_stream_slots').value
        blocked.value=0;converge();assert bytes(ram[:9920])==expected()
        # Malformed batches never write any SPI data; gap is rejected.
        for body in (b'\0\xa0\0\1X',b'\0\0\x3d\2XX',b'\1\0\0\2\2\xffX',b'\3\0\0\0\0\0\1',b'\3\0\0\0\0\x3e\xa1'):
            packet=HEADER.pack(1,0x86,(received.value+1)&65535,p.session)+body
            before=C.c_uint32.in_dll(dll,'writes').value
            assert not dll.UosStreamReceive(C.create_string_buffer(packet),len(packet))
            assert C.c_uint32.in_dll(dll,'writes').value==before
        gap=HEADER.pack(1,0x86,(received.value+2)&65535,p.session)+b'\2\0\0\1X'
        assert not dll.UosStreamReceive(C.create_string_buffer(gap),len(gap))
        sender.resync();sender.serial=sender.ack=65530;sender.clock=now
        sender.limit=(65530+C.c_uint8.in_dll(dll,'uos_stream_slots').value)&65535
        received.value=applied.value=65530
        converge();assert received.value<200 and bytes(ram[:9920])==expected()
        # Actual C batches two queued edges, preserving the event's old pan
        # snapshot while advertising the latest viewport. Retries act once.
        class Input(C.Structure):
            _fields_=[('dx',C.c_int16),('dy',C.c_int16),
                *[(n,C.c_uint8) for n in ('buttons','pressed','key','source')],
                ('raw',C.c_uint16),('raw_pressed',C.c_uint16)]
        dll.UosDesktopInput.argtypes=[C.POINTER(Input)]
        dll.UosDesktopInput(C.byref(Input(buttons=1,key=65)))
        dll.UosDesktopPan(0);dll.UosDesktopPan(1)
        dll.UosDesktopInput(C.byref(Input(buttons=0,key=66)))
        n=len(backend.events)
        data,reply=request(8)
        assert len(data)==20 and reply[1]==0x83
        assert backend.events[n:]==[(30,40,1,65),(102,80,0,66)],backend.events[n:]
        assert sender.pan==(72,40)
        assert service.handle(42,data)==reply and len(backend.events)==n+2
        # Invalid packed flags are rejected before input or acknowledgement.
        bad=HEADER.pack(1,8,(p.sequence+1)&65535,p.session)+data[8:]
        bad=bytearray(bad);bad[11]|=8
        assert service.handle(42,bytes(bad))[1]==255 and len(backend.events)==n+2
        converge();assert bytes(ram[:9920])==expected()
        assert all(sender.known)
        # Restore the viewport and prove legacy/stream switching reuses the VM.
        dll.UosDesktopPan(0);dll.UosDesktopPan(1)
        request(8);converge();assert bytes(ram[:9920])==expected()
        # Pan repeatedly while COPY and row repairs remain queued on the client.
        # Captures also change mid-pan; only issued operations become history.
        blocked.value=1
        for i in range(12):
            dll.UosDesktopPan(i%2)
            request(8)
            if i%3==0:backend.pixels=bytes(random.Random(80+i).choices(range(4),k=64000))
            now+=.004
            for packet in sender.chunks(p.session,now):deliver(packet)
        blocked.value=0;converge();assert bytes(ram[:9920])==expected()
        assert all(sender.known)
        # Reconnect clears knowledge even if black bytes equal placeholders.
        request(7);dll.UosStreamReset();sender.clock=now;backend.pixels=bytes(64000)
        converge();assert bytes(ram[:9920])==bytes(9920) and all(sender.known)
        for kind in (5,7):
            request(kind)
            assert service.sessions[p.session].desktop.backend is backend
            assert len(service.sessions)==1
        dll.UosStreamReset();sender=service.sessions[p.session].desktop
        sender.clock=now;request(8);converge()
        # Actual C overlapping COPY, both directions and horizontal overlap.
        image=bytearray(ram[:9920]);seq=received.value
        for command in (bytes((3,0,0,1,3,60,150)),bytes((3,1,3,0,0,60,150)),bytes((3,0,0,2,0,60,1))):
            seq=(seq+1)&65535;packet=HEADER.pack(1,0x86,seq,p.session)+command
            deliver(packet);apply_command(image,command)
            for _ in range(300):dll.UosStreamService()
            assert bytes(ram[:9920])==image
        # C stream sequence wraps independently from the RPC sequence.
        received.value=applied.value=65535
        packet=HEADER.pack(1,0x86,0,p.session)+b'\2\0\0\x3e\x55'
        deliver(packet);dll.UosStreamService();assert applied.value==0 and bytes(ram[:62])==b'\x55'*62
        # Actual client app selection preserves the same stream renderer.
        old_session=p.session
        dll.UosDesktopSelect(1)
        assert dll.UosDesktopBackend()==1 and dll.UosDesktopTakeSwitch()==1
        p.session=0;p.waiting=0;request(9);dll.UosStreamReset()
        sender=service.sessions[p.session].desktop;sender.clock=now
        request(8);converge();assert bytes(ram[:9920])==expected()
        assert not service.sessions[old_session].stream_active and len(service.sessions)==2
        C.c_int16.in_dll(dll,'test_cursor_x').value=239
        for pan in (96,192,288,392):
            dll.UosDesktopPan(0)
            dll.UosDesktopInput(C.byref(Input()))
            request(8);assert sender.pan==(pan,0)
            converge();assert bytes(ram[:9920])==expected()
            assert wide_backend.events[-1][0]==pan+239
        dll.UosDesktopInput(C.byref(Input(raw_pressed=2)))
        request(8);converge();assert sender.pan==(392,40) and bytes(ram[:9920])==expected()
        # Third profile uses the actual C TEXT renderer, not image spans.
        dll.UosDesktopSelect(2)
        assert dll.UosDesktopBackend()==2 and dll.UosDesktopHello()==10
        p.session=0;p.waiting=0;request(10);dll.UosStreamReset()
        sender=service.sessions[p.session].desktop;sender.clock=now
        request(8);converge();assert bytes(ram[:9920])==sender.target
        assert all(sender.known) and len(service.sessions)==3
        # WINDOW_POLL still fits the exact 24-byte UART buffer. A reply for a
        # different geometry must not retire the in-flight request.
        dll.UosDesktopWindow(2,3,27,14)
        assert dll.UosRemoteRequest(12,0,banks)
        assert p.request_len==24 and bytes(p.request[22:24])==bytes((0x32,0x47))
        actual=service.handle(42,bytes(p.request[2:p.request_len]));assert actual[1]==0x83
        echo=actual[:8]
        assert not receive(echo+bytes((0x32,0x46))) and p.waiting
        assert receive(echo+bytes((0x32,0x47)))==0x83 and not p.waiting
        native=sender.backend
        native.action('new');native.key(13);native.refresh();converge()
        for key in b'Hello, UNOS!':native.key(key)
        native.refresh();converge();assert bytes(ram[:9920])==sender.target
        # Start sends save instead of panning, exactly once on an RPC retry.
        dll.UosDesktopKey(19);dll.UosDesktopInput(C.byref(Input()))
        data,reply=request(8)
        assert data[8]==19 and not native.dirty and native.workspace.read(native.name)[0]=='Hello, UNOS!'
        assert service.handle(42,data)==reply
        # Every printable glyph and foreground/background combination goes
        # through the real C renderer. Pausing midway must retain row progress.
        image=bytearray(ram[:9920]);seq=received.value
        for colors in range(16):
            for start in range(32,127,31):
                text=bytes(range(start,min(start+31,127)))
                command=bytes((4,19,0,colors,len(text)))+text
                seq=(seq+1)&65535;packet=HEADER.pack(1,0x86,seq,p.session)+command
                deliver(packet);apply_command(image,command)
                dll.UosStreamService();blocked.value=1;dll.UosStreamService();blocked.value=0
                for _ in range(20):dll.UosStreamService()
                assert bytes(ram[:9920])==image
        for command in (b'\4\24\0\4\1A',b'\4\0\37\4\1A',b'\4\0\0\20\1A',b'\4\0\0\4\0',b'\4\0\0\4\1\x1f',b'\4\0\0\4\2A'):
            packet=HEADER.pack(1,0x86,(seq+1)&65535,p.session)+command
            before=C.c_uint32.in_dll(dll,'writes').value
            assert not dll.UosStreamReceive(C.create_string_buffer(packet),len(packet))
            assert C.c_uint32.in_dll(dll,'writes').value==before
        # Resume the original SymbOS VM, not a second copy or GEOS session.
        dll.UosDesktopSelect(0)
        p.session=0;p.waiting=0;request(7);dll.UosStreamReset()
        assert p.session==old_session and all(not s.stream_active for t,s in service.sessions.items() if t!=old_session)
        sender=service.sessions[p.session].desktop;sender.clock=now;request(8);converge()
        assert sender.backend is backend and bytes(ram[:9920])==expected()
        C.c_int16.in_dll(dll,'test_cursor_x').value=30
        service.close()
        # All opcodes must address the hidden SPI framebuffer while the Start
        # menu owns the visible one, including overlapping COPY and TEXT rows.
        dll.UosStreamReset();dll.UosStreamSetBase(0x4000)
        visible=bytes(ram[:9920]);shadow=bytearray(random.Random(82).randbytes(9920));ram[0x4000:0x4000+9920]=shadow
        for seq,command in enumerate((b'\0\0\0\4abcd',b'\1\1\0\6\2\x85\x55',b'\2\2\0\x3e\xaa',bytes((3,0,2,0,3,62,4)),b'\4\23\33\15\4UNOS'),1):
            packet=HEADER.pack(1,0x86,seq,p.session)+command
            deliver(packet);apply_command(shadow,command)
            for _ in range(40):dll.UosStreamService()
            assert bytes(ram[0x4000:0x4000+9920])==shadow and bytes(ram[:9920])==visible
        dll.UosStreamSetBase(0)
    # Planner discovers an actual byte-aligned overlapping window move.
    old=bytearray(random.Random(91).randbytes(9920));new=bytearray(old)
    apply_command(new,bytes((3,8,16,12,24,30,100)))
    commands=plan(old,bytes(new));assert any(c[0]==3 for c in commands)
    for c in commands:apply_command(old,c)
    assert old==new
 print('PASS: C RAW/RLE/FILL/COPY/TEXT, all ASCII/colors, 128K/4MB credits, pause/replay/bounds/wrap, input retries, three desktop profiles and durable native save')

if __name__=='__main__':run()
