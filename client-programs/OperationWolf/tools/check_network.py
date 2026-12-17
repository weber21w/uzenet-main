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
from check import Emulator,ROOT,OUT

def main():
    server=ROOT.parents[1] if (ROOT.parents[1]/'uzenet-room').is_dir() else ROOT.parents[2]/'uzenet-master'
    ap=argparse.ArgumentParser();ap.add_argument('--samples',type=int,default=512);ap.add_argument('--server-root',type=Path,
        default=Path(os.environ.get('UZENET_SERVER_ROOT',str(server))));args=ap.parse_args()
    sdk=Path(os.environ.get('UZEBOX_ROOT',str(ROOT.parents[1])))
    sys.path.insert(0,str(sdk/'tools/CUzeboxEX/tools'))
    from uzenet_local import LocalNetwork
    folder=OUT/'network'/str(time.time_ns())
    network=LocalNetwork(args.server_root,folder,players=2,baud=115200)
    emus=[]
    try:
        network.start()
        for identity in network.identities:
            config=identity['config'];e=Emulator(config.parent,config.read_text());emus.append(e)
            e.api.command('LOAD_ROM WAIT '+str(e.folder/'OPWOLF.UZE'));e.api.frames(500)
            e.write('wolf_test_override',1)
            e.write('wolf_test_inputs',[96,64,4,0,160,64,0,0]);e.api.frames(8)
            e.write('wolf_test_inputs',[96,64,0,0,160,64,0,0]);e.api.frames(4)
            while not e.read('wolf_scene'):e.api.frames(8)
            e.api.frames(8)
        for i,e in enumerate(emus):
            values=[96,64,0,0,160,64,0,0];values[i*4+2]=8
            e.write('wolf_test_inputs',values);e.api.frames(2)
        for e in emus:e.write('wolf_test_inputs',[96,64,0,0,160,64,0,0])
        compatibility=bytes.fromhex(json.loads((OUT/'build.json').read_text())['gameplay_compatibility'])
        namespace_checked=set()
        last=None;deadline=time.monotonic()+50
        while time.monotonic()<deadline:
            for e in emus:e.api.frames(1)
            states=[(e.read('wolf_net_state'),e.read('wolf_net_error'),e.read('wolf_net_frame',2)) for e in emus]
            for i,e in enumerate(emus):
                if i not in namespace_checked and states[i][0] in (1,2,3):
                    address=next(v for k,v in e.sym.items() if k=='request' or k.startswith('request.'))
                    request=e.api.memory('SRAM',address,25)
                    assert request[3:11]==b'OWSTAGE1' and request[11:15]==compatibility,'Stale gameplay namespace in assembly adapter'
                    namespace_checked.add(i)
            key=tuple(s[:2] for s in states)
            if key!=last:print('Network states:',states,flush=True);last=key
            if any(s[0]==6 for s in states):
                raise AssertionError({'states':states,
                    'replies':[list(e.api.memory('SRAM',e.sym['wolf_serial'],28)) for e in emus],
                    'serial':[e.api.command('SERIAL_STATUS') for e in emus],
                    'esp':[e.api.command('ESP_STATUS') for e in emus]})
            if all(s[2]>=8 for s in states):break
            time.sleep(.005)
        else:raise AssertionError(('No paired RUN grants',states))
        assert sorted(e.read('wolf_net_local') for e in emus)==[0,1]
        assert len(namespace_checked)==2,'Did not observe both connection namespaces'
        targets={0:bytes([37,23,1,0]),1:bytes([219,111,3,0])}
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
        entries=[next(v for k,v in e.sym.items() if k=='WolfGameSample' or k.startswith('WolfGameSample.')) for e in emus]
        render_before=[{key:e.read(key,2) for key in ('wolf_fields','wolf_presented','wolf_late_draws')} for e in emus]
        history=[{},{}];compared=set()
        for step in range(args.samples):
            for i,e in enumerate(emus):
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}')
            for i,e in enumerate(emus):
                e.api.wait();frame=e.read('wolf_net_frame',2)
                e.api.command('STEP_OUT');e.api.wait()
                state=e.api.memory('SRAM',e.sym['wolf_game'],size);history[i][frame]=state
                assert e.read('wolf_net_error')==0
                if frame in history[1-i]:
                    assert state==history[1-i][frame],('Gameplay desync',frame)
                    compared.add(frame)
            if step%128==0:print('Native lockstep states compared:',len(compared),flush=True)
        assert len(compared)>=args.samples-12,len(compared)
        report={'status':'passed','scope':'Native first-stage combat lockstep; source accuracy tested separately',
                'actual_avr_instances':2,'identity':'real private test database',
                'uze_sha256':hashlib.sha256((emus[0].folder/'OPWOLF.UZE').read_bytes()).hexdigest(),
                'emulator_sha256':hashlib.sha256(emus[0].exe.read_bytes()).hexdigest(),
                'room':'real loopback TLS/authenticated UDP','lossless_aim_and_buttons':list(want),
                'gameplay_compatibility_checked':compatibility.hex(),
                'network_frames':[e.read('wolf_net_frame',2) for e in emus],
                'seats':[e.read('wolf_net_local') for e in emus],
                'controller_ports':[e.read('wolf_net_port') for e in emus],
                'uart_faults':[e.read('uart_rx_faults') for e in emus],
                'completed_gameplay_states_compared':len(compared),'bytes_compared_per_game_state':size}
        render=[]
        for e,before in zip(emus,render_before):
            delta={key:(e.read(key,2)-value)&65535 for key,value in before.items()}
            render.append(delta)
            assert delta['wolf_late_draws']==0,('Online render deadline',delta)
            assert abs(2*delta['wolf_presented']-delta['wolf_fields'])<=2,('Online 30 fps',delta)
        report['online_combat_render_windows']=render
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
        for i,e in enumerate(emus):e.api.screenshot(folder/f'player-{i+1}.png')
        # Seed a completed round at a committed tick on each console. The
        # confirmed Start event must reset both to an identical new round.
        for e in emus:
            for offset,value in ((0x40,2),(0x1f4,1)):
                e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            values=bytearray([120,72,0,0,160,72,0,0]);port=e.read('wolf_net_port')
            values[port*4:port*4+4]=bytes([37,23,4 if e.read('wolf_net_local')==0 else 0,0])
            e.write('wolf_test_inputs',values)
        restarted=[{},{}];restart_matches=set()
        for _ in range(32):
            for i,e in enumerate(emus):e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}')
            for i,e in enumerate(emus):
                e.api.wait();frame=e.read('wolf_net_frame',2);e.api.command('STEP_OUT');e.api.wait()
                state=e.api.memory('SRAM',e.sym['wolf_game'],size)
                if int.from_bytes(state[0x580:0x582],'little')<64 and state[0x40]==0:
                    restarted[i][frame]=state
                    if frame in restarted[1-i]:
                        assert state==restarted[1-i][frame],('Restart desync',frame)
                        restart_matches.add(frame)
        assert len(restart_matches)>=8,restart_matches
        report['confirmed_restart_fixture_state_matches']=len(restart_matches)
        campaign=[]
        def matched_steps(count,desired=None):
            histories=[{},{}];matched=set()
            for _ in range(count):
                for i,e in enumerate(emus):e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}')
                for i,e in enumerate(emus):
                    e.api.wait();frame=e.read('wolf_net_frame',2);e.api.command('STEP_OUT');e.api.wait()
                    state=e.api.memory('SRAM',e.sym['wolf_game'],size)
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
                e.api.command('STEP_INTO');e.api.command(f'RUN_TO {entries[i]//2}');e.api.wait();e.api.command('STEP_OUT');e.api.wait()
            raise AssertionError('Could not align campaign fixture grants')
        def campaign_input(start):
            for e in emus:
                values=bytearray([120,72,0,0,160,72,0,0]);port=e.read('wolf_net_port')
                values[port*4:port*4+4]=bytes([120,72,4 if start and e.read('wolf_net_local')==0 else 0,0])
                e.write('wolf_test_inputs',values)
        for stage in range(5):
            campaign_input(False);matched_steps(12);align_states()
            for e in emus:
                assert e.api.memory('SRAM',e.sym['wolf_game']+0x102,1)==bytes([stage])
                for offset,value in ((0x40,1),(0x1f4,1),(0x14c,4)):
                    e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
            campaign_input(True);matches=matched_steps(32,stage+1)
            assert len(matches)>=8,('Mission advance did not synchronize',stage,len(matches))
            campaign.append({'from_stage':stage,'to_stage':stage+1,'matching_states':len(matches)})
            print('Uzenet campaign advanced to mission',stage+2,'with',len(matches),'matching states',flush=True)
        campaign_input(False);matched_steps(12);align_states()
        for e in emus:
            for offset,value in ((0x40,1),(0x1f4,1),(0x14e,4)):
                e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+offset)&4095} {value}')
        campaign_input(True);matches=matched_steps(32,0)
        assert len(matches)>=8,('Campaign replay did not synchronize',len(matches))
        report['scope']='Six-mission native combat and confirmed campaign transitions; source accuracy checked separately'
        report['campaign_transitions']=campaign
        report['completed_campaign_replay_state_matches']=len(matches)
        # Debug commands travel through the same four-byte confirmed inputs.
        campaign_input(False);matched_steps(12);align_states()
        for e in emus:
            port=e.read('wolf_net_port');values=[120,72,0,0,160,72,0,0]
            values[port*4+2]=32 if e.read('wolf_net_local')==0 else 0
            e.write('wolf_test_inputs',values)
        matches=matched_steps(32,1);assert len(matches)>=8,'Confirmed Y did not advance both peers'
        campaign_input(False);matched_steps(12);align_states()
        from check_game import Game
        for e in emus:
            e.api.command(f'WRITE_MEM SRAM {(e.sym["wolf_game"]+Game.damage.offset)&4095} 10 14')
            port=e.read('wolf_net_port');values=[120,72,0,0,160,72,0,0]
            values[port*4+2]=16 if e.read('wolf_net_local')==1 else 0
            e.write('wolf_test_inputs',values)
        matched_steps(32,1)
        for e in emus:assert e.api.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)==b'\0\0','Confirmed X did not heal both players'
        report['confirmed_debug_advance_and_refill']=True
        # Leave one console paused: after its delayed input is exhausted the
        # other must keep rendering while its synchronized state stops.
        emus[1].api.frames(20);held=emus[1].read('wolf_net_frame',2)
        frozen=emus[1].api.memory('SRAM',emus[1].sym['wolf_game'],size)
        emus[1].api.frames(40)
        assert emus[1].read('wolf_net_frame',2)==held,'Invented a remote input'
        assert emus[1].api.memory('SRAM',emus[1].sym['wolf_game'],size)==frozen,'Advanced combat without remote input'
        assert emus[1].read('wolf_net_error')==0
        report['missing_remote_input_stalls_simulation']=True
        for e in emus:
            controller=e.read('wolf_net_port');values=[96,64,0,0,160,64,0,0];values[controller*4+2]=8
            e.write('wolf_test_inputs',values);e.api.frames(2)
            assert e.read('wolf_net_state')==0 and e.read('wolf_net_error')==0
        report['leave_discards_pending_exchange']=True
        (OUT/'network-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
    finally:
        for e in emus:e.close()
        network.stop()
if __name__=='__main__':main()
