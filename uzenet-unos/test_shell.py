"""Actual C local shell, background link and streamed menu save-under."""
import ctypes as C
from pathlib import Path
import random,subprocess,tempfile
from server import Service
from native_font import GLYPHS

ROOT=Path(__file__).resolve().parents[1]/'client-programs/UNOS'

class Input(C.Structure):
    _fields_=[('dx',C.c_int16),('dy',C.c_int16),*[(n,C.c_uint8) for n in ('buttons','pressed','key','source')],('raw',C.c_uint16),('raw_pressed',C.c_uint16)]

class Guest:
    def __init__(self,width):self.pixels=bytes(random.Random(width).choices(range(4),k=width*200));self.events=[]
    def input(self,*args):self.events.append(args)
    def tick(self):pass
    def frame(self):return None if getattr(self,'hold',False) else self.pixels
    def close(self):pass

class Web:
    def __init__(self):self.data=tuple((ord('L'),7) for _ in range(31*15))
    def cells(self):return self.data
    def resize(self,w,h):self.data=tuple((ord('L'),7) for _ in range(w*h))
    def tick(self):return False
    def close(self):pass

def run():
 with tempfile.TemporaryDirectory(prefix='unos-shell-') as directory:
    tmp=Path(directory);(tmp/'avr').mkdir()
    (tmp/'avr/pgmspace.h').write_text('#include <stdint.h>\n#define PROGMEM\n#define PSTR(s) (s)\n#define pgm_read_byte(p) (*(const uint8_t*)(p))\n')
    (tmp/'avr/io.h').write_text('#include <stdint.h>\nextern uint8_t UCSR0B,PORTD,DDRD;\n#define PD3 3\n#define _BV(x) (1u<<(x))\n')
    (tmp/'uzebox.h').write_text('#define BTN_START 1\n#define BTN_SELECT 2\n#define BTN_SL 4\n#define BTN_SR 8\n#define BTN_X 16\n#define BTN_Y 32\n')
    (tmp/'stub.c').write_text('''#include <stdint.h>
#include <assert.h>
#include <string.h>
uint8_t ram[0x400000],UCSR0B,PORTD,DDRD,uos_uart_faults,uos_spi_video_request,uos_spi_video_active;
uint32_t physical_limit,baud;int16_t cursor_x=120,cursor_y=80;
uint8_t output[32768],input[32768];uint16_t out_n,in_n,in_p;
uint8_t UosSpiCanStart(void){return !uos_spi_video_request && !uos_spi_video_active;}
void UosAudioService(void){}
void UosSpiRead(uint8_t b,uint16_t a,void*p,uint16_t n){uint32_t x=((uint32_t)b<<16)+a;assert(x+n<=physical_limit);memcpy(p,ram+x,n);}
void UosSpiWrite(uint8_t b,uint16_t a,const void*p,uint16_t n){uint32_t x=((uint32_t)b<<16)+a;assert(x+n<=physical_limit);memcpy(ram+x,p,n);}
void UosCursorHide(void){}void UosCursorShow(void){}
int16_t UosCursorX(void){return cursor_x;}int16_t UosCursorY(void){return cursor_y;}
void UosTerminalStatus(const char*p){(void)p;}void UosTerminalRow(uint8_t y,const uint8_t*p){(void)y;(void)p;}
void UosTerminalHistory(const uint8_t*p){(void)p;}uint8_t UosTerminalBusy(void){return 0;}
void UosUartInit(uint32_t b){baud=b;uos_uart_faults=0;in_n=in_p=0;}
uint8_t UosUartWrite(uint8_t b){assert(out_n<sizeof(output));output[out_n++]=b;return 1;}
uint8_t UosUartRead(uint8_t*p){if(in_p==in_n){in_n=in_p=0;return 0;}*p=input[in_p++];return 1;}
void inject(const uint8_t*p,uint16_t n){assert(in_n+n<=sizeof(input));memcpy(input+in_n,p,n);in_n+=n;}
static const uint8_t font[95][5]={
'''+'#include "'+str(ROOT/'gfx/font5x7.inc')+'"\n};\nvoid UosGfxGlyph(char c,uint8_t*out){memcpy(out,font[(unsigned char)c-32],5);}\n')
    lib=tmp/'shell.so'
    subprocess.run(['gcc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DUOS_GUI=1','-DUZEOS_BPP=2',
        '-I'+str(tmp),'-I'+str(ROOT),*[str(ROOT/'remote'/n) for n in ('shell.c','desktop.c','stream.c','memory.c','link.c','protocol.c','radio.c','radio_client_protocol.c')],str(tmp/'stub.c'),'-o',str(lib)],check=True)
    dll=C.CDLL(str(lib));dll.UosShellInput.argtypes=[C.POINTER(Input)];dll.UosDesktopInput.argtypes=[C.POINTER(Input)]
    ram=(C.c_uint8*0x400000).in_dll(dll,'ram');out=(C.c_uint8*32768).in_dll(dll,'output');out_n=C.c_uint16.in_dll(dll,'out_n')
    cx=C.c_int16.in_dll(dll,'cursor_x');cy=C.c_int16.in_dll(dll,'cursor_y')
    for banks in (2,64):
        C.c_uint32.in_dll(dll,'physical_limit').value=banks*65536
        assert dll.UosMemoryInit(banks) and dll.UosStreamInit()
        assert dll.UosRadioInit()
        dll.UosDesktopInit();dll.UosLinkInit();dll.UosShellInit()
        guests=[]
        def guest(width):g=Guest(width);g.hold=not guests;guests.append(g);return g
        service=Service(desktop_factory=lambda:guest(320),geos128_factory=lambda:guest(640),workspace_root=tmp/f'files{banks}',lynx_factory=Web)
        connected=False;now=0;requests=[];radio_commands=[]
        def inject(data):dll.inject(data,len(data))
        def transport():
            data=bytes(out[:out_n.value]);out_n.value=0
            if not data or not connected:return
            if data==b'\x37':inject(b'\x38')
            elif data==b'\x20UNOS0001\x26\0\0\x35\0':inject(b'\x36\0'+bytes(8))
            elif data==b'+++':inject(b'\r\nOK\r\n')
            elif data==b'AT+UART_CUR=223722,8,1,0,0\r\n':pass
            elif data==b'AT\r\n':inject(b'OK\r\n')
            elif data==b'AT+CIPSTAMAC?\r\n':inject(b'+CIPSTAMAC:"02:11:22:33:44:55"\r\nOK\r\n')
            elif data==b'AT+CIPSEND\r\n':inject(b'OK\r\n>')
            elif data[0]==0xf1:
                assert data[1]==len(data)-2
                command=data[2:];radio_commands.append(command)
                def radio_reply(p):inject(bytes((0xf1,len(p)))+p)
                if command==b'Hello 5 0FFF':radio_reply(bytes((ord('V'),5,5,80,255,15,1,4)))
                elif command==b'Buttons':
                    for i in range(6):radio_reply(b'Q'+bytes((i,))+f'Preset {i+1}'.encode())
                elif command==b'Stop':radio_reply(b'S\3STOPPED')
                elif command.startswith(b'ButtonPlay ') or command==b'Resume':radio_reply(b'S\0PLAYING')
                elif command==b'Pause':radio_reply(b'S\0PAUSED')
            elif data[0]==0xf9:
                assert data[1]==len(data)-2
                payload=data[2:];requests.append(payload[1]);reply=service.handle(42,payload);assert reply
                inject(bytes((0xf9,len(reply)))+reply)
                for s in service.sessions.values():
                    if s.desktop.clock>now:s.desktop.clock=now;s.desktop.retry_at=now+.75
            else:raise AssertionError(('ESP data',data))
        def foreground():
            dll.UosLinkPump();transport()
            if dll.UosLinkOnline() and not dll.UosShellBusy():dll.UosStreamService()
            dll.UosShellService()
        def frame(p=None):
            nonlocal now
            now+=1/60
            p=p or Input()
            if not dll.UosShellInput(C.byref(p)):dll.UosDesktopInput(C.byref(p))
            dll.UosLinkService(0);dll.UosShellNetwork(dll.UosLinkStatus());transport()
            for s in service.sessions.values():
                if getattr(s,'stream_active',True):
                    for packet in s.desktop.chunks(s.token,now):inject(bytes((0xf9,len(packet)))+packet)
            for _ in range(64):foreground()
        def settle():
            for _ in range(8):frame()
            for _ in range(80):
                if not dll.UosShellBusy():break
                frame()
            assert not dll.UosShellBusy()
        def move(x,y):cx.value=x;cy.value=y;frame();settle()
        def click(x,y):
            move(x,y);frame(Input(buttons=1,pressed=1));settle();frame();settle()
        def start():settle();frame(Input(raw=1,raw_pressed=1));settle()
        def read_text(x,y,count,color=0):
            result=''
            for i in range(count):
                cols=[]
                for gx in range(5):
                    bits=0
                    for gy in range(7):
                        px=x+i*6+gx;pos=(y+gy)*62+(px>>2);value=(ram[pos]>>((3-(px&3))*2))&3
                        if value==color:bits|=1<<gy
                    cols.append(bits)
                result+=chr(GLYPHS.index(tuple(cols))+32) if tuple(cols) in GLYPHS else '?'
            return result
        for _ in range(2000):frame()
        assert not service.sessions and not guests and not requests
        assert read_text(8,3,4)=='UNOS'
        start();move(50,78)
        assert read_text(116,74,4)=='GEOS' and read_text(116,86,6)=='SymbOS' and read_text(116,98,4)=='Lynx'
        start();assert read_text(8,3,4)=='UNOS'
        connected=True
        for _ in range(1000):
            frame()
            if dll.UosLinkStatus()==1:break
        else:raise AssertionError('background connection never became ready')
        assert not service.sessions and not guests and not requests and not dll.UosLinkOnline()
        assert read_text(8,3,4)=='UNOS'
        def choose(index):start();move(50,78);click(145,78+index*12)
        def converge():
            for _ in range(1200):
                frame()
                active=next((s for s in service.sessions.values() if getattr(s,'stream_active',False)),None)
                if active and active.desktop.valid and not dll.UosShellBusy():
                    rect=getattr(active.desktop,'geometry',None)
                    if rect:
                        x,y,w,h=rect
                        if all(bytes(ram[r*62+(x+1)*2:r*62+(x+w-1)*2])==active.desktop.target[r*62+(x+1)*2:r*62+(x+w-1)*2] for r in range((y+1)*8,(y+h-1)*8)):return active
                    elif bytes(ram[:9920])==active.desktop.target:return active
            raise AssertionError(('remote viewport failed to converge',dll.UosShellWantsRemote(),dll.UosShellBusy(),dll.UosLinkStatus(),dll.UosLinkOnline(),requests[-10:],[(s.profile,s.desktop.serial,s.desktop.ack,len(s.desktop.pending),len(s.desktop.outstanding),sum(a!=b for a,b in zip(ram[:9920],s.desktop.target or b''))) for s in service.sessions.values()],C.c_uint16.in_dll(dll,'uos_stream_received').value,C.c_uint16.in_dll(dll,'uos_stream_applied').value))
        choose(0)
        # The first picture can arrive while Start is open during a slow boot.
        start();move(50,78);guests[0].hold=False
        for _ in range(160):frame()
        start();session=converge();assert session.profile=='geos128' and requests[0]==9
        original=bytes(ram[:9920]);start();move(50,78)
        session.desktop.backend.pixels=bytes(random.Random(44).choices(range(4),k=128000))
        for _ in range(160):frame()
        assert bytes(ram[:9920])!=session.desktop.target
        start();assert converge() is session and bytes(ram[:9920])!=original
        # Return home without resetting ESP or starting another VM.
        start();click(50,54);assert not dll.UosShellWantsRemote() and read_text(8,3,4)=='UNOS'
        choose(1);session2=converge();assert session2.profile=='symbos' and len(guests)==2
        start();click(50,54)
        choose(2);native=converge();assert native.profile=='native' and native.desktop.backend.mode=='web' and 11 in requests
        assert native.desktop.geometry==(2,3,27,14) and 12 in requests and read_text(8,3,4)=='UNOS'
        def drag_to(x,y,nx,ny):
            def held():
                for _ in range(8):frame(Input(buttons=1))
                while dll.UosShellBusy():frame(Input(buttons=1))
            move(x,y);frame(Input(buttons=1,pressed=1));held()
            cx.value=nx;cy.value=ny;frame(Input(buttons=1));held();frame();settle()
        # Resize while ordered draw operations are still in flight, then move.
        drag_to(222,132,182,108);converge();assert native.desktop.geometry==(2,3,22,11)
        drag_to(50,27,74,35);converge();assert native.desktop.geometry==(5,4,22,11)
        # Maximize/restore, local Start overlay, and close keep the native bar.
        click(199,35);converge();assert native.desktop.geometry==(0,2,31,16)
        click(225,19);converge();assert native.desktop.geometry==(5,4,22,11)
        start();move(50,78)
        native.desktop.backend.web.data=tuple((ord('R'),7) for _ in native.desktop.backend.web.data)
        native.desktop.backend.refresh()
        for _ in range(80):frame()
        start();converge();assert read_text(8,3,4)=='UNOS'
        click(211,35);assert not dll.UosShellWantsRemote() and read_text(8,3,4)=='UNOS'
        assert len(guests)==2 and len(service.sessions)==3
        choose(3);assert not dll.UosShellWantsRemote() and read_text(23,26,12,1)=='UzeNet Radio'
        click(50,68)
        for _ in range(40):frame()
        assert b'ButtonPlay 1' in radio_commands and dll.UosRadioActive()
        start();click(50,54);choose(2);converge()
        assert native.desktop.audio_active and dll.UosRadioActive()
        start();click(50,54);choose(3);click(110,114)
        for _ in range(40):frame()
        assert not dll.UosRadioActive();quiet=len(radio_commands)
        for _ in range(200):frame()
        assert len(radio_commands)==quiet
        # Explicit application failure returns to a usable local desktop.
        start();click(50,54);service.close();service=Service(workspace_root=tmp/f'errors{banks}')
        choose(0)
        for _ in range(30):frame()
        assert not dll.UosShellWantsRemote() and read_text(8,3,4)=='UNOS' and dll.UosLinkStatus()==1
        service.close()
        print(f'PASS: {banks*64} KiB real C shell: offline desktop/menu, late background connect without VM, GEOS/SymbOS/Lynx menu launch, live save-under repair, home and unavailable-app recovery')

if __name__=='__main__':run()
