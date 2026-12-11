"""Public smoke test: ordinary guest Room/TLS player, direct HTTP player and bots."""
import asyncio,hashlib,json,sys,time
from pathlib import Path
from urllib.request import urlopen
import websockets
sys.path.insert(0,'/opt/uzenet/chinese-checkers')
from checkers_engine import legal_paths,PLAYING,WAIT,CONFIG,FILL_START,MOVE,LEAVE
BASE='https://uzenet.us';PREFIX='/chinese-checkers'
def get(path):
    with urlopen(BASE+path,timeout=15) as r:assert r.status==200;return r.read()
async def run():
    catalog=json.loads(get('/api/roms'))['roms'];entry=next(r for r in catalog if r['room_rom_id']=='FNCHNCK1')
    rom=get('/api/roms/%s/download'%entry['id']);assert hashlib.sha256(rom).hexdigest()==entry['sha256'];assert entry['build']==3
    assert rom.count(b'UZROMID1FNCHNCK1\x03\x00\x00\x00')==1
    assert get(PREFIX+'/health').startswith(b'Chinese Checkers protocol 13')
    assert b'FNCHNCK1' in get('/try/uzenet.js');assert b'chinese-checkers-build2' in get('/try/index.html')
    source=get('/try/chinese-checkers-source-build3.tar.gz');assert hashlib.sha256(source).hexdigest()==hashlib.sha256((Path(__file__).parent/'chinese-checkers-source-build3.tar.gz').read_bytes()).hexdigest()
    token=get(PREFIX+'/session').decode();assert len(token)==32
    seq=[0,0];revision=[0,0];joined=[False,False];table=7;cleanup=[]
    async with websockets.connect('wss://uzenet.us/browser/ws',origin=BASE,open_timeout=20) as ws:
        await ws.send(json.dumps(dict(guest=True,protocol='fujinet-v1')))
        ready=json.loads(await asyncio.wait_for(ws.recv(),25));assert ready.get('status')=='connected',ready
        pending=bytearray()
        async def read(n):
            while len(pending)<n:
                value=await asyncio.wait_for(ws.recv(),15);assert isinstance(value,bytes),'Unexpected control response';pending.extend(value)
            value=bytes(pending[:n]);del pending[:n];return value
        async def tag():
            while True:
                value=(await read(1))[0]
                if value not in (254,255):return value
        await ws.send(b'\x37');assert await tag()==0x38
        await ws.send(b'\x20FNCHNCK1\x26\x00\x00\x35\x00');assert await tag()==0x36;await read(9)
        async def call(player,op=1,args=()):
            await asyncio.sleep(.3);seq[player]=(seq[player]+1)%256;rev=revision[player]
            request=bytes([13,seq[player],0,op,table,rev&255,rev>>8,len(args),*args])+bytes(122-len(args))
            if player==0:reply=await asyncio.to_thread(get,PREFIX+'/request?session='+token+'&data='+request.hex())
            else:
                await ws.send(bytes([248,130])+request);assert await tag()==248;reply=await read((await read(1))[0])
            assert reply[:4]==bytes([13,seq[player],0,0]),list(reply[:8]);assert reply[4:8]==bytes([0,0,len(reply)-8,0])
            state=reply[8:]
            if state:assert len(state)==144;revision[player]=int.from_bytes(state[7:9],'little')
            return state
        async def wait_turn(player,color):
            for _ in range(30):
                state=await call(player)
                if state[0]==PLAYING and state[2]==color:return state
            raise AssertionError('Bot turn did not finish')
        def same(a,b):assert a[:1]+a[2:]==b[:1]+b[2:],'Shared states differ'
        try:
            host=await call(0);joined[0]=True;assert host[0]==WAIT and host[9]==1,'Smoke table already occupied'
            host=await call(0,CONFIG,(2,2,0));assert host[135:139]==bytes([2,2,0,1])
            friend=await call(1);joined[1]=True;assert friend[1]==3 and friend[9]==5
            host=await call(0);host=await call(0,FILL_START);assert host[0]==PLAYING and host[135]==58
            friend=await call(1);same(host,friend)
            path=next(legal_paths(list(host[12:133]),1));host=await call(0,MOVE,path)
            friend=await wait_turn(1,3);assert int.from_bytes(friend[133:135],'little')==2
            host=await call(0);same(host,friend)
            path=next(legal_paths(list(friend[12:133]),3));friend=await call(1,MOVE,path)
            host=await wait_turn(0,1);assert int.from_bytes(host[133:135],'little')==6
            friend=await call(1);same(host,friend)
        finally:
            for player in (1,0):
                if joined[player]:
                    try:await call(player,LEAVE)
                    except Exception as error:cleanup.append(type(error).__name__)
        assert not cleanup,cleanup
    receipt=dict(catalog_id=entry['id'],build=3,sha256=entry['sha256'],download_verified=True,source_sha256=hashlib.sha256(source).hexdigest(),
                 direct_https=True,normal_guest_room_tls=True,host_setup=True,reserved_bot_seat=True,two_humans_four_bots=True,four_bot_turns=True,shared_board=True,left=True)
    (Path(__file__).parent/'public-verification.json').write_text(json.dumps(receipt,indent=2)+'\n');print(json.dumps(receipt),flush=True)
if __name__=='__main__':asyncio.run(run())
