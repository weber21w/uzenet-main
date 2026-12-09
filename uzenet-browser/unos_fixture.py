"""Loopback-only test website, real authenticated bridge, TLS Room and SymbOS.
All accounts, certificates and application data are disposable test fixtures.
"""
import argparse
import atexit
import asyncio
from http.server import BaseHTTPRequestHandler,ThreadingHTTPServer
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
import threading
import time
from urllib.parse import urlsplit
from websockets.legacy.server import serve
import websockets
from bridge import Bridge,UzeNetApplication,library

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'custom-firmware/tests'))
from test_relay_e2e import cert

def port():
    with socket.socket() as s:s.bind(('127.0.0.1',0));return s.getsockname()[1]

async def main():
    if int(websockets.__version__.split('.')[0])<10:
        raise SystemExit('This Python version requires websockets >=10; use a local test venv (validated with 13.1).')
    ap=argparse.ArgumentParser()
    ap.add_argument('--assets',type=Path,required=True)
    ap.add_argument('--runtime',type=Path,required=True)
    ap.add_argument('--binary',type=Path,required=True)
    ap.add_argument('--ready',type=Path,required=True)
    ap.add_argument('--server',type=Path,default=ROOT/'uzenet-unos/server.py')
    ap.add_argument('--geos128-vice',type=Path)
    ap.add_argument('--geos128-image',type=Path)
    ap.add_argument('--lynx-binary',type=Path)
    ap.add_argument('--radio-test',action='store_true',help='Disposable deterministic native-codec Radio peer')
    args=ap.parse_args()
    processes=[]
    def cleanup():
        for proc in reversed(processes):
            if proc.poll() is None:
                proc.terminate()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
    atexit.register(cleanup)
    with tempfile.TemporaryDirectory(prefix='unos-browser-') as directory:
        root=Path(directory);(root/'vms').mkdir()
        http_port,ws_port,tcp=port(),port(),port()
        origin=f'http://localhost:{http_port}'
        app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),
            'UZENET_DEVICE_PEPPER':'fixture-p'*8,'UZENET_SESSION_SECRET':'fixture-s'*8,'UZENET_SCRYPT_N':'1024',
            'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs'),'UZENET_ROM_DIR':str(root/'roms')})
        uid=app.store.register('UnosFixture','fixture-local-password',None)[0]
        app.store.set_user_permission(uid,uid,'ssh.use',True,None)
        cookie=app._session_cookie(uid)[1].split(';')[0]
        csrf=app._session({'HTTP_COOKIE':cookie})['csrf']
        crt,key=cert(root,'localhost')
        command=['cc','-std=gnu11','-O2','-pthread',f'-DPORT={tcp}',f'-DUDP_PORT={tcp}',
            '-DUZENET_TEST_IDENTITY_UID=42',f'-DUZENET_TEST_IDENTITY_PERMISSIONS={2081 if args.radio_test else 2080}',
            f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"',f'-DROOM_SVC_SOCK_PATH="{root}/room.sock"',
            f'-DROOM_STATUS_PATH="{root}/status.json"',str(ROOT/'uzenet-room/uzenet-room-server.c'),
            str(ROOT/'uzenet-audit/native.c'),'-lssl','-lcrypto','-o',str(root/'room')]
        await asyncio.to_thread(subprocess.run,command,check=True)
        log=(args.ready.parent/'browser-fixture.log').open('w')
        def launch(command):
            proc=subprocess.Popen(list(map(str,command)),stdout=log,stderr=log);processes.append(proc)
        launch([root/'room'])
        while not (root/'room.sock').exists():await asyncio.sleep(.02)
        sidecar=['python3',args.server.resolve(),'--room-socket',root/'room.sock',
            '--symbos-binary',args.binary.resolve(),'--symbos-boot',args.runtime.resolve()/'symbosvm.bin',
            '--symbos-image',args.runtime.resolve()/'symbosvm.img','--symbos-root',root/'vms',
            '--workspace-root',root/'workspaces']
        if args.geos128_vice:
            sidecar+=['--geos128-binary',args.geos128_vice.resolve()/'src/x128','--geos128-data',args.geos128_vice.resolve()/'data',
                '--geos128-image',args.geos128_image.resolve(),'--geos128-root',root/'vms']
        if args.lynx_binary:
            sidecar+=['--lynx-binary',args.lynx_binary.resolve(),'--lynx-home',f'http://127.0.0.1:{http_port}/test/web','--lynx-allow-loopback']
        launch(sidecar)
        if args.radio_test:
            codec=root/'radio-codec.so'
            subprocess.run(['gcc','-shared','-fPIC','-O2',str(ROOT/'uzenet-radio/uzenet-radio-protocol.c'),'-o',str(codec)],check=True)
            launch(['python3',ROOT/'uzenet-browser/unos_radio_fixture.py','--room-socket',root/'room.sock','--codec',codec,'--stats',root/'radio.json'])
        symbols={}
        for line in subprocess.check_output(['avr-nm','-n',str(ROOT/'client-programs/UNOS/default/UNOS.elf')],text=True).splitlines():
            parts=line.split()
            if len(parts)==3 and int(parts[0],16)>=0x800000:symbols[parts[2]]=int(parts[0],16)-0x800000
        class Handler(BaseHTTPRequestHandler):
            def log_message(self,*a):pass
            def do_POST(self):self.do_GET()
            def do_GET(self):
                path=urlsplit(self.path).path;mime='application/json';code=200
                if path=='/api/me':data=json.dumps({'csrf_token':csrf,'user':{'display_name':'UnosFixture'}}).encode()
                elif path=='/api/config':data=b'{"browser_guests":false}'
                elif path=='/api/roms':data=b'{"roms":[]}'
                elif path=='/test/reset':
                    child=processes[-1];child.terminate()
                    try:child.wait(timeout=30)
                    except subprocess.TimeoutExpired:child.kill();child.wait()
                    launch(child.args);data=b'{"ok":true}'
                elif path.startswith('/api/'):data=b'{}'
                elif path=='/test/info':data=json.dumps({'symbols':symbols}).encode()
                elif path=='/test/runtime':data=json.dumps({'guests':len(list((root/'vms').glob('*/frame.bin')))}).encode()
                elif path=='/test/radio':data=(root/'radio.json').read_bytes() if (root/'radio.json').exists() else b'{}'
                elif path in ('/test/web','/test/web-second','/test/web-form','/test/web-result'):
                    mime='text/html'
                    if path=='/test/web-second':data=b'<html><title>Second</title><body>SECOND RAW PAGE<a href="/test/web">Home</a></body></html>'
                    elif path=='/test/web-form':data=b'<html><title>Form</title><body><form action="/test/web-result"><input name="q" size="8"><input type="submit" value="Send"></form></body></html>'
                    elif path=='/test/web-result':data=b'<html><title>Result</title><body>FORM SUBMITTED '+self.path.split('?',1)[-1].encode()+b'</body></html>'
                    else:data=b'<html><title>UNOS web proof</title><body><p>WEB VIA RAW TEXT</p><a href="/test/web-second">Follow this link</a><p><a href="/test/web-form">Form test</a></p></body></html>'
                elif path=='/test/native-files':
                    data=json.dumps({p.name:p.read_text() for p in (root/'workspaces'/'42').glob('*') if p.is_file() and not p.name.startswith('.')}).encode()
                elif path=='/test/guest':
                    files=list((root/'vms').glob('*/frame.bin'));mime='application/octet-stream'
                    if 'profile=geos128' in self.path:files=[p for p in files if p.read_bytes()[:4]==b'UGV1']
                    else:files=[p for p in files if p.read_bytes()[:4]==b'UFR1']
                    data=files[0].read_bytes() if files else b''
                else:
                    name='index.html' if path.endswith('/') else Path(path).name
                    source=args.assets/name
                    if source.is_file() and name in ('index.html','cuzebox.js','cuzebox.wasm','chat.js','uzenet.js','library.js','audio.js'):
                        data=source.read_bytes()
                        mime='application/wasm' if name.endswith('.wasm') else 'text/javascript' if name.endswith('.js') else 'text/html'
                        if name=='uzenet.js':data=data.replace(b'authority + packetPath',f"(location.hostname + ':{ws_port}') + packetPath".encode())
                    else:code=404;data=b'Not found'
                self.send_response(code);self.send_header('Content-Type',mime)
                self.send_header('Cache-Control','no-store');self.send_header('Content-Length',str(len(data)))
                self.send_header('Set-Cookie',cookie+'; Path=/; SameSite=Lax')
                self.end_headers();self.wfile.write(data)
        http=ThreadingHTTPServer(('127.0.0.1',http_port),Handler)
        thread=threading.Thread(target=http.serve_forever,daemon=True);thread.start()
        bridge=Bridge(app,None,origin,room_port=tcp,ca=str(crt))
        try:
            async with serve(bridge.handle,'127.0.0.1',ws_port,origins=[origin],max_size=1024):
                args.ready.write_text(json.dumps({'url':origin+'/try/','pid':os.getpid()}))
                print('READY',origin,flush=True)
                await asyncio.Future()
        finally:
            http.shutdown()
            for proc in reversed(processes):
                proc.terminate()
                try:proc.wait(timeout=5)
                except subprocess.TimeoutExpired:proc.kill();proc.wait()
            log.close()

if __name__=='__main__':
    import signal
    # A normal SIGTERM unwinds the asyncio task and cleans up owned children.
    loop=asyncio.new_event_loop();asyncio.set_event_loop(loop)
    task=loop.create_task(main())
    loop.add_signal_handler(signal.SIGTERM,task.cancel)
    try:loop.run_until_complete(task)
    except asyncio.CancelledError:pass
    finally:loop.close()
