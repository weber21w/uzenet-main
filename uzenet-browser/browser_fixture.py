"""Local-only browser test fixture; fake users/keys, production firmware and Room."""
import asyncio
import json
import os
from pathlib import Path
import socket
import subprocess
import sys
import tempfile
from websockets.legacy.server import serve
from bridge import Bridge, UzeNetApplication, library
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'custom-firmware/tests'))
from test_relay_e2e import cert, run

async def main():
    with tempfile.TemporaryDirectory() as tmp:
        root=Path(tmp)
        app=UzeNetApplication({'UZENET_DB_PATH':str(root/'accounts.db'),
            'UZENET_DEVICE_PEPPER':'p'*40,'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024',
            'UZENET_CERT_DOWNLOAD_DIR':str(root/'certs'),'UZENET_ROM_DIR':str(root/'roms')})
        users=[app.store.register('Browser'+str(i),'long-test-password',None)[0] for i in range(2)]
        cookies=[app._session_cookie(uid)[1].split(';')[0] for uid in users]
        tokens=[app._session({'HTTP_COOKIE':cookie})['csrf'] for cookie in cookies]
        crt,key=cert(root,'localhost')
        with socket.socket() as s: s.bind(('127.0.0.1',0)); port=s.getsockname()[1]
        run('cc','-std=gnu11','-O2','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
            '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
            f'-DCERT_FILE="{crt}"',f'-DKEY_FILE="{key}"','-o',root/'room',
            ROOT/'uzenet-room/uzenet-room-server.c',ROOT/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        server=subprocess.Popen([str(root/'room')],stdout=subprocess.DEVNULL,stderr=subprocess.DEVNULL,
            env={**os.environ,'UZENET_UN_RELAY_IPV4':'127.0.0.1'})
        try:
            bridge=Bridge(app,library(),'http://localhost:18840',room_port=port,ca=str(crt))
            # TLS leaf is localhost while the HTTP test origin includes a port.
            async with serve(bridge.handle,'0.0.0.0',18841,origins=['http://localhost:18840']):
                (ROOT/'build/browser-fixture.json').write_text(json.dumps({'cookies':cookies,'tokens':tokens}))
                print('Browser fixture ready on 18841',flush=True)
                await asyncio.sleep(900)
        finally:
            server.terminate();server.wait(timeout=5)

if __name__=='__main__':asyncio.run(main())

