#!/usr/bin/env python3
"""Play two real AVR cartridges through Uzenet, optionally with different renderers.

Uses provisioned TLS configurations, read-only SRAM observations and joypads.
Never writes game state, scores, ball positions or registers.
"""
import argparse
import ctypes as C
import hashlib
import json
import os
from pathlib import Path
import re
import socket
import struct
import subprocess
import sys
import time
import urllib.request

ROOT = Path(__file__).resolve().parents[1]
TOOLS = ROOT.parents[1] / 'tools/CUzeboxEX/tools'
sys.path.insert(0, str(ROOT.parents[1] / 'demos/SFA2/tools'))
from emulator_api import Api as BaseApi


class Api(BaseApi):
    def wait(self, timeout=45):
        end = time.monotonic() + timeout
        while time.monotonic() < end:
            if self.command('GET_STATE')['paused']:
                return
            time.sleep(.001)
        raise TimeoutError('Emulator did not pause')


def main():
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('--peer-rom',type=Path,help='Different renderer cartridge for client two')
    p.add_argument('--peer-elf',type=Path,help='Symbols for client two')
    p.add_argument('--local-fixture',action='store_true',help='Private TLS Room instead of production')
    p.add_argument('--config', type=Path, nargs=2, required=True)
    p.add_argument('--emulator', type=Path, required=True)
    p.add_argument('--planner', type=Path, required=True)
    p.add_argument('--work-dir', type=Path, required=True)
    p.add_argument('--timeout', type=int, default=14400)
    p.add_argument('--rom', type=Path, help='Test this candidate before publication')
    p.add_argument('--attach', type=Path, help='Continue the same live emulator sessions')
    p.add_argument('--unthrottled', action='store_true', help='Run functional testing without the display rate limiter')
    p.add_argument('--scenario-racks', action='store_true', help='After a legal rack, test early-eight losses and race scoring')
    p.add_argument('--stack-guard', action='store_true', help='Watch 64 bytes above static SRAM for stack intrusion')
    p.add_argument('--realtime-break-only',action='store_true',help='Run the first break continuously at video rate and measure its simulation clock')
    p.add_argument('--realtime-shots',action='store_true',help='Run every shot continuously with the video rate limiter')
    p.add_argument('--record-video',action='store_true',help='Record every native video field from both emulators')
    p.add_argument('--break-power',type=int,help='Override the first break power using ordinary controller input')
    p.add_argument('--race-to',type=int,choices=(1,3,5),default=3,help='Select the race length through title controls')
    p.add_argument('--max-lag-fields',type=int,default=6,help='Maximum online simulation phase lag; six 60 Hz fields = 100 ms')
    args = p.parse_args()
    assert not (args.realtime_shots and args.unthrottled)

    args.work_dir.mkdir(parents=True, exist_ok=bool(args.attach))
    work = args.work_dir.resolve()
    expected = (ROOT / 'default/3dBilliards.uze').read_bytes()
    if args.attach:
        previous=json.loads((work/'result.json').read_text())
        blob=(work/'UZE8BALL.UZE').read_bytes()
        published_sha=previous['published_rom_sha256']
    else:
        if args.rom:
            blob=args.rom.read_bytes()
        else:
            raise ValueError('Specify --rom for prototype testing')
        published_sha = None
    if args.rom:
        blob = args.rom.read_bytes()
    assert blob == expected, 'Test cartridge differs from local symbols'
    rom = work / 'UZE8BALL.UZE'
    rom.write_bytes(blob)
    rom_sha = hashlib.sha256(blob).hexdigest()
    symbols = {}
    for line in subprocess.check_output(['avr-nm', '-S', str(ROOT / 'default/3dBilliards.elf')], text=True).splitlines():
        fields = line.split()
        if len(fields) == 4 and fields[0].startswith('0080'):
            symbols[fields[3].split('.lto_priv')[0]] = (int(fields[0], 16) - 0x800000, int(fields[1], 16))
        elif len(fields)==3 and fields[2]=='__bss_end':
            symbols['__bss_end']=(int(fields[0],16)-0x800000,0)
        elif len(fields)==3 and fields[2]=='vsync_counter':
            symbols['vsync_counter']=(int(fields[0],16)-0x800000,2)
    peer_symbols = dict(symbols)
    if args.peer_rom:
        assert args.peer_elf
        peer_symbols={}
        for line in subprocess.check_output(['avr-nm','-S',str(args.peer_elf)],text=True).splitlines():
            f=line.split()
            if len(f)==4 and f[0].startswith('0080'):
                peer_symbols[f[3].split('.lto_priv')[0]]=(int(f[0],16)-0x800000,int(f[1],16))
            elif len(f)==3 and f[2]=='__bss_end':peer_symbols[f[2]]=(int(f[0],16)-0x800000,0)
            elif len(f)==3 and f[2]=='vsync_counter':peer_symbols[f[2]]=(int(f[0],16)-0x800000,2)
    def symbols_for(api):return symbols if apis.index(api)==0 else peer_symbols
    library = C.CDLL(str(args.planner.resolve()))
    library.DriverLoad.argtypes = [C.c_void_p, C.c_void_p]
    library.DriverPlan.argtypes = [C.c_int, C.POINTER(C.c_int32)]
    apis, processes, logs = [], [], []
    receipt = dict(server='private-local-tls' if args.local_fixture else 'uzenet.us', rom_sha256=rom_sha, published_catalog_id=None if args.local_fixture else 43,
                   published_rom_sha256=published_sha, candidate=bool(args.rom),
                   controller_only=True, state_writes=0, verified_server_tls=True,
                   race_to=args.race_to, shots=[], racks=[], checkpoints=[], hardware_tested=False)
    receipt['unthrottled'] = args.unthrottled
    receipt['peer_rom_sha256']=hashlib.sha256(args.peer_rom.read_bytes()).hexdigest() if args.peer_rom else rom_sha
    receipt['mixed_renderers']=bool(args.peer_rom)
    if args.attach:
        receipt=json.loads((work/'result.json').read_text())
        receipt.pop('passed',None);receipt.pop('failure',None)
    receipt['rack_scenarios']='legal clearance, then early-eight losses' if args.scenario_racks else 'ordinary shot search'
    receipt['stack_guard_bytes']=64 if args.stack_guard else None
    started = time.monotonic()
    if args.attach:started-=receipt.get('elapsed_seconds',0)
    progress_at = started
    all_fields = receipt.get('emulated_fields',0) if args.attach else 0

    def read(a, name):
        address, size = symbols_for(a)[name]
        return a.memory('SRAM', address, size)

    def snapshot(a, balls=False):
        symbols=symbols_for(a)
        names=['gM','gState','phase','error','seat','gNetFrames','gRackWins',
               'gMatchFlags','gWinner','gPlaceX','gPlaceY','body','gLastFoul']
        if args.realtime_shots:
            names+=['gPhysicsTicks','gPhysicsFirstVideo','gPhysicsLastVideo',
                    'gPhysicsWorstLag','gNetRunLeft','gNetAheadState','vsync_counter']
        if balls:
            names.append('gBall')
        spans=[]
        for address,size in sorted(symbols[n] for n in names):
            if spans and address-spans[-1][1] <= 256:
                spans[-1][1]=max(spans[-1][1],address+size)
            else:
                spans.append([address,address+size])
        chunks=[(p,min(256,end-p)) for start,end in spans for p in range(start,end,256)]
        replies=a.commands([f'READ_MEM SRAM {p} {size}' for p,size in chunks])
        raw={p+i:value for (p,size),reply in zip(chunks,replies)
             for i,value in enumerate(reply['values'])}
        def field(name):
            address,size=symbols[name]
            return bytes(raw[p] for p in range(address,address+size))
        match = field('gM')
        result = dict(state=int.from_bytes(field('gState'), 'little'),
                      phase=field('phase')[0], error=field('error')[0],
                      seat=field('seat')[0], frames=field('gNetFrames')[0],
                      wins=list(field('gRackWins')), over=field('gMatchFlags')[0],
                      winner=field('gWinner')[0], player=match[0],
                      foul=int.from_bytes(field('gLastFoul'),'little'),
                      request_op=field('body')[2],
                      sampled_pad=int.from_bytes(field('body')[3:5],'little'),
                      angle=int.from_bytes(match[7:9], 'little'), power=match[9],
                      pocket=match[13], match=match.hex(),
                      place_x=int.from_bytes(field('gPlaceX'), 'little', signed=True),
                      place_y=int.from_bytes(field('gPlaceY'), 'little', signed=True))
        if balls:
            result['balls'] = field('gBall').hex()
        if args.realtime_shots:
            value=lambda n:int.from_bytes(field(n),'little')
            result['physics_trace']=[value(n) for n in ['vsync_counter','gPhysicsTicks',
                'gPhysicsWorstLag','gNetRunLeft','gNetAheadState']]
        return result

    def save():
        receipt['elapsed_seconds'] = round(time.monotonic() - started, 2)
        receipt['emulated_fields'] = all_fields
        (work / 'result.json').write_text(json.dumps(receipt, indent=2) + '\n')

    def state():
        result = [snapshot(a) for a in apis]
        if args.stack_guard:
            for a in apis:
                hit=a.command('WATCH HIT');assert not hit['hit'],hit
        assert all(s['phase'] != 7 and not s['error'] for s in result), result
        return result

    def run(fields=1):
        nonlocal all_fields, progress_at
        for a in apis:
            a.command(f'RUN_FRAMES {fields}')
        for a in apis:
            a.wait(30)
        all_fields += fields
        if time.monotonic() - started > args.timeout:
            raise TimeoutError('Live match deadline exceeded')
        if time.monotonic() - progress_at >= 25:
            progress_at = time.monotonic()
            current = state()
            print(json.dumps(dict(elapsed=round(progress_at-started), fields=all_fields,
                                  shots=len(receipt['shots']), states=current)), flush=True)
            save()

    def pads(mask=0, owner=None):
        for i, a in enumerate(apis):
            value = mask if owner is None or seats[i] == owner else 0
            a.command(f'SET_INPUT 0 {value} 1000000')

    def settle_input():
        pads(0)
        # Neutral must be delivered for a full input exchange, not just one
        # display field. This avoids losing repeated Y/Start button edges.
        initial = [s['frames'] for s in state()]
        for _ in range(180):
            run(1)
            current = state()
            if all((s['frames']-initial[i]) % 256 >= 2 for i, s in enumerate(current)):
                return
        raise TimeoutError('Neutral input did not reach both players')

    def press_until(mask, predicate, owner=None, limit=240):
        pads(mask, owner)
        for _ in range(limit):
            run(1)
            current = state()
            if predicate(current):
                pads(0)
                return current
        raise TimeoutError(f'Input {mask} did not reach target: {current}')

    def move_field(name, target, negative, positive, cyclic=False):
        tolerance=0
        def distance(value):
            d=target-value
            return (d+180)%360-180 if cyclic else d
        for _ in range(3000):
            current = state()
            value = current[0][name]
            if abs(distance(value)) <= tolerance:
                pads(0)
                # Drain already sampled controls, then correct any final step.
                settle_input()
                after=state()
                if all(abs(distance(s[name]))<=tolerance for s in after):
                    return
                continue
            delta = target - value
            if cyclic:
                delta = (delta + 180) % 360 - 180
            if abs(delta) <= 6:
                settle_input()
                current=state();delta=distance(current[0][name])
                if not delta:continue
                mask=positive if delta>0 else negative
                owner=current[0]['player'];pads(mask,owner)
                # Release as soon as the actual outgoing EXCHANGE captures
                # the button, before its round-trip grant can sample it again.
                for _ in range(180):
                    run(1);sample=state()[seats.index(owner)]
                    if sample['request_op']==3 and sample['sampled_pad']==mask:
                        pads(0);settle_input();break
                else:raise TimeoutError('Could not capture one controller sample')
            else:
                pads((positive if delta>0 else negative)|(1 if name=='angle' else 0),current[0]['player'])
                # Far from the target, B + direction uses the existing fast aim.
                # Held input can run several
                # display fields between observations. Each field grants at
                # most one game tick; leave six units for precise sampling.
                quantum=1 if name=='angle' else 2
                run(max(1,min(8,(abs(delta)-6)//quantum)))
        raise TimeoutError(f'Could not set {name} to {target}')

    def screenshots(prefix):
        for i, a in enumerate(apis):
            from capture_spi_frame import capture_spi
            capture_spi(a,symbols_for(a)['bitmap_front'][0],work/f'{prefix}-player-{i+1}.png',ROOT/'docs/validation/flat3d_palette.json')

    def plan(sample, placement):
        library.DriverLoad(bytes.fromhex(sample['balls']),bytes.fromhex(sample['match']))
        scenario=args.scenario_racks and bool(receipt['racks']) and bytes.fromhex(sample['match'])[5]
        beneficiary=receipt['racks'][0][0]['winner'] if scenario else None
        if hasattr(library,'DriverGoal'):
            library.DriverGoal(int(scenario and sample['player']!=beneficiary))
        output=(C.c_int32*8)();library.DriverPlan(placement,output)
        result=list(output)
        if args.break_power is not None and not receipt['shots']:
            assert 2<=args.break_power<=250 and args.break_power%2==0
            result[3]=args.break_power
        if scenario and sample['player']==beneficiary and not placement:
            # A deliberate low-power miss gives the other controller normal
            # ball-in-hand for the early-eight-loss regression.
            result[2:5]=[sample['angle'],2,255]
        return result

    try:
        if args.attach:
            for port in json.loads(args.attach.read_text())['ports']:
                a=Api(port);a.sock.setsockopt(socket.IPPROTO_TCP,socket.TCP_NODELAY,1)
                apis.append(a)
        for i, config in enumerate(args.config if not args.attach else []):
            settings = {}
            for line in config.read_text().splitlines():
                m = re.match(r'([A-Za-z0-9_]+)=(.*)', line)
                if m and m[1].startswith(('Serial', 'Esp', 'Ssl', 'Wifi', 'Uart', 'Baud')):
                    settings[m[1]] = m[2].strip().strip('"')
            assert args.local_fixture or settings.get('EspAtTranslinkHost') == 'uzenet.us'
            assert settings.get('SslAuthMode0') == '3'
            for key, value in settings.items():
                if key.startswith(('SslPkiCertPath', 'SslPkiKeyPath', 'SslCaPath')) and value:
                    assert Path(value).is_absolute() and Path(value).is_file(), key
            settings.update(ResidentBootloader='0', FrameRateLimiter='1', RenderPath='3')
            folder = work / f'player-{i+1}'
            folder.mkdir(mode=0o700)
            cfg = folder / 'config.cfg'
            cfg.write_text(''.join(f'{k}="{v}"\n' for k, v in settings.items()))
            cfg.chmod(0o600)
            with socket.socket() as sock:
                sock.bind(('127.0.0.1', 0)); port = sock.getsockname()[1]
            log = (folder / 'emulator.log').open('w'); logs.append(log)
            proc = subprocess.Popen([str(args.emulator.resolve()), '--headless', '--paused',
                                     *(['--unthrottled'] if args.unthrottled else []),
                                     '--config', str(cfg), '--api-port', str(port), str(args.peer_rom.resolve() if i==1 and args.peer_rom else rom)],
                                    cwd=folder, env=dict(os.environ, SDL_VIDEODRIVER='dummy', SDL_AUDIODRIVER='dummy'),
                                    stdout=log, stderr=log)
            processes.append(proc)
            for _ in range(100):
                try:
                    a = Api(port)
                    a.sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
                    break
                except OSError:
                    assert proc.poll() is None
                    time.sleep(.1)
            else:
                raise RuntimeError('Emulator did not open its API')
            apis.append(a)
        seats = [0, 1]  # title inputs are broadcast; real assignments come below
        if not args.attach:
            (work / 'live_endpoints.json').write_text(json.dumps(dict(
                driver_pid=os.getpid(), ports=[a.sock.getpeername()[1] for a in apis])))
        if not args.attach:
            run(180)
            if 'gBitmapFrames' in symbols:
                for _ in range(100):
                    if all(int.from_bytes(read(a,'gBitmapFrames'),'little')>=2 for a in apis):break
                    run(20)
                else:raise TimeoutError('Bitmap cartridge did not finish booting')
            # The emulator's resident loader owns SRAM during boot. The
            # cartridge's static-data boundary applies after title startup.
            if args.stack_guard:
                for a in apis:
                    guard=symbols_for(a)['__bss_end'][0]
                    a.command(f'WATCH SET 0 SRAM W {guard} {guard+63}')
                if 'gBitmapFrames' in symbols:
                    margin=[a.command('WATCH SET 1 SRAM W 3952 3967')for a in apis]
                    (work/'additional-stack-watch.json').write_text(json.dumps(dict(
                        started_after_shot=0,region='0x0f70-0x0f7f',bytes=16,responses=margin),indent=2)+'\n')
            if args.race_to!=3:
                for _ in range(3):
                    for a in apis:a.command('SET_INPUT 0 32 8')
                    run(16)
                for a in apis:a.command(f'SET_INPUT 0 {64 if args.race_to==1 else 128} 8')
                run(16)
                for _ in range(3):
                    for a in apis:a.command('SET_INPUT 0 16 8')
                    run(16)
            for a in apis:
                a.command('SET_INPUT 0 128 8')
            run(16)
            for a in apis:
                a.command('SET_INPUT 0 8 8')
            for _ in range(60):
                run(30)
                current = state()
                if all(s['state'] == 3 for s in current):
                    break
            else:
                raise TimeoutError(f'Production matchmaking failed: {current}')
        else:
            current=state()
        seats = [s['seat'] for s in current]
        assert sorted(seats) == [0, 1]
        if not args.attach:receipt['matched'] = current
        if args.attach:
            receipt['checkpoints'].append(dict(continued_existing_sessions=current))
        print(('CONTINUED' if args.attach else 'MATCHED')+' '+receipt['server']+' seats '+str(seats),flush=True)
        settle_input()
        screenshots('mixed-opening')
        if args.record_video:
            if args.attach:
                assert len(receipt['videos'])==2
                for a in apis:
                    assert a.command('EMU_STATUS')['video_dump_active'], 'Existing recording stopped before continuation'
            else:
                receipt['videos']=[]
                for i,a in enumerate(apis):
                    path=work/f'full-match-player-{i+1}.MP4'
                    a.command(f'EMU_SET video_dump_file {path}')
                    a.command('EMU_SET video_dump_autoinc 0')
                    a.command('EMU_SET video_dump_omit_messages 1')
                    a.command('EMU_SET frame_merge 0')
                    a.command('EMU_SET video_dump_active 1')
                    assert a.command('EMU_STATUS')['video_dump_active'], 'Emulator video recorder unavailable'
                    receipt['videos'].append(str(path))
            save()
        planned = None
        last_rack = None
        for action in range(1000):
            current = state(); first = current[0]
            assert all(s['state'] not in (0, 14) for s in current), current
            if first['state'] in (9, 10, 11) or any(s['state'] != first['state'] for s in current):
                run(30)
                continue
            if receipt['shots'] and 'after' not in receipt['shots'][-1]:
                receipt['shots'][-1]['after']=current;save()
            if first['state'] == 3:
                sample = snapshot(apis[0], balls=True)
                planned = plan(sample,1)
                print('PLACEMENT PLAN ' + json.dumps(planned), flush=True)
                move_field('place_x', planned[0], 64, 128)
                move_field('place_y', planned[1], 16, 32)
                press_until(2, lambda s: all(x['state'] in (4, 7) for x in s), first['player'])
                settle_input()
                continue
            if first['state'] in (4, 7):
                if first['state']==4 and not receipt['shots'] and 'camera_pose' in symbols and 'camera_probe' not in receipt:
                    before=[snapshot(a,balls=True) for a in apis]
                    previous_pose=int.from_bytes(read(apis[0],'camera_pose'),'little')
                    apis[0].command('SET_INPUT 0 2176 1000000')
                    run(160)
                    apis[0].command('SET_INPUT 0 0 1000000');settle_input()
                    after=[snapshot(a,balls=True) for a in apis]
                    assert all(b['balls']==c['balls'] and b['match']==c['match'] for b,c in zip(before,after)), 'Camera changed shared gameplay'
                    pose=int.from_bytes(read(apis[0],'camera_pose'),'little');assert pose!=previous_pose and int.from_bytes(read(apis[0],'camera_goal'),'little')&64,pose
                    receipt['camera_probe']=dict(manual_view_only_first_peer=True,pose=pose,ball_and_match_unchanged=True)
                    screenshots('manual-camera');save()
                sample = snapshot(apis[0], balls=True)
                planned = plan(sample,0)
                print('AIM PLAN '+json.dumps(planned),flush=True)
                if first['state'] == 7:
                    desired = planned[4]
                    if desired == 255:
                        desired = first['pocket']
                    ring = [0, 2, 1, 5, 3, 4]
                    while state()[0]['pocket'] != desired:
                        old = state()[0]['pocket']
                        press_until(128, lambda s: all(x['pocket'] != old for x in s), first['player'])
                        settle_input()
                    press_until(2, lambda s: all(x['state'] == 4 for x in s), first['player'])
                    settle_input()
                move_field('angle', planned[2], 64, 128, cyclic=True)
                move_field('power', planned[3], 32, 16)
                stable = state()
                assert stable[0]['angle'] == stable[1]['angle'] == planned[2]
                assert stable[0]['power'] == stable[1]['power'] == planned[3]
                shot = dict(number=len(receipt['shots'])+1, player=first['player'],
                            wins=first['wins'], plan=planned, before=stable)
                receipt['shots'].append(shot);save()
                print('SHOT ' + json.dumps(shot), flush=True)
                press_until(2, lambda s: all(x['state'] in (9, 10, 11) for x in s), first['player'])
                pads(0)
                if args.realtime_break_only or args.realtime_shots:
                    assert not args.unthrottled, 'Real-time test requires the video rate limiter'
                    wall=time.monotonic()
                    initial=[a.command('GET_FRAME')['frame']for a in apis]
                    traces=[[],[]]
                    for a in apis:a.command('RESUME')
                    while time.monotonic()-wall<60:
                        time.sleep(.02);result=state()
                        for i,s in enumerate(result):
                            t=s.get('physics_trace')
                            if t and (not traces[i] or t[1:3]!=traces[i][-1][1:3]):
                                traces[i].append(t+[s['phase'],s['frames']])
                        if all(s['state']not in(9,10,11)for s in result):break
                    else:raise TimeoutError('Continuous real-time break did not settle')
                    for a in apis:a.command('PAUSE')
                    clocks=[]
                    for i,a in enumerate(apis):
                        value=lambda name:int.from_bytes(read(a,name),'little')
                        n=value('gPhysicsTicks');dt=value('gP')&0xffffffff
                        first_video=value('gPhysicsFirstVideo');last_video=value('gPhysicsLastVideo')
                        fields=(last_video-first_video)%65536;simulated=(n-1)*dt/65536
                        clocks.append(dict(completed_steps=n,elapsed_video_fields=fields,elapsed_seconds=fields/60,
                                           simulated_seconds=simulated,time_scale=simulated/(fields/60) if fields else 1.0,
                                           maximum_lag_video_fields=value('gPhysicsWorstLag')))
                    all_fields+=max(a.command('GET_FRAME')['frame']-initial[i]for i,a in enumerate(apis))
                    if args.realtime_break_only:receipt['test_scope']='continuous real-time online break'
                    shot['realtime_clocks']=clocks;shot['continuous_wall_seconds']=time.monotonic()-wall
                    shot['physics_trace']=traces
                    receipt['realtime_clocks']=clocks;receipt['continuous_wall_seconds']=time.monotonic()-wall
                    shot['after']=result
                    receipt['timing_limits']=dict(maximum_phase_lag_fields=args.max_lag_fields,relative_elapsed_tolerance=.03,quantization_tolerance_fields=2)
                    receipt['break_timing_passed']=all(abs(c['elapsed_video_fields']-c['simulated_seconds']*60)<=max(2,c['simulated_seconds']*60*.03) and c['maximum_lag_video_fields']<=args.max_lag_fields for c in clocks)
                    shot['timing_passed']=receipt['break_timing_passed']
                    save();print('REALTIME CLOCKS '+json.dumps(clocks),flush=True)
                    if args.realtime_break_only:
                        screenshots('realtime-break-result');save()
                        assert receipt['break_timing_passed'],'Online physics did not maintain the real-time clock'
                        return
                    print('SHOT RESULT '+json.dumps(result),flush=True)
                    settle_input();continue
                for _ in range(600):
                    run(30); result = state()
                    if all(s['state'] not in (9, 10, 11) for s in result):
                        break
                else:
                    raise TimeoutError('Shot did not settle')
                settle_input()
                aligned=[snapshot(a,balls=True) for a in apis]
                assert aligned[0]['balls']==aligned[1]['balls'], 'Mixed-renderer ball state mismatch'
                assert aligned[0]['match']==aligned[1]['match'], 'Mixed-renderer match state mismatch'
                shot['equal_ball_and_match_state']=True
                shot['after'] = result;save()
                print('SHOT RESULT ' + json.dumps(result), flush=True)
                settle_input()
                continue
            if first['state'] == 12:
                receipt['checkpoints'].append(dict(break_choice=current))
                press_until(2, lambda s: all(x['state'] != 12 for x in s), first['player'])
                settle_input();continue
            if first['state'] == 13:
                settle_input();run(4);current=state();first=current[0]
                assert all(s['wins'] == first['wins'] and s['winner'] == first['winner'] and s['over'] == first['over'] for s in current), current
                if last_rack != first['wins']:
                    receipt['racks'].append(current);last_rack = first['wins']
                    screenshots('rack-' + str(sum(first['wins'])));save()
                if first['over']:
                    assert max(first['wins']) == args.race_to
                    receipt['final'] = current;receipt['passed'] = True
                    if args.realtime_shots:
                        receipt['all_shots_timing_passed']=all(x.get('timing_passed',False)for x in receipt['shots'])
                    screenshots('full-match-result');save()
                    print(f'PASS full live race-to-{args.race_to} match: ' + json.dumps(receipt['final']), flush=True)
                    break
                planned = None
                press_until(8, lambda s: all(x['state'] == 3 for x in s), first['player'])
                settle_input();continue
            if first['state'] == 2:
                press_until(8, lambda s: all(x['state'] != 2 for x in s), first['player'])
                settle_input();continue
            raise AssertionError(f'Unexpected game state: {current}')
        else:
            raise AssertionError('Match driver action limit reached')
        assert receipt.get('passed'), receipt
    except BaseException as exc:
        receipt['passed'] = False;receipt['failure'] = str(exc)
        try:
            receipt['failure_state'] = [snapshot(a, balls=True) for a in apis]
            screenshots('failure')
        except Exception:
            pass
        save();raise
    finally:
        if args.record_video:
            video_errors=[]
            for a in apis:
                try:
                    # Finalizing a long native capture transcodes its complete
                    # stream. Keep the emulator alive until that reply arrives.
                    a.sock.settimeout(1200)
                    a.command('EMU_SET video_dump_active 0')
                except Exception as exc:video_errors.append(str(exc))
            for video in receipt.get('videos',[]):
                try:
                    info=json.loads(subprocess.check_output(['ffprobe','-v','error','-select_streams','v:0',
                        '-show_entries','stream=nb_frames','-of','json',video],text=True))
                    assert int(info['streams'][0]['nb_frames'])>0
                except Exception as exc:video_errors.append(str(exc))
            receipt['videos_finalized']=len(receipt.get('videos',[]))==2 and not video_errors
            if video_errors:receipt['video_finalization_errors']=video_errors
            save()
        for a in apis:
            if args.attach:
                try:a.command('QUIT')
                except Exception:pass
            a.close()
        for proc in processes:
            if proc.poll() is None:
                proc.terminate()
                try:
                    proc.wait(timeout=5)
                except subprocess.TimeoutExpired:
                    proc.kill();proc.wait()
        for log in logs:
            log.close()


if __name__ == '__main__':
    main()
