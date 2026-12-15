#!/usr/bin/env python3
"""Four actual AVR cores: abrupt loss, AI takeover, host leave and seat reclaims."""
import argparse
import json
import os
from pathlib import Path
import re
import socket
import subprocess
import sys
import tempfile
import time
from emulator_smoke import build, ROOT


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--emulator-root',type=Path,required=True)
    parser.add_argument('--uzenet-root',type=Path,required=True)
    parser.add_argument('--solo-takeover',action='store_true',help='two consoles: leave one human with three bots, then reclaim the departed seat')
    parser.add_argument('--output',type=Path,default=ROOT/'default/online-rejoin')
    args=parser.parse_args();players=2 if args.solo_takeover else 4;full=(1<<players)-1;output=args.output.resolve();output.mkdir(parents=True,exist_ok=True)
    sys.path.insert(0,str(args.uzenet_root.resolve()/'custom-firmware/tests'))
    from test_relay_e2e import cert,run
    with tempfile.TemporaryDirectory(prefix='bone-rejoin-') as directory:
        work=Path(directory);ca,key=cert(work,'localhost');devices=[cert(work,'console'+str(i)) for i in range(4)]
        with socket.socket() as probe:probe.bind(('127.0.0.1',0));port=probe.getsockname()[1]
        room=work/'room'
        run('cc','-std=gnu11','-O2','-pthread',f'-DPORT={port}',f'-DUDP_PORT={port}',
            '-DUZENET_TEST_IDENTITY_UID=1','-DUZENET_TEST_IDENTITY_PERMISSIONS=96',
            f'-DCERT_FILE="{ca}"',f'-DKEY_FILE="{key}"','-o',room,
            args.uzenet_root/'uzenet-room/uzenet-room-server.c',args.uzenet_root/'uzenet-identity/uzenet-identity-client.c','-lssl','-lcrypto')
        exe=build(args.emulator_root.resolve(),work,ROOT/'default/BoneShakers.elf',online=True,target=512 if args.solo_takeover else 1024)
        processes=[];logs=[];paths=[];control=work/'host-leave'
        def launch(seat,suffix=''):
            name=f'console{seat+1}{suffix}';path=output/(name+'.log');log=path.open('w');logs.append(log);paths.append(path)
            crt,private=devices[seat]
            env=dict(os.environ,BONE_CA=str(ca),BONE_CERT=str(crt),BONE_KEY=str(private),BONE_PORT=str(port),BONE_PLAYERS='4')
            if not suffix and seat==0:env['BONE_CONTROL_FILE']=str(control)
            proc=subprocess.Popen([str(exe),str(ROOT/'default/BoneShakers.hex'),name],stdout=log,stderr=subprocess.STDOUT,env=env,cwd=work)
            processes.append(proc);return proc,path
        def until(path,pattern,timeout=45):
            deadline=time.monotonic()+timeout
            while time.monotonic()<deadline:
                text=path.read_text() if path.exists() else ''
                matches=list(re.finditer(pattern,text))
                if matches:return matches[-1]
                if 'Unexpected game exit' in text or 'bad timing' in text:raise AssertionError(text)
                time.sleep(.1)
            raise AssertionError(('timeout',path,pattern,path.read_text()))
        with (output/'room.log').open('w') as roomlog:
            server=subprocess.Popen([str(room)],stdout=roomlog,stderr=roomlog,cwd=work,env=dict(os.environ,UZENET_UN_RELAY_IPV4='127.0.0.1'))
            try:
                time.sleep(.3)
                consoles=[]
                for seat in range(players):consoles.append(launch(seat));time.sleep(.4)
                host,hostlog=consoles[0];guest,guestlog=consoles[players-1]
                until(hostlog,rf'CHECK frame=128 mask={full} host=1 ')
                guest.kill();guest.wait(timeout=5)
                leave=until(hostlog,rf'JOIN frame=(\d+) race=(\d+) mask={full&~(1<<(players-1))} ')
                first_frame=int(leave[1]);print('Abrupt guest departure fenced at',first_frame,flush=True)
                # Require the three survivors to advance with a CPU-owned fourth car.
                until(hostlog,rf'CHECK frame={(first_frame//64+2)*64} mask={full&~(1<<(players-1))} ')
                if args.solo_takeover:
                    returning_guest,return_guestlog=launch(1,'-return')
                    until(return_guestlog,r'JOIN frame=(\d+) race=(\d+) mask=3 ')
                    active=[host,returning_guest];final_paths=[hostlog,return_guestlog]
                else:
                    control.write_text('leave\n');assert host.wait(timeout=10)==0
                    assert 'LEFT voluntarily bad_r1=0 bad_video=0' in hostlog.read_text()
                    newhostlog=consoles[1][1]
                    migration=until(newhostlog,r'JOIN frame=(\d+) race=(\d+) mask=6 ')
                    assert int(migration[1])>first_frame
                    until(newhostlog,r'AUTH host=2 epoch=')
                    returning_host,return_hostlog=launch(0,'-return')
                    until(return_hostlog,r'JOIN frame=(\d+) race=(\d+) mask=7 ')
                    until(return_hostlog,r'AUTH host=2 epoch=')
                    returning_guest,return_guestlog=launch(players-1,'-return')
                    until(return_guestlog,r'JOIN frame=(\d+) race=(\d+) mask=15 ')
                    active=[returning_host,consoles[1][0],consoles[2][0],returning_guest]
                    final_paths=[return_hostlog,consoles[1][1],consoles[2][1],return_guestlog]
                codes=[p.wait(timeout=110) for p in active];assert not any(codes),codes
                hashes=[];masks=[];fences={}
                for path in paths:
                    text=path.read_text();print(text,end='')
                    assert 'bad timing' not in text and 'r1 nonzero' not in text,path
                    for frame,clock,mask,digest in re.findall(r'JOIN frame=(\d+) race=(\d+) mask=(\d+) hash=([0-9a-f]+)',text):
                        fences.setdefault((int(frame),int(clock),int(mask)),[]).append(digest)
                for path in final_paths:
                    text=path.read_text();hashes+=re.findall(r'PASS .*hash=([0-9a-f]+) .*bad_r1=0 bad_video=0',text)
                    masks+=list(map(int,re.findall(r'PASS .*mask=(\d+)',text)))
                assert len(hashes)==players and len(set(hashes))==1,hashes
                assert set(masks)=={1<<i for i in range(players)},masks
                if not args.solo_takeover:assert not re.search(r'field=\d+ state=3 ',return_hostlog.read_text()),'Returning host restarted course selection'
                for (frame,clock,mask),digests in fences.items():
                    assert len(digests)==mask.bit_count() and len(set(digests))==1,(frame,clock,mask,digests)
                assert ({1,3} if args.solo_takeover else {6,7,15})<=set(k[2] for k in fences)
                report={'passed':True,'final_hash':hashes[0],'reclaimed_slots':masks,'fences':[{'frame':f,'race':c,'humans':m,'hash':h[0]} for (f,c,m),h in fences.items()]}
                (output/'summary.json').write_text(json.dumps(report,indent=2)+'\n')
                print('PASS: solo bot takeover and seat reclaim' if args.solo_takeover else 'PASS: abrupt guest loss, bots, voluntary host departure, host migration, both original seats reclaimed, matching 1024-tick worlds')
            finally:
                for proc in processes+[server]:
                    if proc.poll() is None:proc.kill()
                    proc.wait()
                for log in logs:log.close()


if __name__=='__main__':main()
