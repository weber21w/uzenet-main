"""One native CUzeboxEX plus the browser adapter, with real local Identity/Room."""
import asyncio,json,os,shutil,sys,time
from pathlib import Path
from websockets.legacy.server import serve
from bridge import Bridge,UzeNetApplication,library
ROOT=Path(__file__).resolve().parents[1]
EMU=Path('/mnt/c/cuzebox-dev-green-led/cuzebox-ex-main')
sys.path.insert(0,str(EMU/'tools'))
from uzenet_local import LocalNetwork
async def main():
    work=ROOT/'build'/('mixed-browser-native-'+time.strftime('%Y%m%d-%H%M%S'))
    network=LocalNetwork(ROOT,work,players=1)
    try:
        network.start()
        app=UzeNetApplication({'UZENET_DB_PATH':str(work/'accounts.db'),'UZENET_DEVICE_PEPPER':'p'*40,
            'UZENET_SESSION_SECRET':'s'*40,'UZENET_SCRYPT_N':'1024','UZENET_CERT_DOWNLOAD_DIR':str(work/'certs'),
            'UZENET_ROM_DIR':str(work/'roms')})
        uid=app.store.register('BrowserTest','long-test-password',None)[0]
        cookie=app._session_cookie(uid)[1].split(';')[0]
        token=app._session({'HTTP_COOKIE':cookie})['csrf']
        record=network.identities[0];folder=record['config'].parent
        rom=folder/'SFA2.uze';shutil.copy2('/mnt/c/uzebox-master/demos/SFA2/default/SFA2.uze',rom)
        network.launch([EMU/'_obj_/speed-hint/cuzebox','--config',record['config'],'--api-port','18842','--headless',rom],
            cwd=folder,name='native',env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'})
        bridge=Bridge(app,library(),'http://localhost:18840',room_port=network.room_port,ca=str(work/'localhost.crt'))
        async with serve(bridge.handle,'0.0.0.0',18841,origins=['http://localhost:18840']):
            (ROOT/'build/browser-fixture.json').write_text(json.dumps({'cookies':[cookie],'tokens':[token],'work':str(work),'native_api':18842}))
            print('Mixed fixture ready; native API 18842; '+str(work),flush=True)
            await asyncio.sleep(900)
    finally:network.stop()
if __name__=='__main__':asyncio.run(main())
