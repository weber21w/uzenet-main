"""Real custom Lynx HTML/link/form tests, raw TEXT protocol and network guard."""
from pathlib import Path
import argparse,ctypes as C,json,socket,struct,subprocess,tempfile,threading,time
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
from urllib.parse import urlsplit,parse_qs
from lynx_backend import LynxBackend,decode_frame,HEAD,validate_url
from server import Service,HEADER
from line_desktop import iter_commands,apply_command

def run(binary,output=None):
    requests=[]
    class Handler(BaseHTTPRequestHandler):
        def log_message(self,*a):pass
        def do_GET(self):
            requests.append(self.path);path=urlsplit(self.path).path
            if path=='/second':body='<html><title>Second page</title><body><p>SECOND PAGE OK</p><a href="/">Back home</a></body></html>'
            elif path=='/form':body='<html><title>Form test</title><body><form action="/result"><input name="q" size="8"><input type="submit" value="Send"></form></body></html>'
            elif path=='/result':body='<html><title>Result</title><body>FORM RECEIVED '+parse_qs(urlsplit(self.path).query).get('q',[''])[0]+'</body></html>'
            else:body='<html><title>UNOS WEB PROOF</title><body><p>RAW TEXT FROM LYNX</p><a href="/second">Next page</a><p><a href="/form">Form test</a></p><p>'+('Scrolling content. '*90)+'</p></body></html>'
            data=body.encode();self.send_response(200);self.send_header('Content-Type','text/html; charset=utf-8');self.send_header('Content-Length',str(len(data)));self.end_headers();self.wfile.write(data)
    server=ThreadingHTTPServer(('127.0.0.1',0),Handler)
    thread=threading.Thread(target=server.serve_forever,daemon=True);thread.start()
    url=f'http://127.0.0.1:{server.server_port}'
    try:
      with tempfile.TemporaryDirectory(prefix='lxproof-') as directory:
        root=Path(directory)
        b=LynxBackend(binary,root,url+'/',allow_loopback=True)
        def text():return '\n'.join(bytes(c[0] for c in b.cells()[y*b.width:(y+1)*b.width]).decode() for y in range(b.height))
        def wait(wanted,timeout=20):
            end=time.monotonic()+timeout
            while time.monotonic()<end:
                try:b.tick()
                except RuntimeError:raise AssertionError(b.startup_output.decode('ascii',errors='replace'))
                if wanted in text():return text()
                if b.process.poll() is not None:raise AssertionError(('Lynx exited',b.process.returncode,text()))
                time.sleep(.01)
            raise AssertionError(('Missing '+wanted,text(),requests,b.frames))
        try:
            first=wait('RAW TEXT FROM LYNX');assert b.bad_frames==0
            assert any(color==13 for c,color in b.cells()),'selected link highlight lost'
            b.key(13);second=wait('SECOND PAGE OK');assert '/second' in requests
            b.key(b'\x1b[D');wait('RAW TEXT FROM LYNX')
            b.key(b' ')
            end=time.monotonic()+3
            while time.monotonic()<end and text()==first:b.tick();time.sleep(.01)
            assert text()!=first,'page scrolling failed'
            b.go(url+'/form');wait('Form test')
            b.key(b'UNOS\t\r');result=wait('FORM RECEIVED UNOS')
            assert any('/result?q=UNOS' in p for p in requests)
            b.go(url+'/');wait('RAW TEXT FROM LYNX')
            # A real PTY resize must reflow HTML at each supported extreme.
            for width,height in ((25,10),(18,6),(29,12),(31,15)):
                b.resize(width,height)
                before=b.frames;end=time.monotonic()+10
                while time.monotonic()<end and b.frames==before:b.tick();time.sleep(.01)
                assert b.frames>before and len(b.cells())==width*height,(width,height,b.frames,text())
                assert 'RAW TEXT' in text(),(width,height,text())
            # Complete snapshots also permit recovery after private frame loss.
            before=b.frames;b.key(b'\x0c');time.sleep(.1);b.tick();assert b.frames>=before
            if output:
                output.mkdir(parents=True,exist_ok=True)
                (output/'pages.json').write_text(json.dumps({'first':first,'second':second,'form':result,'frames':b.frames,'bad_frames':b.bad_frames,'requests':requests},indent=2))
            print('PASS: actual custom Lynx HTTP layout, selected link, navigation/back, page scroll, URL entry and form submission -> raw TEXT')
        finally:b.close()
        # Integrate the real browser into a native workspace session. Its page
        # must use only TEXT, preserve edits, and obey the per-service limit.
        service=Service(workspace_root=root/'files',lynx_factory=lambda:LynxBackend(binary,root,url+'/',True),lynx_limit=1)
        hello=HEADER.pack(1,10,1,0)+bytes((31,20,2))+b'LYNX01'
        token=HEADER.unpack_from(service.handle(42,hello))[3]
        native=service.sessions[token].desktop.backend
        native.action('new');native.key(13);native.key(ord('x'));native.refresh()
        old_text=native.text
        native.action('web');native.refresh()
        end=time.monotonic()+10
        while time.monotonic()<end:
            native.tick()
            if 'RAW TEXT FROM LYNX' in ''.join(chr(c) for c,color in native.cells()):break
            time.sleep(.01)
        else:raise AssertionError('Lynx did not reach native workspace')
        d=service.sessions[token].desktop;d.limit=64;image=bytearray(9920);now=d.clock
        for _ in range(1000):
            now+=.01
            for packet in d.chunks(token,now):
                for command in iter_commands(packet[8:]):assert command[0]==4;apply_command(image,command)
            d.ack=d.serial;d.outstanding.clear();d.limit=(d.ack+64)&65535
            if d.valid and not d.pending:break
        assert bytes(image)==d.target and all(d.known)
        # The actual authenticated request negotiates a native window. Keep
        # issued serials intact across reflow and reject bad geometry before
        # changing either the browser size or the graphics prediction.
        seq=1
        for rectangle in ((2,3,27,14),(5,4,22,11),(0,2,31,16)):
            x,y,w,h=rectangle;seq+=1
            body=bytes(8)+struct.pack('<HBB',d.ack,64,0)+bytes((x|(y<<4),(w-20)|((h-10)<<4)))
            request=HEADER.pack(1,12,seq,token)+body
            before=d.serial;reply=service.handle(42,request)
            assert reply[1]==0x83 and reply[8:]==body[12:] and d.serial==before
            assert service.handle(42,request)==reply and d.geometry==rectangle
            end=time.monotonic()+10;frames=native.web.frames
            while time.monotonic()<end and native.web.frames==frames:native.tick();time.sleep(.01)
            assert native.web.frames>frames and (native.web.width,native.web.height)==(w-2,h-4)
            assert 'RAW TEXT' in ''.join(chr(c) for c,color in native.cells())
            for _ in range(1000):
                now+=.01
                for packet in d.chunks(token,now):
                    for command in iter_commands(packet[8:]):assert command[0]==4;apply_command(image,command)
                d.ack=d.serial;d.outstanding.clear();d.limit=(d.ack+64)&65535
                if d.valid and not d.pending:break
            assert bytes(image)==d.target and all(d.known)
        old_geometry=d.geometry
        invalid=HEADER.pack(1,12,seq+1,token)+body[:12]+bytes((0,0))
        assert service.handle(42,invalid)[1]==255 and d.geometry==old_geometry
        # Legacy poll restores the older full-screen browser contract.
        seq+=1
        reply=service.handle(42,HEADER.pack(1,8,seq,token)+bytes(8)+struct.pack('<HBB',d.ack,64,0))
        assert reply[1]==0x83 and len(reply)==8 and d.geometry is None
        end=time.monotonic()+10;frames=native.web.frames
        while time.monotonic()<end and native.web.frames==frames:native.tick();time.sleep(.01)
        assert native.web.frames>frames and (native.web.width,native.web.height)==(31,15)
        print('PASS: real WINDOW_POLL geometry/echo, duplicate safety, unchanged serials, exact TEXT repair and legacy full-screen restore')
        # Native URL editor routes a complete URL to Lynx without shell commands.
        native.key(19);assert native.mode=='url'
        for c in (url+'/second').encode():native.key(c)
        native.key(13);assert native.mode=='web'
        end=time.monotonic()+10
        while time.monotonic()<end:
            native.tick()
            if 'SECOND PAGE OK' in ''.join(chr(c) for c,color in native.cells()):break
            time.sleep(.01)
        else:raise AssertionError('native URL editor did not navigate')
        second_hello=HEADER.pack(1,10,1,0)+bytes((31,20,2))+b'LYNX02'
        token2=HEADER.unpack_from(service.handle(43,second_hello))[3]
        native2=service.sessions[token2].desktop.backend
        native2.input(29*8,12,1,0);assert native2.web is None and 'capacity' in native2.status
        native.key(27);assert native.mode=='edit' and native.text==old_text and native.dirty
        native.action('web');native.web_action('close');assert native.web is None and native.text==old_text
        native2.input(29*8,12,0,0);native2.input(29*8,12,1,0);assert native2.web is not None
        service.close()
        print('PASS: real Lynx -> native workspace -> reliable TEXT stream; URL editor, retained unsaved edit buffer and browser capacity')
        # Build 8's menu starts Lynx directly, sharing the native account
        # workspace/session while preserving exactly-once HELLO retries.
        direct=Service(workspace_root=root/'direct',lynx_factory=lambda:LynxBackend(binary,root,url+'/',True))
        hello=HEADER.pack(1,11,1,0)+bytes((31,20,2))+b'MENU11'
        response=direct.handle(42,hello);session=direct.sessions[HEADER.unpack_from(response)[3]]
        assert response[1]==0x81 and session.desktop.backend.mode=='web'
        web=session.desktop.backend.web
        assert direct.handle(42,hello)==response and session.desktop.backend.web is web
        native_hello=HEADER.pack(1,10,2,session.token)+hello[8:]
        assert direct.handle(42,native_hello)[1]==0x81 and session.desktop.backend.mode=='files'
        assert session.desktop.backend.web is web
        direct.close()
        # The actual linked connect guard blocks loopback unless the trusted
        # fixture-only launch flag is supplied, rather than trusting URL text.
        blocked=LynxBackend(binary,root,url+'/')
        try:
            end=time.monotonic()+3
            count=len(requests)
            while time.monotonic()<end:
                try:blocked.tick()
                except RuntimeError:break
                time.sleep(.01)
            assert len(requests)==count,'production browser fetched private network'
        finally:blocked.close()
        # Execute the same C destination predicate for both IP families.
        source=Path(__file__).with_name('lynx')/'network.c'
        stub=root/'stub.c';stub.write_text('#include <sys/socket.h>\nint __real_connect(int f,const struct sockaddr*a,socklen_t n){return 0;}\n')
        lib=root/'net.so';subprocess.run(['cc','-shared','-fPIC','-O2',str(source),str(stub),'-o',str(lib)],check=True)
        dll=C.CDLL(str(lib));dll.unos_lynx_address_allowed.argtypes=[C.c_void_p,C.c_uint,C.c_int]
        for host in ('0.0.0.0','10.0.0.1','127.0.0.1','100.64.0.1','169.254.169.254','172.16.1.1','192.168.1.1','198.18.1.1','224.0.0.1','255.255.255.255'):
            addr=struct.pack('=H',socket.AF_INET)+struct.pack('!H',80)+socket.inet_pton(socket.AF_INET,host)+bytes(8)
            assert not dll.unos_lynx_address_allowed(addr,len(addr),0),host
        for host in ('::1','::','fc00::1','fe80::1','ff02::1','::ffff:127.0.0.1','2001:db8::1','2002:a00:1::1'):
            addr=struct.pack('=H',socket.AF_INET6)+struct.pack('!H',80)+bytes(4)+socket.inet_pton(socket.AF_INET6,host)+bytes(4)
            assert not dll.unos_lynx_address_allowed(addr,len(addr),0),host
        for host in ('1.1.1.1','8.8.8.8'):
            addr=struct.pack('=H',socket.AF_INET)+struct.pack('!H',443)+socket.inet_pton(socket.AF_INET,host)+bytes(8)
            assert dll.unos_lynx_address_allowed(addr,len(addr),0),host
    finally:server.shutdown();server.server_close();thread.join()
    for url in ('file:///etc/passwd','ftp://example.com','http://user:password@example.com','http://example.com/\nQ','https://','https://example.com:bad'):
        try:validate_url(url)
        except ValueError:pass
        else:raise AssertionError(url)
    for packet in (b'',HEAD.pack(b'ULX1',1,31,15,0,0,0,0),HEAD.pack(b'ULX1',1,31,15,0,0,6,0)+b'\4\0\0\4\1\x1f'):
        try:decode_frame(packet)
        except ValueError:pass
        else:raise AssertionError(packet)
    print('PASS: real private-network blocking, C IPv4/IPv6 predicate, URL policy and malformed draw snapshots')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--binary',type=Path,required=True);p.add_argument('--output',type=Path)
    a=p.parse_args();run(a.binary.resolve(),a.output)
