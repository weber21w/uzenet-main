"""Run the shipping ROM through a local UART bridge to a Battleships server.
The bridge substitutes Room authentication only; gameplay uses the real adapter.
Windows: python test_battleship_rom.py --emulator C:/path/cuzebox.exe
Start the local Battleships server on port 8089 first.
"""
import os,argparse,json,socket,subprocess,threading,time
from pathlib import Path
from adapter import read_exact
from battleship_adapter import BattleshipAdapter
parser=argparse.ArgumentParser();parser.add_argument('--emulator',required=True);parser.add_argument('--game-port',type=int,default=8089);args=parser.parse_args()
root=Path(__file__).resolve().parents[2];output=root/'build/fujinet/battleship/emulator';output.mkdir(parents=True,exist_ok=True)
listener=socket.socket();listener.bind(('127.0.0.1',0));listener.listen();listener.settimeout(20);port=listener.getsockname()[1]
adapter=BattleshipAdapter(args.game_port);observed=[];failures=[]
def bridge():
    try:
        with listener.accept()[0] as wire:
            wire.settimeout(30)
            while True:
                op=read_exact(wire,1)[0]
                if op==0x37:wire.sendall(b'\x38')
                elif op==0x20:assert read_exact(wire,8)==b'FNBATTLE'
                elif op==0x26:read_exact(wire,2)
                elif op==0x35:read_exact(wire,1);wire.sendall(b'\x36'+bytes(9))
                elif op==0xf8:
                    request=read_exact(wire,read_exact(wire,1)[0]);observed.append(request)
                    for frame in adapter.handle(os.getpid()%65535,request):
                        assert frame[3]==0,(request,frame)
                        wire.sendall(bytes([0xf8,len(frame)])+frame)
                else:raise AssertionError(f'Unexpected UART byte {op:02x}')
    except EOFError:pass
    except Exception as e:failures.append(repr(e))
thread=threading.Thread(target=bridge,daemon=True);thread.start()
with socket.socket() as reserve:reserve.bind(('127.0.0.1',0));apiport=reserve.getsockname()[1]
with (output/'emulator.log').open('w') as log:
    process=subprocess.Popen([args.emulator,'--headless','--paused','--api-port',str(apiport),'--config',str(output/'isolated.cfg')],cwd=output,stdout=log,stderr=log)
    try:
        for i in range(100):
            try:api=socket.create_connection(('127.0.0.1',apiport),timeout=.5);break
            except OSError:time.sleep(.1)
        api.settimeout(10);stream=api.makefile('rwb',buffering=0);stream.readline()
        def command(text):
            stream.write((text+'\n').encode());reply=json.loads(stream.readline());assert reply.get('ok')==1,(text,reply);return reply
        def button(mask):
            command(f'SET_INPUT 0 {mask} 3');time.sleep(.15);command('CLEAR_INPUT 0');time.sleep(.15)
        def wait_command(op,timeout=10):
            until=time.monotonic()+timeout
            while not any(r[3]==op for r in observed):
                assert not failures,failures
                assert time.monotonic()<until,(op,observed)
                time.sleep(.1)
        command('EMU_SET resident_bootloader 0')
        command('LOAD_ROM WAIT '+str(root/'client-programs/fujinet-battleship/default/FNBATTLE.UZE'))
        command('SERIAL_SET ROUTE 0')
        command('SERIAL_SET TCP_HOST 127.0.0.1');command(f'SERIAL_SET TCP_PORT {port}');command('SERIAL_SET TCP_MODE 0');command('SERIAL_SET ROUTE 5')
        command('RESUME');time.sleep(3)
        command('SCREENSHOT '+str(output/'boot.bmp'))
        # Select AI - 1 bot, join and ready.
        button(128);button(128);button(256);wait_command(1);time.sleep(1)
        button(8);wait_command(2);time.sleep(7)
        command('SCREENSHOT '+str(output/'placement.bmp'))
        for i in range(5):
            button(256)
            if i<4:button(32)
        wait_command(3);assert next(r for r in observed if r[3]==3)[5:]==bytes([0,10,20,30,40]);time.sleep(3)
        command('SCREENSHOT '+str(output/'game.bmp'))
        # Allow the bot's first turn if needed, then fire.
        for i in range(12):
            button(256)
            if any(r[3]==4 for r in observed):break
            time.sleep(1)
        wait_command(4);time.sleep(1);button(1);time.sleep(.3)
        command('SCREENSHOT '+str(output/'fleet.bmp'))
        button(4);wait_command(5);time.sleep(1)
        button(256);time.sleep(1)
        assert sum(r[3]==1 for r in observed)>=2
        button(4);time.sleep(1)
        assert not failures,failures
        print('PASS: shipping AVR ROM, UART framing, join/ready, joypad placement, fire, leave/rejoin, screenshots')
        command('QUIT');api.close()
    finally:
        try:process.wait(timeout=3)
        except subprocess.TimeoutExpired:process.terminate();process.wait()
        listener.close();thread.join(timeout=2)
        (output/'requests.json').write_text(json.dumps([list(r) for r in observed],indent=2))
