"""Two actual AVR instances through private Uzenet Identity/Room TLS/UDP.

Uses temporary test identities and loopback services. No production accounts.
"""
import argparse
import hashlib
import json
import os
from pathlib import Path
import sys
import time
import subprocess
from check import Emulator,ROOT,OUT,skip_presentation
from game_state import Game

def close_and_rejoin(emus,report):
    reusable=[]
    for index,e in enumerate(emus):
        controller=e.read('wolf_net_port');values=[96,64,0,0,160,64,0,0];values[controller*4+2]=64
        e.write('wolf_test_inputs',values)
        for _ in range(240):
            e.api.frames(1)
            if e.read('wolf_net_state')==0:break
        assert e.read('wolf_net_state')==0 and e.read('wolf_net_error')==0
        reusable.append(bool(e.read('um_session_reusable')))
        # The first console initiates a healthy close. The other may already
        # have processed the peer-left error and taken cold recovery.
        if index==0:assert reusable[-1],'Initiating room close did not return a reusable session'
        values[controller*4+2]=0;e.write('wolf_test_inputs',values);e.api.frames(2)
    report['leave_discards_pending_exchange']=True
    for e in emus:
        controller=e.read('wolf_net_port');values=[96,64,0,0,160,64,0,0];values[controller*4+2]=64
        e.write('wolf_test_inputs',values);e.api.frames(2)
        assert e.read('um_session_reusable')==0
        values[controller*4+2]=0;e.write('wolf_test_inputs',values)
    for e in emus:e.api.command('RESUME')
    deadline=time.monotonic()+90
    while time.monotonic()<deadline:
        assert all(e.read('wolf_net_error')==0 for e in emus)
        if all(e.read('wolf_net_frame',2)>=8 for e in emus):break
        time.sleep(.01)
    else:raise AssertionError('Warm rejoin did not grant both peers new inputs')
    for e in emus:e.api.command('PAUSE')
    report['cancel_reused_entered_session']=reusable
    report['clean_room_cancel_and_warm_rejoin']=True

def main():
    sdk=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
    pinned=ROOT/'build/audit/server-source'
    server=Path(os.environ.get('UZENET_SERVER_ROOT',str(pinned if pinned.is_dir() else
        sdk if (sdk/'uzenet-room').is_dir() else sdk.parent/'uzenet-main')))
    ap=argparse.ArgumentParser();ap.add_argument('--scenery-only',action='store_true');ap.add_argument('--mouse-ports',type=int,nargs=2,default=(0,0),help='Virtual physical mouse mask on each console');ap.add_argument('--local-ports',type=int,nargs=2,default=(0,1),choices=(0,1));ap.add_argument('--physical-fields',type=int,default=0,help='Measure actual controller polling during online combat');ap.add_argument('--game-over-only',action='store_true',help='Probe terminal cards and local menus after the initial combat/cadence checks');ap.add_argument('--samples',type=int,default=512);ap.add_argument('--transport-only',action='store_true',help='Check native combat grants, cadence, cancellation and rejoin without repeating campaign fixtures');ap.add_argument('--entry-baud',type=int,choices=(9600,115200),default=9600);ap.add_argument('--legacy-link',action='store_true',help='Test the earlier autoconnect passthrough profile instead of the current held UNTool link');ap.add_argument('--from-stage',type=int,default=0);ap.add_argument('--output',default='network-checks.json');ap.add_argument('--server-root',type=Path,
        default=Path(os.environ.get('UZENET_SERVER_ROOT',str(server))));args=ap.parse_args()
    sys.path.insert(0,str(sdk/'tools/CUzeboxEX/tools'))
    from uzenet_local import LocalNetwork
    folder=OUT/'network'/str(time.time_ns())
    network=LocalNetwork(args.server_root,folder,players=2,baud=args.entry_baud)
    emus=[]
    try:
        network.start()
        for index,identity in enumerate(network.identities):
            config=identity['config'];settings=config.read_text()
            if not args.legacy_link:
                # UNTool's current saved link remains held until PA7 entry.
                # Legacy autoconnect can flood a 9600-baud cold probe with
                # stock +IPD beacons before custom-mode framing begins.
                settings=settings.replace('EspAtTranslinkEnabled="1"','EspAtTranslinkEnabled="0"')
                values={'EspAtUzenetLinkEnabled':1,'EspAtUzenetLinkKind':3,
                        'EspAtUzenetLinkHost':'localhost','EspAtUzenetLinkPort':network.room_port,
                        'EspAtUzenetLinkAuth':3,'EspAtUzenetLinkPki':index,'EspAtUzenetLinkCa':index}
                settings+='\n'+''.join(f'{k}="{v}"\n'for k,v in values.items())
            for port in range(2):
                if args.mouse_ports[index]&(1<<port):
                    settings+=f'\nTapSlotVdev{port}_0={port}\nVDevUsed{port}=1\nVDevType{port}=2\nVDevLow16{port}=32768\nVDevHigh16{port}=0\n'
            e=Emulator(config.parent,settings,realtime=True);emus.append(e)
            e.api.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));e.api.frames(180)
            assert e.read('video_ready') and not e.read('wolf_error'),'Network fixture assets not ready'
            e.write('wolf_test_override',1)
            e.write('wolf_test_inputs',[96,64,0,0,160,64,0,0])
        # Select UZENET explicitly, then configure each local device before
        # either console opens its Room session. These are absolute fixtures.
        def local_input(index,button,profile=2):
            values=[96,64,0,0,160,64,0,0];port=args.local_ports[index];values[port*4+2]=button;values[port*4+3]=profile
            emus[index].write('wolf_test_inputs',values)
        for i,e in enumerate(emus):
            for _ in range(2):
                local_input(i,8);e.api.frames(4);local_input(i,0);e.api.frames(4)
            local_input(i,4);e.api.frames(8);local_input(i,0);e.api.frames(4)
            assert e.read('wolf_net_state')==0 and e.api.memory('SRAM',e.sym['old_dirty'],1)==bytes([36])
        for profiles in ((1,6),(4,3)):
            for i,e in enumerate(emus):
                local_input(i,0,profiles[i]);e.api.frames(8)
                page='wolf_hud1'if e.read('wolf_hud_front')else 'wolf_hud0'
                assert e.api.memory('SRAM',e.sym[page]+3,5)==bytes([29,26,15,15,14])
                assert e.api.memory('SRAM',e.sym[page]+9,1)==bytes([1+profiles[i]])
                assert not e.read('wolf_ticks',2)and not e.read('wolf_net_state')
        for i,e in enumerate(emus):
            local_input(i,4,(4,3)[i]);e.api.frames(4);local_input(i,0,(4,3)[i])
        compatibility=bytes.fromhex(json.loads((OUT/'build.json').read_text())['gameplay_compatibility'])
        namespace_checked=set()
        last=None;deadline=time.monotonic()+240
        # The real TLS server continues on wall time. Keep the slow 9600-baud
        # entry running continuously so debugger pauses cannot accumulate a
        # stock-beacon backlog faster than the emulated UART can drain it.
        for e in emus:e.api.command('RESUME')
        while time.monotonic()<deadline:
            states=[(e.read('wolf_net_state'),e.read('wolf_net_error'),e.read('wolf_net_frame',2)) for e in emus]
            for i,e in enumerate(emus):
                if i not in namespace_checked and states[i][0] in (1,2,3):
                    address=next(v for k,v in e.sym.items() if k=='request' or k.startswith('request.'))
                    request=e.api.memory('SRAM',address,25)
                    if request[2]==1:
                        assert request[3:11]==b'OWSTAGE1' and request[11:15]==compatibility,'Stale gameplay namespace in assembly adapter'
                        namespace_checked.add(i)
            phases=[e.api.memory('SRAM',e.sym['wolf_serial']+34,1)[0] for e in emus]
            key=tuple(s[:2] for s in states)+tuple(phases)
            if key!=last:print('Network states:',states,'transport',phases,flush=True);last=key
            if any(s[0]==6 for s in states):
                raise AssertionError({'states':states,
                    'replies':[list(e.api.memory('SRAM',e.sym['wolf_serial'],28)) for e in emus],
                    'serial':[e.api.command('SERIAL_STATUS') for e in emus],
                    'esp':[e.api.command('ESP_STATUS') for e in emus]})
            if all(s[2]>=8 for s in states):break
            time.sleep(.01)
        else:raise AssertionError(('No paired RUN grants',states))
        for e in emus:e.api.command('PAUSE')
        assert all(e.read('wolf_coproc_mode')==4 for e in emus),'Uzenet must suspend enhanced audio'
        assert sorted(e.read('wolf_net_local') for e in emus)==[0,1]
        assert len(namespace_checked)==2,'Did not observe both connection namespaces'
        def card(e):return 0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]
        assert all(card(e)==1 and not e.read('wolf_ticks',2)for e in emus),'Pairing did not reach both intros'
        profiles=[0,0]
        for i,e in enumerate(emus):profiles[e.read('wolf_net_local')]=(4,3)[i]
        for e in emus:
            values=e.api.memory('SRAM',e.sym['wolf_inputs'],8)
            assert [values[3],values[7]]==profiles,'Setup speed metadata lost during pairing'
        # Only a confirmed debug X bypasses presentation into battle.
        for e in emus:
            values=[96,64,0,0,160,64,0,0];values[e.read('wolf_net_port')*4+2]=16 if e.read('wolf_net_local')==0 else 0
            e.write('wolf_test_inputs',values)
        for _ in range(300):
            for e in emus:e.api.frames(1)
            if all(e.read('wolf_scene')==1 for e in emus):break
        else:raise AssertionError('Confirmed intro bypass did not reach both peers')
        targets={0:bytes([37,23,1,2]),1:bytes([219,111,3,6])}
        for e in emus:
            seat=e.read('wolf_net_local');controller=e.read('wolf_net_port')
            values=bytearray([96,64,0,0,160,64,0,0]);values[controller*4:controller*4+4]=targets[seat]
            e.write('wolf_test_inputs',values)
        deadline=time.monotonic()+20
        want=targets[0]+targets[1]
        while time.monotonic()<deadline:
            for e in emus:e.api.frames(1)
            values=[e.api.memory('SRAM',e.sym['wolf_inputs'],8) for e in emus]
            if values==[want,want]:break
            time.sleep(.005)
        else:raise AssertionError(('Aim inputs disagree',values))
        deadline=time.monotonic()+30
        while min(e.read('wolf_net_frame',2) for e in emus)<128:
            assert time.monotonic()<deadline,'128 paired grants timed out'
            for e in emus:
                e.api.frames(1)
                assert e.read('wolf_net_error')==0
                assert e.api.memory('SRAM',e.sym['wolf_inputs'],8)==want
            time.sleep(.005)
        for e in emus:
            assert e.read('uart_rx_faults')==0
            assert e.read('video_misses')==0
        # Stop at completed native gameplay calls, rather than sampling RAM
        # halfway through a tick at an arbitrary video-field boundary.
        size=next(int(fields[1],16) for line in subprocess.check_output(['avr-nm','-S',str(OUT/'OPWOLF.elf')],text=True).splitlines()
                  if len(fields:=line.split())==4 and fields[-1]=='wolf_game')
        entries=[e.sym['play_sample'] for e in emus]
        # A cutscene loader can tail-jump through shared AVR prologues. Stop
        # at the actual CALL return PC rather than a debugger stack heuristic.
        returns=set();step_returns=set()
        for line in subprocess.check_output(['avr-objdump','-d',str(OUT/'OPWOLF.elf')],text=True).splitlines():
            if '<play_sample>'in line and ('\tcall\t'in line or '\trcall\t'in line):
                address=int(line.split(':',1)[0],16);returns.add((address+(2 if '\trcall\t'in line else 4))//2)
            if '<WolfNetStep>'in line and ('\tcall\t'in line or '\trcall\t'in line):
                address=int(line.split(':',1)[0],16);step_returns.add((address+(2 if '\trcall\t'in line else 4))//2)
        assert returns and len(step_returns)==2, (returns,step_returns)
        def called_return(e,valid):
            sp=e.api.command('READ_REGS')['sp'];stack=e.api.memory('SRAM',sp+1,2)
            target={int.from_bytes(stack,order)for order in ('big','little')}&valid
            assert len(target)==1,('Call return PC',list(stack),valid)
            return target.pop()
        def finish_sample(e):
            sp=e.api.command('READ_REGS')['sp'];stack=e.api.memory('SRAM',sp+1,2)
            candidates={int.from_bytes(stack,order)for order in ('big','little')}
            target=candidates&returns;assert len(target)==1,('Grant return PC',list(stack),returns)
            e.api.command(f'RUN_TO {target.pop()}')
            try:
                e.api.wait()
                # Flush the just-submitted controller packet through the
                # emulated UART/ESP before pausing this peer. The next
                # WolfNetStep entry is still before the next game update.
                e.api.command(f'RUN_TO {e.sym["WolfNetStep"]//2}');e.api.wait()
                # The post-step submission call is now the first entry.
                # Complete it, then stop at the ordinary next-field entry.
                # Pausing before submission can strand the other peer.
                if called_return(e,step_returns)==max(step_returns):
                    e.api.command(f'RUN_TO {max(step_returns)}');e.api.wait()
                    e.api.command(f'RUN_TO {e.sym["WolfNetStep"]//2}');e.api.wait()
                    assert called_return(e,step_returns)==min(step_returns)
            except TimeoutError:
                e.api.command('STEP_INTO');e.api.wait()
                print('Timed-out grant diagnostic',e.api.command('GET_STATE'),e.api.command('READ_REGS'),
                      'scene',e.read('wolf_scene'),'card',list(e.api.memory('SRAM',e.sym['old_dirty'],8)),
                      'net',e.read('wolf_net_state'),'error',e.read('wolf_net_error'),'game',list(e.api.memory('SRAM',e.sym['wolf_game']+0x102,4)),flush=True)
                raise
        render_before=[{key:e.read(key,2) for key in ('wolf_fields','wolf_presented','wolf_late_draws')} for e in emus]
        history=[{},{}];compared=set()
        for step in range(args.samples):
            for i,e in enumerate(emus):
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}')
            for i,e in enumerate(emus):
                e.api.wait();frame=e.read('wolf_net_frame',2)
                finish_sample(e)
                state=e.api.memory('SRAM',e.sym['wolf_game'],size);history[i][frame]=state
                assert e.read('wolf_net_error')==0
                if frame in history[1-i]:
                    assert state==history[1-i][frame],('Gameplay desync',frame)
                    compared.add(frame)
            if step%128==0:print('Native lockstep states compared:',len(compared),flush=True)
        assert len(compared)>=args.samples-12,len(compared)
        print('Completed native combat comparisons:',len(compared),flush=True)
        report={'status':'passed','scope':'Native first-stage combat lockstep; source accuracy tested separately',
                'actual_avr_instances':2,'entry_baud':args.entry_baud,'saved_link_profile':'legacy-autoconnect'if args.legacy_link else 'UNTool-held','identity':'real private test database',
                'uze_sha256':hashlib.sha256((emus[0].folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'emulator_sha256':hashlib.sha256(emus[0].exe.read_bytes()).hexdigest(),
                'room':'real loopback TLS/authenticated UDP','lossless_aim_and_buttons':list(want),
                'gameplay_compatibility_checked':compatibility.hex(),
                'network_frames':[e.read('wolf_net_frame',2) for e in emus],
                'seats':[e.read('wolf_net_local') for e in emus],
                'controller_ports':[e.read('wolf_net_port') for e in emus],
                'uart_faults':[e.read('uart_rx_faults') for e in emus],
                'completed_gameplay_states_compared':len(compared),'bytes_compared_per_game_state':size}
        revision=subprocess.run(['git','-C',str(args.server_root),'rev-parse','HEAD'],capture_output=True,text=True)
        relay_header=(args.server_root/'custom-firmware/include/un_relay.h').read_text()
        report['server']={'source':str(args.server_root),'commit':revision.stdout.strip()if revision.returncode==0 else None,
                          'udp_protocol':'UV3'if 'uv3_is_packet' in relay_header else 'UNR2'}
        render=[]
        for e,before in zip(emus,render_before):
            delta={key:(e.read(key,2)-value)&65535 for key,value in before.items()}
            render.append(delta)
            assert delta['wolf_late_draws']==0,('Online render deadline',delta)
            assert abs(2*delta['wolf_presented']-delta['wolf_fields'])<=2,('Online 30 fps',delta)
        report['online_combat_render_windows']=render
        def matched_steps(count,desired=None):
            histories=[{},{}];matched=set()
            for _ in range(count):
                for i,e in enumerate(emus):e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}')
                for i,e in enumerate(emus):
                    e.api.wait();frame=e.read('wolf_net_frame',2);finish_sample(e)
                    state=e.api.memory('SRAM',e.sym['wolf_game'],size)
                    scene=e.read('wolf_scene');presentation=bytes([scene])+(e.api.memory('SRAM',e.sym['old_dirty'],8)if not scene else bytes(8))
                    state+=presentation
                    assert not e.read('wolf_net_error') and not e.read('uart_rx_faults'),('Network campaign error',desired)
                    if desired is None or state[0x102]==desired:
                        histories[i][frame]=state
                        if frame in histories[1-i]:
                            assert state==histories[1-i][frame],('Campaign desync',desired,frame,[(hex(j),x,y) for j,(x,y) in enumerate(zip(state,histories[1-i][frame])) if x!=y][:30])
                            matched.add(frame)
            return matched
        def align_states():
            for _ in range(16):
                frames=[e.read('wolf_net_frame',2) for e in emus]
                if frames[0]==frames[1]:
                    states=[e.api.memory('SRAM',e.sym['wolf_game'],size) for e in emus]
                    assert states[0]==states[1],('Unaligned campaign fixture state',frames)
                    return
                i=0 if frames[0]<frames[1] else 1;e=emus[i]
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}');e.api.wait();finish_sample(e)
            raise AssertionError('Could not align campaign fixture grants')
        if args.physical_fields:
            for e,entry in zip(emus,entries):
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entry//2}')
            for e in emus:e.api.wait();finish_sample(e)
            align_states()
            from check_network_mouse import run_window
            report['physical_mouse_workload']=run_window(emus,args.mouse_ports,args.physical_fields,matched_steps,align_states)
            if tuple(args.mouse_ports)==(2,1) and tuple(args.local_ports)==(1,0):
                # Repeat later in combat with the same strict live gates.
                report['physical_mouse_repeat_workload']=run_window(emus,args.mouse_ports,args.physical_fields,matched_steps,align_states)
            report['scope']='Native online controller polling and visible cadence; initial absolute-input/debug and resource fixtures are declared in the workload'
            (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return
        # Observe the bank latched for each actual display, rather than a
        # foreground flip counter sampled on either side of vertical blank.
        banks=[None,None];events=[[],[]]
        for field in range(240):
            for i,e in enumerate(emus):
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {e.sym["WolfVideo"]//2}');e.api.wait()
                bank=e.read('video_bank')
                if banks[i] is not None and bank!=banks[i]:events[i].append(field)
                banks[i]=bank
        for times in events:
            assert len(times)>=118 and {y-x for x,y in zip(times,times[1:])}=={2},('Online visible cadence',times)
        report['online_visible_cadence']={'fields_per_console':240,'picture_intervals_fields':2,'pictures_per_console':list(map(len,events))}
        print('Online two-field picture cadence passed',flush=True)
        for i,e in enumerate(emus):e.api.screenshot(folder/f'player-{i+1}.png')
        # Leave one console paused: after its delayed input is exhausted the
        # other must keep rendering while its synchronized state stops.
        emus[1].api.frames(20);held=emus[1].read('wolf_net_frame',2)
        frozen=emus[1].api.memory('SRAM',emus[1].sym['wolf_game'],size)
        emus[1].api.frames(40)
        assert emus[1].read('wolf_net_frame',2)==held,'Invented a remote input'
        assert emus[1].api.memory('SRAM',emus[1].sym['wolf_game'],size)==frozen,'Advanced combat without remote input'
        assert emus[1].read('wolf_net_error')==0
        report['missing_remote_input_stalls_simulation']=True
        # Restore both clocks before later breakpoint-driven comparisons.
        # Waiting for one peer's next grant while the other remains paused
        # can exhaust the delay queue and deadlock the debugger itself.
        resume_frame=max(e.read('wolf_net_frame',2)for e in emus)+16
        for e in emus:e.api.command('RESUME')
        deadline=time.monotonic()+20
        while min(e.read('wolf_net_frame',2)for e in emus)<resume_frame:
            assert time.monotonic()<deadline,'Peers did not resume after missing-input fixture'
            assert all(not e.read('wolf_net_error')for e in emus)
            time.sleep(.01)
        for e in emus:e.api.command('PAUSE')
        if args.transport_only:
            close_and_rejoin(emus,report)
            report['scope']='Native first-stage combat lockstep, visible cadence and session lifecycle; campaign transitions not exercised in this run'
            (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return
        def campaign_input(start):
            for e in emus:
                values=bytearray([120,72,0,0,160,72,0,0]);port=e.read('wolf_net_port')
                values[port*4:port*4+4]=bytes([120,72,4 if start and e.read('wolf_net_local')==0 else 0,0])
                e.write('wolf_test_inputs',values)
        def terminal_chooser():
            # Actual terminal-card route closes the Room before the local chooser.
            for e in emus:
                for offset,value in ((0x40,2),(0x1f4,1),(0x108,1),(0x118,5)):
                    e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            campaign_input(False);matched_steps(8)
            assert all(card(e)==26 for e in emus)
            campaign_input(True);matched_steps(8)
            campaign_input(False);matched_steps(8)
            assert all(card(e)==31 for e in emus)
            campaign_input(True);matched_steps(8)
            campaign_input(False);matched_steps(8)
            assert all(card(e)==32 for e in emus)
            print('Both peers reached Game Over; closing to local menus',flush=True)
            campaign_input(True)
            for e in emus:e.api.command('RESUME')
            deadline=time.monotonic()+60
            while time.monotonic()<deadline:
                if all(e.read('wolf_net_state')==0 and card(e)==0 and e.read('video_ready')for e in emus):break
                time.sleep(.02)
            else:raise AssertionError(('Game over did not release both choosers',[(card(e),e.read('wolf_net_state'))for e in emus]))
            for e in emus:e.api.command('PAUSE')
            report['online_game_over_closes_room_and_returns_local_chooser']=True
            # Both newly local choosers accept their physical owner's menu input.
            from check import choose_mode
            for e in emus:
                port=e.read('wolf_net_port');e.write('wolf_test_inputs',[120,72,0,0,160,72,0,0]);e.api.frames(4)
                choose_mode(e,0,port)
                assert card(e)==36 and e.read('wolf_players')==(1<<port) and not e.read('wolf_net_state')
            report['post_online_game_over_local_setup_usable']=True
        # Scanout observation can leave the peers on adjacent grants.
        # Finish a confirmed update on each and align before mutating state.
        for e,entry in zip(emus,entries):
            e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entry//2}')
        for e in emus:
            e.api.wait();finish_sample(e)
        align_states()
        if args.game_over_only:
            terminal_chooser()
            report['scope']='Native combat/cadence and actual online terminal-card route; campaign handoffs not exercised'
            (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return
        # Seed a completed round at a committed tick on each console. The
        # confirmed Start event must reset both to an identical new round.
        for e in emus:
            for offset,value in ((0x40,2),(0x1f4,1)):
                e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            values=bytearray([120,72,0,0,160,72,0,0]);port=e.read('wolf_net_port')
            values[port*4:port*4+4]=bytes([37,23,4 if e.read('wolf_net_local')==0 else 0,0])
            e.write('wolf_test_inputs',values)
        # Use fresh confirmed Start presses through retry map/briefing/supply
        # cards rather than waiting at a gameplay breakpoint during a cutscene.
        def advance_cards(stage):
            seen=[]
            for _ in range(12):
                campaign_input(False);matched_steps(8)
                seen.append([0 if e.read('wolf_scene')else e.api.memory('SRAM',e.sym['old_dirty'],1)[0]for e in emus])
                print('Confirmed presentation',stage,seen[-1],flush=True)
                campaign_input(True)
                # A confirmed Start can enter a blocking SD stage load.
                # Keep both clocks running across it: stopping the faster
                # peer at play_sample can exhaust the slower peer's grants
                # before it can reach that debugger rendezvous. Rejoin can
                # change their loader phases. This is an observer boundary,
                # not a relaxation of state comparisons or picture budgets.
                before=[e.read('wolf_net_frame',2)for e in emus]
                for e in emus:e.api.command('RESUME')
                deadline=time.monotonic()+60
                while True:
                    assert all(not e.read('wolf_net_error')and not e.read('uart_rx_faults')for e in emus),'Network error across presentation load'
                    if all(((e.read('wolf_net_frame',2)-start)&65535)>=8 and e.read('video_ready')for e,start in zip(emus,before)):break
                    assert time.monotonic()<deadline,'Both peers did not complete presentation loading'
                    time.sleep(.005)
                for e in emus:e.api.command('PAUSE')
                if all(e.read('wolf_scene')and e.api.memory('SRAM',e.sym['wolf_game']+0x102,1)==bytes([stage])for e in emus):
                    campaign_input(False);matches=matched_steps(24,stage)
                    assert len(matches)>=8,('Too few matching states after presentation',stage)
                    return matches,seen
            raise AssertionError(('Presentation did not advance',stage,seen))
        restart_matches,retry_cards=advance_cards(0)
        report['confirmed_restart_fixture_state_matches']=len(restart_matches)
        report['confirmed_retry_presentation']=retry_cards
        campaign=[]
        # Pause is a confirmed gameplay command. Grants, input, audio and
        # rendering continue while the complete simulation (including its
        # uncommitted halfstep) stays frozen. Either seat may resume it.
        campaign_input(False);matched_steps(12);align_states()
        def seat_buttons(seat,buttons):
            for e in emus:
                values=[120,72,0,0,160,72,0,0]
                values[e.read('wolf_net_port')*4+2]=buttons if e.read('wolf_net_local')==seat else 0
                e.write('wolf_test_inputs',values)
        seat_buttons(0,4);matched_steps(16)
        assert all(e.api.memory('SRAM',e.sym['wolf_game']+8,1)==b'\1'for e in emus),'Confirmed pause did not reach both peers'
        frozen=[e.api.memory('SRAM',e.sym['wolf_game'],size)for e in emus]
        seat_buttons(0,3);matched_steps(24)
        assert [e.api.memory('SRAM',e.sym['wolf_game'],size)for e in emus]==frozen,'Online pause advanced the simulation'
        seat_buttons(1,4);matched_steps(16)
        assert all(e.api.memory('SRAM',e.sym['wolf_game']+8,1)==b'\0'for e in emus),'Other peer could not resume'
        report['confirmed_pause_freezes_pending_state_and_other_seat_resumes']=True
        # Cosmetic scenery uses the same admitted weapon events on both peers.
        # Align a known glass pane under both sights, then use real confirmed
        # fire inputs. Health/ammo seeds are an explicit controlled fixture.
        campaign_input(False);matched_steps(12);align_states()
        from check_campaign_avr import put
        for e in emus:
            put(e,0x103,(348).to_bytes(2,'little'));put(e,0x105,[0]);put(e,Game.damage.offset,[0,0])
            put(e,0x116,[0x99,0,9]);put(e,Game.second_weapon.offset,[0x99,9,9])
            values=[120,56,0,0,120,56,0,0];values[e.read('wolf_net_port')*4+2]=1
            e.write('wolf_test_inputs',values)
        assert len(matched_steps(96))>=80
        campaign_input(False);matched_steps(12);align_states()
        panes=[b''.join(e.api.memory('SPIRAM',(y<<9)+320+114,6)for y in range(32,40))for e in emus]
        assert panes[0]==panes[1],'Confirmed shots produced unequal scenery'
        assert all(panes[0][row*6+1:row*6+5]==bytes(4)for row in range(1,7)),'Confirmed shots did not break the glass'
        report['confirmed_weapon_scenery_pixels_match']=True
        if args.scenery_only:
            report['scope']='Native online combat, synchronized scenery pixels, pause and actual retry route; other campaign checks run separately'
            (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2));return
        for stage in range(args.from_stage):
            campaign_input(False);matched_steps(8)
            for e in emus:
                values=[120,72,0,0,160,72,0,0];values[e.read('wolf_net_port')*4+2]=32 if e.read('wolf_net_local')==0 else 0;e.write('wolf_test_inputs',values)
            matched_steps(16,stage+1)
        for stage in range(args.from_stage,5):
            campaign_input(False);matched_steps(12);align_states()
            for e in emus:
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x102,1)==bytes([stage])
                for offset,value in ((0x5b,1),(0x40,1),(0x1f4,1),(0x14c,4),(0x105,11),(0x106,5)):
                    e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
                e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+Game.damage.offset)&4095} 11 27')
            matches,cards=advance_cards(stage+1)
            assert len(matches)>=8,('Mission advance did not synchronize',stage,len(matches))
            for e in emus:
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x105,2)==bytes(2),'Online stage did not start with full life'
                assert e.api.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==bytes(2),'Online stage did not revive both players'
            campaign.append({'from_stage':stage,'to_stage':stage+1,'matching_states':len(matches),'presentation_cards':cards})
            print('Uzenet campaign advanced to mission',stage+2,'with',len(matches),'matching states',flush=True)
        campaign_input(False);matched_steps(12);align_states()
        for e in emus:
            for offset,value in ((0x40,1),(0x1f4,1),(0x14e,4)):
                e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
        matches,cards=advance_cards(0)
        assert len(matches)>=8,('Campaign replay did not synchronize',len(matches))
        report['scope']='Native first-stage combat and confirmed campaign fixtures; source accuracy checked separately'
        report['campaign_handoffs_skipped_via_debug']=args.from_stage
        report['campaign_transitions']=campaign
        report['title_online_selection_and_speed_metadata']=True
        report['local_setup_before_matchmaking']=True
        report['network_profiles_agree_after_pairing']=True
        report['options_settings_do_not_advance_world']=True
        report['options_speed_metadata_before_play']=[[1,6],[4,3]]
        report['full_health_on_campaign_transitions']=args.from_stage==0
        report['completed_campaign_replay_state_matches']=len(matches)
        report['confirmed_ending_and_replay_presentation']=cards
        # Debug commands travel through the same four-byte confirmed inputs.
        campaign_input(False);matched_steps(12);align_states()
        for e in emus:
            port=e.read('wolf_net_port');values=[120,72,0,0,160,72,0,0]
            values[port*4+2]=32 if e.read('wolf_net_local')==0 else 0
            e.write('wolf_test_inputs',values)
        matches=matched_steps(32,1);assert len(matches)>=8,'Confirmed Y did not advance both peers'
        campaign_input(False);matched_steps(12);align_states()
        for e in emus:
            e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+Game.damage.offset)&4095} 10 14')
            port=e.read('wolf_net_port');values=[120,72,0,0,160,72,0,0]
            values[port*4+2]=16 if e.read('wolf_net_local')==1 else 0
            e.write('wolf_test_inputs',values)
        matched_steps(32,1)
        for e in emus:assert e.api.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==b'\0\0','Confirmed X did not heal both players'
        report['confirmed_debug_advance_and_refill']=True
        # Explicit completed-stage fixtures select both SMS ambush variants.
        # Neither this transition test nor the seeded clear is a playthrough.
        ambushes=[]
        for variant in (0,1):
            campaign_input(False);matched_steps(12);align_states()
            for e in emus:
                for offset,value in ((0x102,0),(0x58,1),(0x59,variant),(0x5a,0),(0x5b,0),(0x40,1),(0x1f4,1)):
                    e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            matches,cards=advance_cards(1)
            assert all(e.api.memory('SRAM',e.sym['wolf_game']+0x5a,1)==b'\1'for e in emus)
            assert [35,35]in cards,('Online ambush warning missing',variant,cards)
            campaign_input(False);matched_steps(32);align_states()
            for e in emus:
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x103,2)==bytes(2),'Online ambush camera moved'
                for offset,value in ((0x40,1),(0x1f4,1),(0x108,1),(0x301,0),(0x190,0x56),(0x191,0x34),(0x192,0x12)):
                    e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            returned,return_cards=advance_cards(1)
            for e in emus:
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x5a,2)==b'\0\1'
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x108,1)==b'\0'
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x301,1)==b'\0'
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x190,3)==bytes([0x56,0x34,0x12]),'Ambush awarded normal mission bonus'
            ambushes.append({'variant':variant,'matching_entry_states':len(matches),'warning_cards':cards,
                'matching_return_states':len(returned),'return_cards':return_cards})
        report['confirmed_ambush_variants']=ambushes
        close_and_rejoin(emus,report)
        # Follow normal presentation after rejoin. Debug X bypasses
        # play_sample itself, so it is an unsuitable rendezvous breakpoint
        # while the peers independently finish the cold stage loader.
        advance_cards(0)
        campaign_input(False);matched_steps(12);align_states()
        assert all(e.read('wolf_scene')for e in emus)
        terminal_chooser()
        report['presentation_loads_advanced_with_both_peers_running']=True
        (OUT/args.output).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    except BaseException:
        for i,e in enumerate(emus):
            try:
                print('FAILED PEER',i,'cpu',e.api.command('GET_STATE'),
                 'net',e.read('wolf_net_state'),e.read('wolf_net_error'),e.read('wolf_net_frame',2),
                 'uart_fault_bits',e.read('uart_rx_faults'),
                 'scene',e.read('wolf_scene'),'card',list(e.api.memory('SRAM',e.sym['old_dirty'],10)),
                 'fields',e.read('wolf_fields',2),'last_grant',e.read('last_grant',2),
                 'serial',e.api.command('SERIAL_STATUS'),flush=True)
            except Exception as error:print('Diagnostic failed',repr(error),flush=True)
        raise
    finally:
        for e in emus:e.close()
        network.stop()
if __name__=='__main__':main()
