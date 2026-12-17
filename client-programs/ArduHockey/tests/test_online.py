#!/usr/bin/env python3
"""Four AVR consoles against a local Room; no public server is contacted."""
from pathlib import Path
import os,re,socket,subprocess,sys,tempfile,time
from emulator_smoke import build,ROOT,WORK
UZENET=Path(os.environ.get('UZENET_ROOT','/home/datastream/dev/uzenet-main'))
sys.path.insert(0,str(UZENET/'custom-firmware/tests'))
from test_relay_e2e import run,cert

def main():
    if "--stress" in sys.argv:os.environ["SOCCER_ONLINE_STRESS"]="1"
    exe=build(online=True)
    output=ROOT/'build/online';output.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='soccer-room-') as directory:
        work=Path(directory);ca,key=cert(work,'localhost');devices=[cert(work,f'console{i}') for i in range(4)]
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        clock_file=work/'video-clock';clock_file.write_bytes(bytes(32))
        room=work/'room'
        run('cc','-std=gnu11','-O2','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
            '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',f'-DCERT_FILE="{ca}"',f'-DKEY_FILE="{key}"',
            '-o',room,UZENET/'uzenet-room/uzenet-room-server.c',UZENET/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        procs=[];logs=[]
        with (output/'room.log').open('w') as roomlog:
            server=subprocess.Popen([str(room)],cwd=work,stdout=roomlog,stderr=roomlog,env=dict(os.environ,UZENET_UN_RELAY_IPV4='127.0.0.1'))
            try:
                time.sleep(.3)
                for i,(crt,private) in enumerate(devices):
                    log=(output/f'console{i}.log').open('w');logs.append(log)
                    procs.append(subprocess.Popen([str(exe),str(ROOT/'build/ArduHockey.hex'),f'console{i}'],cwd=WORK,stdout=log,stderr=subprocess.STDOUT,
                        env=dict(os.environ,SOCCER_CA=str(ca),SOCCER_CERT=str(crt),SOCCER_KEY=str(private),SOCCER_PORT=str(port),SOCCER_CLOCK=str(clock_file),SOCCER_CLOCK_SEAT=str(i))))
                codes=[p.wait(timeout=120) for p in procs]
            finally:
                for p in procs+[server]:
                    if p.poll() is None:p.kill()
                    p.wait()
                for log in logs:log.close()
        hashes=[];seats=[];stats_hashes=[]
        for i in range(4):
            text=(output/f'console{i}.log').read_text();print(text,end='')
            matches=re.findall(r'PASS .*hash=([0-9a-f]+) local=(\d+) bad_r1=0 bad_video=0',text)
            assert len(matches)==1,matches
            assert 'GOAL SKIP confirmed humans=4 mask=f' in text
            assert 'RULES confirmed minor=1 skaters=3/4' in text
            assert 'RULES penalty clock frozen during shared pause' in text
            hashes.append(matches[0][0]);seats.append(int(matches[0][1]))
            stats_hashes.extend(re.findall(r'STATS confirmed view=shown hash=([0-9a-f]+)',text))
        assert not any(codes) and len(set(hashes))==1 and set(seats)=={1,2,4,8},(codes,hashes,seats)
        assert len(stats_hashes)==4 and len(set(stats_hashes))==1,stats_hashes
        print('PASS shared statistics view and matching event/possession counters on four consoles')
        print('PASS four AVR consoles: distinct seats, distinct team selections, identical simulation hashes')
if __name__=='__main__':main()
