"""Private local browser/Room/Identity/FFmpeg Radio test services."""
import asyncio, sys, shutil
from pathlib import Path
from websockets.legacy.server import serve
from bridge import Bridge, UzeNetApplication, library
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,'/mnt/c/cuzebox-dev-green-led/cuzebox-ex-main/tools')
sys.path.insert(0,str(ROOT/'client-programs/UzenetRadio/tests'))
from uzenet_local import LocalNetwork, run
from radio_service_fixture import start_radio

async def main():
    out=ROOT/'build/radio-browser-test'
    out.mkdir()
    network=LocalNetwork(ROOT,out/'services',1,9600)
    httpd=None
    try:
        network.start()
        httpd=start_radio(network,out,ROOT,run)
        for uid in range(1,11):
            shutil.copyfile(out/'favorites/01001.dat',out/f'favorites/{uid:05d}.dat')
        app=UzeNetApplication({'UZENET_DB_PATH':str(network.work/'accounts.db'),
            'UZENET_DEVICE_PEPPER':'p'*40,'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024',
            'UZENET_CERT_DOWNLOAD_DIR':str(out/'certs'),'UZENET_ROM_DIR':str(out/'roms')})
        app.store.set_browser_guest_settings({'browser_guests':True},1001,'test')
        bridge=Bridge(app,library(),'http://localhost:18840',room_port=network.room_port,
                      ca=str(network.work/'localhost.crt'))
        async with serve(bridge.handle,'0.0.0.0',18841,origins=['http://localhost:18840'],max_size=1024):
            print('Radio browser fixture ready',flush=True)
            await asyncio.sleep(1200)
    finally:
        if httpd: httpd.shutdown()
        network.stop()
if __name__=='__main__': asyncio.run(main())
