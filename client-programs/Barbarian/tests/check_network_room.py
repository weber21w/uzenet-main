"""Two real AVR ROMs through local authenticated UzeNet services (WSL).

Uses existing CUzeBox test support, private throwaway identities, and loopback
listeners. No production accounts, firmware flashing, or game state edits.
"""
from pathlib import Path
import argparse
import json
import os
import socket
import subprocess
import sys
import time
import ctypes
import shutil
import hashlib
import collections

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator',type=Path,required=True,help='Linux CUzeBox build supporting --headless and --api-port')
p.add_argument('--support',type=Path,default=ROOT/'../FrogFeast/build/test-support/tools')
p.add_argument('--api-tools',type=Path,default=ROOT/'../SFA2/tools')
p.add_argument('--firmware',type=Path,default=Path('/mnt/c/uzenet-master'))
p.add_argument('--checks',type=int,default=5)
p.add_argument('--pause',action='store_true',help='Check synchronized Back/Quit after normal checks')
p.add_argument('--stack-watermark',action='store_true',help='Mark only unused SRAM below each paused stack and check online call depth')
p.add_argument('--sync',action='store_true',help='Capture and validate physical SYNC edges while both consoles exchange inputs')
args=p.parse_args()
def allow_test_debugger():
    # Permit diagnostics of this private child only; no system ptrace setting changes.
    ctypes.CDLL(None).prctl(0x59616d61,ctypes.c_ulong(-1).value,0,0,0)
sys.path.insert(0,str(args.support.resolve()))
sys.path.insert(0,str(args.api_tools.resolve()))
from uzenet_local import LocalNetwork
from test_uzenet_room import port
from emulator_api import Api

out=ROOT/'build/network-room'/time.strftime('%Y%m%d-%H%M%S')
out.mkdir(parents=True)
symbols={parts[-1]:int(parts[0],16) for line in subprocess.check_output(
    ['avr-nm','-n',str(ROOT/'default/Barbarian.elf')],text=True).splitlines()
    if len(parts:=line.split())==3}
stateSize=next(int(parts[1],16) for line in subprocess.check_output(
    ['avr-nm','-S',str(ROOT/'default/Barbarian.elf')],text=True).splitlines()
    if len(parts:=line.split())==4 and parts[-1]=='barb')
checkpoint=symbols['BarbarianNetworkHash']//2
network=LocalNetwork(args.firmware,out/'services')
processes=[];apis=[];logs=[];states=[[],[]];frames=[[],[]];matched=0
report={'passed':False,
        'rom_sha256':hashlib.sha256((ROOT/'default/BARBARIN.UZE').read_bytes()).hexdigest(),
        'emulator_sha256':hashlib.sha256(args.emulator.read_bytes()).hexdigest()}
traces=[[],[]]
try:
    network.start()
    report['room_source_sha256']=hashlib.sha256((out/'services/room-server-local.c').read_bytes()).hexdigest()
    for i in range(2):
        folder=out/f'player-{i+1}';folder.mkdir()
        rom=folder/'BARBARIN.UZE';rom.write_bytes((ROOT/'default/BARBARIN.UZE').read_bytes())
        cfg=network.identities[i]['config']
        with cfg.open('a') as f:f.write('ResidentBootloader=0\nFrameRateLimiter=0\nAudioMasterVolume=0\n')
        log=(folder/'emulator.log').open('w');logs.append(log);apiPort=port()
        processes.append(subprocess.Popen([str(args.emulator.resolve()),'--headless','--paused',
            '--config',str(cfg),'--api-port',str(apiPort),str(rom)],cwd=folder,stdout=log,stderr=log,
            env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'),preexec_fn=allow_test_debugger))
        for attempt in range(100):
            try:a=Api(apiPort,False);break
            except OSError:
                if processes[-1].poll() is not None:raise RuntimeError('Emulator exited before API startup')
                time.sleep(.1)
        else:raise RuntimeError('Emulator startup failed')
        a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1);apis.append(a)
    # Both consoles run while booting. Leaving the first paused throughout the
    # second's SD boot accumulates real-time Room beacons behind its UART.
    for a in apis:a.command('SET_INPUT 1 16 2000') # Keep title active before joining.
    for _ in range(16):
        for a in apis:a.command('RUN_FRAMES 50')
        for a in apis:a.wait()
    report['boot_schedule']='paired 50-field batches, 800 fields per console'
    for a in apis:a.command('SET_INPUT 1 0 1')
    stack_ranges=[]
    if args.stack_watermark:
        low=symbols['__bss_end']&65535
        for a in apis:
            high=a.command('READ_REGS')['sp']-64
            assert high-low>=128,('Insufficient unused stack range',low,high)
            at=low
            while at<high:
                count=min(64,high-at,4096-(at&4095))
                a.command(f'WRITE_MEM SRAM {at&4095} '+' '.join(['165']*count));at+=count
            stack_ranges.append((low,high))
    for a in apis:
        a.command(f'BREAK SET {checkpoint}')
        # SNES START + SELECT, the normal join shortcut.
        a.command('SET_INPUT 0 12 30')
    print('Room test evidence:',out,flush=True)
    deadline=time.monotonic()+420
    for field in range(16000):
        for i,a in enumerate(apis):
            # Hold opposing direction/attack combinations long enough to span
            # render stalls; these are physical controls, never injected pads.
            buttons=12 if field<30 else (128 if i==0 else 64) | (1 if field%240<80 else 0)
            a.commands([f'SET_INPUT 0 {buttons} 20','RUN_FRAMES 5'])
        for i,a in enumerate(apis):
            a.wait()
            if (a.command('READ_REGS')['pc']&65535)==checkpoint:
                frame=a.memory('SRAM',symbols['barbNetwork']+5,1)[0]
                if frames[i]:
                    assert (frame-frames[i][-1])&255==64,('Repeated or skipped checksum',i,frames[i][-1],frame)
                else:
                    assert frame==64,('Unexpected first checksum',i,frame)
                frames[i].append(frame)
                state=a.memory('SRAM',symbols['barb'],stateSize)
                states[i].append(state.hex())
                n=len(states[i])-1
                if n<len(states[i^1]):
                    assert frames[i][n]==frames[i^1][n],('Frame mismatch',n)
                    assert states[i][n]==states[i^1][n],('State mismatch',n)
                    matched+=1;print('Matched settled checksum:',matched,flush=True)
                # Some CUzeBox versions stop on the current permanent breakpoint
                # before executing the requested step. Temporarily remove it.
                a.command(f'BREAK CLEAR {checkpoint}')
                a.command('STEP_INTO');a.wait()
                assert (a.command('READ_REGS')['pc']&65535)!=checkpoint,'Debugger did not advance'
                a.command(f'BREAK SET {checkpoint}')
            phase=a.memory('SRAM',symbols['barbNetwork'],1)[0]
            transport=a.memory('SRAM',symbols['un_uart']+34,12).hex()
            sample=(phase,transport)
            if not traces[i] or traces[i][-1]['sample']!=sample:
                traces[i].append(dict(field=field,sample=sample))
            if phase==6:
                report['first_fault']=dict(player=i,field=field,
                    network=a.memory('SRAM',symbols['barbNetwork'],16).hex(),
                    transport=a.memory('SRAM',symbols['un_uart'],46).hex())
                raise AssertionError(('Protocol fault',report['first_fault']))
            if field>100 and phase in (0,6):
                raise AssertionError(('Connection ended',i,field,a.memory('SRAM',symbols['barbNetwork'],16).hex()))
        if matched>=args.checks:break
        if time.monotonic()>deadline:raise TimeoutError(('Room exchange stalled',field,[len(v) for v in states]))
    assert matched>=args.checks
    if 'barbUartPause' in symbols:
        for a in apis:
            a.command(f'BREAK CLEAR {checkpoint}')
            a.command('SET_INPUT 0 0 1000')
        def flow_frames(n):
            for a in apis:a.command(f'RUN_FRAMES {n}')
            for a in apis:a.wait()
        def flow_state(a):
            return (a.memory('SRAM',symbols['un_uart']+35,1)[0],
                    bool(a.memory('IO',0x21,1)[0]&128))
        addr=symbols['barbUartPause']&4095
        apis[0].command(f'WRITE_MEM SRAM {addr} 1')
        flow_frames(3)
        assert flow_state(apis[0])==(0,False),flow_state(apis[0])
        apis[0].command(f'WRITE_MEM SRAM {addr} 0')
        for _ in range(12):
            flow_frames(3)
            if flow_state(apis[0])==(1,True):break
        else:raise AssertionError(('PA7 did not resume',flow_state(apis[0])))
        report['uart_forced_pause_resume']=True
    if args.sync:
        for a in apis:
            a.command(f'BREAK CLEAR {checkpoint}')
            a.command('LOGIC_TRACE MASK 4');a.command('LOGIC_TRACE CLEAR');a.command('LOGIC_TRACE ENABLE')
        for a in apis:a.command('RUN_FRAMES 8')
        for a in apis:a.wait()
        sync_reports=[]
        for i,a in enumerate(apis):
            a.command('LOGIC_TRACE DISABLE');status=a.command('LOGIC_TRACE STATUS')
            seq=status['first_seq'];end=seq+status['count'];events=[]
            while seq<end:
                result=a.command(f'LOGIC_TRACE READ {seq} {min(128,end-seq)}')
                events+=result['events'];seq=result['next_seq']
            (out/f'player-{i+1}-sync.json').write_text(json.dumps(events,indent=2)+'\n')
            falls=[e['abs_cycle'] for e in events if e['type']=='SYNC' and e['value']==0]
            periods=collections.Counter(b-a for a,b in zip(falls,falls[1:]))
            low=None;widths=collections.Counter()
            for event in events:
                if event['type']=='SYNC':
                    if not event['value']:low=event['abs_cycle']
                    elif low is not None:widths[event['abs_cycle']-low]+=1;low=None
            assert set(periods)<={910,1820} and periods[1820]>100,(i,periods)
            assert set(widths)<={68,136,774},(i,widths)
            sync_reports.append(dict(passed=True,periods=dict(periods),low_widths=dict(widths)))
        report['sync']=sync_reports
    if args.pause:
        for a in apis:a.command(f'BREAK CLEAR {checkpoint}');a.command('SET_INPUT 0 0 1000')
        def pair(n=5):
            for a in apis:a.command(f'RUN_FRAMES {n}')
            for a in apis:a.wait()
        def read_pause():return [list(a.memory('SRAM',symbols['pauseState'],4)) for a in apis]
        def frontends():return [a.memory('SRAM',symbols['barbFrontend'],1)[0] for a in apis]
        def until(predicate,label):
            for _ in range(200):
                pair()
                if predicate():return
            raise AssertionError((label,read_pause(),frontends(),[list(a.memory('SRAM',symbols['barbNetwork'],11)) for a in apis]))
        pair(20);apis[0].command('SET_INPUT 0 8 1000')
        until(lambda:frontends()==[7,7],'Pause did not reach both consoles')
        pair(30);frozen=[a.memory('SRAM',symbols['barb'],stateSize) for a in apis]
        assert frozen[0]==frozen[1]
        pair(60);assert frozen==[a.memory('SRAM',symbols['barb'],stateSize) for a in apis]
        apis[0].command('SET_INPUT 0 0 1000');pair(10)
        apis[1].command('SET_INPUT 0 32 1000');pair(20)
        assert all((s[0]&127)==1 for s in read_pause()),'Non-owner moved selection'
        apis[1].command('SET_INPUT 0 0 1000');pair(10)
        apis[0].command('SET_INPUT 0 32 1000')
        until(lambda:all((s[0]&127)==2 for s in read_pause()),'Quit selection not synchronized')
        apis[0].command('SET_INPUT 0 0 1000');pair(10);apis[0].command('SET_INPUT 0 16 1000')
        until(lambda:all((s[0]&127)==1 for s in read_pause()),'Back selection not synchronized')
        apis[0].command('SET_INPUT 0 0 1000');pair(10);apis[0].command('SET_INPUT 0 2 1000')
        until(lambda:all((s[0]&127)==3 for s in read_pause()),'Release gate not synchronized')
        pair(20);assert frontends()==[7,7]
        assert frozen==[a.memory('SRAM',symbols['barb'],stateSize) for a in apis]
        apis[0].command('SET_INPUT 0 0 1000');until(lambda:frontends()==[0,0],'Back did not resume both')
        pair(30);assert [a.memory('SRAM',symbols['barb'],stateSize) for a in apis]!=frozen
        apis[0].command('SET_INPUT 0 8 1000');until(lambda:frontends()==[7,7],'Second pause failed')
        apis[0].command('SET_INPUT 0 0 1000');pair(10);apis[0].command('SET_INPUT 0 32 1000')
        until(lambda:all((s[0]&127)==2 for s in read_pause()),'Second Quit selection failed')
        apis[0].command('SET_INPUT 0 0 1000');pair(10);apis[0].command('SET_INPUT 0 1 1000')
        until(lambda:frontends()==[2,2],'Quit did not return both to modes')
        assert all(a.memory('SRAM',symbols['barbNetwork'],1)[0]==0 for a in apis)
        assert all(a.memory('SRAM',symbols['barbNetwork']+3,1)[0]==0 for a in apis)
        if 'barbUartPause' in symbols:
            assert all(a.memory('IO',0xc1,1)[0]==0 and flow_state(a)==(0,False) for a in apis)
            report['uart_cancel_disconnect_teardown']=True
        report['pause_menu']=dict(passed=True,both_fights_frozen=True,canonical_states_equal=True,
            owner_only=True,back_synchronized=True,release_gate=True,quit_both_to_modes=True)
    if 'bladeLevel' in symbols:
        report['blade_levels']=[list(a.memory('SRAM',symbols['bladeLevel'],2)) for a in apis]
        assert report['blade_levels'][0]==report['blade_levels'][1]
    if 'sidPackets' in symbols:
        report['music_underruns']=[a.memory('SRAM',symbols['audio_music_underruns'],1)[0] for a in apis]
        assert report['music_underruns']==[0,0],report['music_underruns']
    if args.stack_watermark:
        watermarks=[]
        for a,(low,high) in zip(apis,stack_ranges):
            data=bytearray();at=low
            while at<high:
                count=min(128,high-at,4096-(at&4095));data.extend(a.memory('SRAM',at,count));at+=count
            untouched=next((i for i,v in enumerate(data) if v!=165),len(data))
            watermarks.append(dict(static_headroom=4352-low,untouched_margin=untouched,
                observed_stack_bytes=4352-low-untouched))
            assert untouched>=128,('Online stack margin',watermarks)
        report['stack_watermark']=watermarks
    report.update(passed=True,matched_settled_checks=matched,simulation_steps=matched*64,
                  hardware_tested=False,states=states,checksum_frames=frames)
except Exception:
    for i,proc in enumerate(processes):
        if proc.poll() is None and shutil.which('gdb'):
            expressions=['un_ms','un_client.born','un_io_failed','un_inject_count','un_control_used',
                         'un_ticket_pending','un_transparent','un_endpoint.running',
                         'un_client.state','un_client.error','un_client.failure','un_client.released',
                         'un_client.history.floor','un_client.history.local','un_client.services.ready',
                         'un_client.services.failure','un_client.services.desync']
            try:
                setup=[]
                host_symbols=subprocess.check_output(['nm','-a',str(args.emulator)],text=True)
                if ' un_client.lto_priv.0' in host_symbols:
                    # LTO leaves the source-level static variable optimized out
                    # in DWARF; its real storage still has a linker symbol.
                    setup=['-ex',"set $client = (UrClient *) &'un_client.lto_priv.0'"]
                    expressions=[expr.replace('un_client.','$client->') for expr in expressions]
                result=subprocess.run(['gdb','-q','-batch','-p',str(proc.pid)]+setup+
                    [v for expr in expressions for v in ('-ex','p '+expr)],capture_output=True,text=True,timeout=20)
                (out/f'player-{i+1}-host.txt').write_text(result.stdout+result.stderr)
            except (OSError,subprocess.TimeoutExpired) as diagnostic_error:
                (out/f'player-{i+1}-host.txt').write_text(str(diagnostic_error))
    raise
finally:
    report['traces']=traces
    report['checksum_frames']=frames
    (out/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    for a in apis:
        try:a.close()
        except Exception:pass
    for proc in processes:
        if proc.poll() is None:proc.terminate();proc.wait(timeout=10)
    for log in logs:log.close()
    network.stop()
print('Two-console room checks passed:',matched)
