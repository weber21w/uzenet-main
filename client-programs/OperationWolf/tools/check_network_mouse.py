"""Combined actual AVR controller poller and loopback Uzenet workloads.

Synthetic serial packets exercise the production polling code. These are not
physical Hyperkin tests or unassisted playthroughs. No ROM changes are made.
"""
import argparse
import collections
import concurrent.futures
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import time
from check import ROOT, OUT, put_game as put
from game_state import Game


def packet(motion, buttons):
    # Controller buttons shift LSB first; the mouse motion word shifts MSB first.
    reverse = int(f'{motion:016b}'[::-1], 2)
    return 32768 | buttons | reverse << 16


def run_window(emus, masks, fields, matched_steps, align_states):
    assert fields >= 240 and all(0 <= m <= 3 for m in masks)
    assert all(e.read('wolf_scene') and not e.api.memory('SRAM',e.sym['wolf_game']+0x40,1)[0] for e in emus)
    # One initial refill at an aligned confirmed boundary; original quotas,
    # scripts and weapon timers remain in use. No writes during measurement.
    align_states()
    for e in emus:
        put(e,0x105,[0,0]);put(e,Game.damage.offset,[0,0])
        put(e,0x116,[0x99]);put(e,0x118,[7,7]);put(e,Game.second_weapon.offset,[0x99,7,7])
    owners=[e.read('wolf_net_port')for e in emus]
    def drive(step,grenades=True):
        for i,e in enumerate(emus):
            owner=owners[i]
            commands=[]
            for p in range(2):
                if masks[i]&(1<<p):
                    dx=1 if (step//4+p)%2==0 else 129
                    dy=1 if (step//3+p)%2==0 else 129
                    buttons=(512|(256 if grenades and step%8==i else 0))if p==owner else 0
                    value=packet(dx|(dy<<8),buttons)
                    commands.append(f'PACKET_INPUT {p} {value} 32')
                else:
                    directions=(128 if step%8<4 else 64)|(16 if step%6<3 else 32)
                    value=(1|directions|(256 if grenades and step%8==i else 0))if p==owner else 0
                    commands.append(f'PACKET_INPUT {p} {value} 16')
            e.api.commands(commands)
    # Warm up with fire alone, avoiding the mouse pause/speed/network chord.
    drive(4)
    for e in emus:e.write('wolf_test_override',0)
    # Drain the old absolute/debug inputs before the timed window.
    matched_steps(24)
    def display(e):
        a=e.api;a.command('STEP_INTO');a.command(f'RUN_TO {e.sym["WolfVideo"]//2}');a.wait()
        # All reads observe the same paused scanout boundary. Pipeline them
        # to reduce debugger wall time without advancing any AVR cycles.
        names={'video_bank':1,'wolf_fields':2,'wolf_mouse_ports':1,
               'wolf_test_override':1,'wolf_net_error':1,'wolf_scene':1,'wolf_net_frame':2,'last_grant':2}
        spec=[(k,e.sym[k],n)for k,n in names.items()]
        # un_pad.h phase and checked ATmega un_minimal.h layout offsets.
        spec += [('pad_phase',e.sym['pad'],1),('pending_reply',e.sym['wolf_serial']+39,1),
                 ('tx_remaining',e.sym['wolf_serial']+40,1),
                 ('deferred_commit',e.sym['net_buttons']+1,1)]
        replies=[]
        # This emulator drains eight commands per receive pass. Keep each
        # batch within that bound so trailing reads cannot remain buffered.
        for at in range(0,len(spec),8):
            replies.extend(a.commands([f'READ_MEM SRAM {address&4095} {n}'for _,address,n in spec[at:at+8]]))
        return {k:int.from_bytes(bytes(r['values']),'little')for (k,_,_),r in zip(spec,replies)}
    keys=('wolf_fields','wolf_presented','wolf_late_draws','wolf_audio_frames','wolf_net_frame','wolf_ticks')
    def updates(e):return int.from_bytes(e.api.memory('SRAM',e.sym['wolf_game']+Game.updates.offset,2),'little')
    before=[];previous=[];events=[[],[]];aim=[set(),set()];active=[0,0];sd=[];errors=[]
    last_net=[];last_fields=[];wait_states=[collections.Counter(),collections.Counter()]
    input_advances=[collections.Counter(),collections.Counter()];catchups=[[],[]]
    for i,e in enumerate(emus):
        previous.append(display(e)['video_bank'])
        assert e.read('wolf_mouse_ports')==masks[i]
        before.append({k:e.read(k,2)for k in keys})
        last_net.append(before[-1]['wolf_net_frame'])
        last_fields.append(before[-1]['wolf_fields'])
        before[-1]['world_updates']=updates(e)
        errors.append({k:e.read(k)for k in ('wolf_audio_underruns','video_misses','wolf_lost_inputs','uart_rx_faults')})
        sd.append(e.api.command('SD_STATUS')['card']['cs_change_cycle'])
    for field in range(fields):
        if field%16==0:drive(field//16)
        for i,e in enumerate(emus):
            state=display(e);bank=state['video_bank'];now=state['wolf_fields']
            advance=(state['wolf_net_frame']-last_net[i])&65535
            field_step=(now-last_fields[i])&65535
            assert field_step==1,('Observer did not sample consecutive video fields',i,field_step)
            # The IRQ can preempt the accepted-input path. Two acceptances
            # may bracket a scanout observation; retain this phase evidence.
            assert advance<=2,(i,advance)
            input_advances[i][advance]+=1
            if advance==2:catchups[i].append({'field':now,'last_grant':state['last_grant'],'pad_phase':state['pad_phase']})
            if not advance:
                reason=('awaiting_picture_boundary'if state['deferred_commit']&128 else
                        'transmitting_next_input'if state['tx_remaining']else
                        'awaiting_reply'if state['pad_phase']==3 and state['pending_reply']else
                        'reply_ready_at_scanout'if state['pad_phase']==5 else 'other')
                wait_states[i][reason]+=1
            last_net[i]=state['wolf_net_frame']
            last_fields[i]=now
            if os.environ.get('OPWOLF_TRACE_LATE') and events[i] and bank==previous[i] and (now-events[i][-1])&65535>=2:
                regs=e.api.command('READ_REGS');sp=regs['sp']
                stack=e.api.memory('SRAM',sp+1,0x1100-sp-1)
                # At WolfVideo entry: CALL PC, r1..r29, ISR saves, IRQ PC.
                irq_pc=int.from_bytes(stack[36:38],'big')
                diagnostic={'scope':'Diagnostic missed-picture capture; not a performance qualification',
                    'field':now,'last_picture_field':events[i][-1],'state':state,'registers':regs,
                    'stack':list(stack),'foreground_pc_word':irq_pc,
                    'foreground_disassembly':e.api.command(f'DISASM {max(0,irq_pc-12)} 24'),
                    'callstack':e.api.command('CALLSTACK 24')}
                path=OUT/f'network-late-trace-{i}.json';path.write_text(json.dumps(diagnostic,indent=2)+'\n')
                raise AssertionError(('Diagnostic missed-picture capture',str(path)))
            if bank!=previous[i]:events[i].append(now);previous[i]=bank
            assert state['wolf_mouse_ports']==masks[i]
            assert not state['wolf_test_override']and not state['wolf_net_error']
            assert state['wolf_scene'],'Combat ended during the timed controller window'
            if field%16==0:
                owner=e.read('wolf_net_port')
                aim[i].add(tuple(e.api.memory('SRAM',e.sym['wolf_aim']+owner*8,2)))
                assert not e.api.memory('SRAM',e.sym['wolf_game']+0x40,1)[0],'Terminal phase during combat workload'
                active[i]+=min(16,fields-field)
        if (field+1)%120==0:print('Physical online fields:',field+1,'/',fields,'mouse masks',list(masks),flush=True)
    windows=[]
    for i,e in enumerate(emus):
        assert not e.api.memory('SRAM',e.sym['wolf_game']+0x40,1)[0],'Combat ended at the end of the timed window'
        delta={k:((updates(e)if k=='world_updates'else e.read(k,2))-v)&65535 for k,v in before[i].items()}
        gaps=[(b-a)&65535 for a,b in zip(events[i],events[i][1:])]
        diagnostic={'mouse_masks':list(masks),'console':i,'local_port':e.read('wolf_net_port'),
                    'deltas':delta,'visible_pictures':len(events[i]),
                    'interval_histogram_fields':dict(collections.Counter(gaps)),
                    'network_wait_states':dict(wait_states[i]),'picture_event_fields':events[i]}
        diagnostic.update(input_advances=dict(input_advances[i]),two_acceptance_observations=catchups[i])
        (OUT/f'network-mouse-window-{masks[0]}-{masks[1]}-{i}.json').write_text(json.dumps(diagnostic,indent=2)+'\n')
        assert delta['wolf_fields']==fields
        assert set(gaps)=={2} and len(events[i])>=fields//2-1,diagnostic
        assert delta['wolf_late_draws']==0 and delta['wolf_audio_frames']==fields
        # Lockstep waits for confirmed remote input. Record its throughput
        # separately from strict two-field rendering; do not invent inputs.
        assert delta['wolf_net_frame']<=fields+1,delta
        assert abs(delta['wolf_ticks']-delta['wolf_net_frame'])<=1,delta
        assert abs(2*delta['world_updates']-delta['wolf_ticks'])<=1,delta
        assert len(aim[i])>=4,('No physical aim movement',i,aim[i])
        for k,v in errors[i].items():assert e.read(k)==v,(i,k,e.read(k),v)
        assert e.api.command('SD_STATUS')['card']['cs_change_cycle']==sd[i]
        windows.append({'console':i,'mouse_ports':masks[i],'local_port':e.read('wolf_net_port'),
                        'deltas':delta,'visible_pictures':len(events[i]),'interval_histogram_fields':dict(collections.Counter(gaps)),
                        'distinct_local_aim_positions':len(aim[i]),'active_combat_fields':active[i],
                        'ending_damage':list(e.api.memory('SRAM',e.sym['wolf_game']+Game.damage.offset,2)),
                        'constant_30_render':True,'network_wait_fields':max(0,fields-delta['wolf_net_frame']),
                        'network_wait_states':dict(wait_states[i]),
                        'input_advances_per_scanout':dict(input_advances[i]),
                        'confirmed_inputs_per_second_at_60_hz':60*delta['wolf_net_frame']/fields,
                        'world_updates_per_second_at_60_hz':60*delta['world_updates']/fields,
                        'audio_underruns':0,'raster_misses':0,'lost_input_fields':0,'uart_faults':0,'SD_reads':False})
    # The raw local devices produce different coordinates; the confirmed world
    # must still agree at equal grants after the live packet workload.
    matches=matched_steps(64)
    assert len(matches)>=52
    align_states()
    result={'fields_per_console':fields,'windows':windows,'post_workload_matching_game_states':len(matches),
            'initial_absolute_input_and_debug_stage_entry':True,'initial_resource_refill_fixture':True,
            'simulation_memory_writes_during_measurement':False,'hardware_tested':False,'measurement_driver_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest()}
    # Compare with a free-running observation on each controller
    # configuration. Field-by-field debugger stops distort real TLS/UDP
    # timing even though the emulated video clock remains exact.
    for e in emus:
        put(e,0x105,[0,0]);put(e,Game.damage.offset,[0,0])
        put(e,0x116,[0x99]);put(e,0x118,[7,7]);put(e,Game.second_weapon.offset,[0x99,7,7])
    drive(0,False)
    def together(function):
        # Independent sockets must receive lifecycle/snapshot requests at
        # the same time. Waiting for peer 0's reply before sending to peer 1
        # otherwise leaves a real lockstep peer running against a paused one.
        with concurrent.futures.ThreadPoolExecutor(max_workers=2) as pool:
            return list(pool.map(function,emus))
    def counters(e):
        # Eight commands fit one emulator receive pass; no guest cycles run
        # between these counter reads, including while the peers are live.
        replies=e.api.commands([f'READ_MEM SRAM {e.sym[k]&4095} 2'for k in keys]+['GET_STATE','READ_REGS'])
        row={k:int.from_bytes(bytes(r['values']),'little')for k,r in zip(keys,replies)}
        row.update(emulator_frames=replies[6]['frame'],cpu_cycles=replies[7]['cycle'])
        return row
    def difference(old,new):
        return {k:(value-old[k])&(0xffffffff if k in ('emulator_frames','cpu_cycles')else 65535)for k,value in new.items()}
    emulation_settings=[{k:v for k,v in e.api.command('EMU_STATUS').items()if k in ('emulation_speed','effective_emulation_speed','frame_limiter','fast_flash','render_path')}for e in emus]
    resumed=together(counters)
    initial_errors=[{k:e.read(k)for k in errors[i]}for i,e in enumerate(emus)]
    settle_started=time.monotonic()
    together(lambda e:e.api.command('RESUME'))
    # CUzeBox main_tdrift retains up to 225 ms of debugger-induced debt.
    # Let its two host pacers settle without pausing either guest. Retain
    # zero-late/error gates across this interval as well as measurement.
    deadline=settle_started+30;step=-1
    while True:
        elapsed=[(e.read('wolf_fields',2)-resumed[i]['wolf_fields'])&65535 for i,e in enumerate(emus)]
        if min(elapsed)>=60:break
        assert time.monotonic()<deadline,'Free-running clock settling did not advance'
        current=min(elapsed)//16
        if current!=step:drive(current,False);step=current
        time.sleep(.02)
    started=time.monotonic()
    start=together(counters)
    settling=[difference(resumed[i],row)for i,row in enumerate(start)]
    assert all(d['wolf_late_draws']==0 for d in settling),settling
    # Keep debugger reads out of the steady free-running interval. At high
    # host load, repeated synchronous reads perturb the two emulators unevenly.
    # Only normal controller packet updates are sent while both consoles run.
    deadline=started+30;checkpoint=started+6;step=-1;observations=[]
    while True:
        while time.monotonic()<checkpoint:
            current=int((time.monotonic()-started)*60)//16
            if current!=step:drive(current,False);step=current
            time.sleep(.02)
        # Coarse live checkpoints retain the original >=300-field/30-second
        # workload even when a loaded host cannot emulate at wall-clock 60 Hz.
        end=together(counters)
        elapsed=[difference(start[i],row)['wolf_fields']for i,row in enumerate(end)]
        observations.append({'wall_seconds':time.monotonic()-started,'fields':elapsed,
                             'confirmed_inputs':[difference(start[i],row)['wolf_net_frame']for i,row in enumerate(end)],
                             'host_load_average':list(os.getloadavg())})
        if min(elapsed)>=300:break
        assert time.monotonic()<deadline,('Host did not advance minimum observation fields',observations)
        checkpoint=min(deadline,time.monotonic()+2)
    finished=time.monotonic()
    together(lambda e:e.api.command('PAUSE'))
    continuous=[]
    for i,e in enumerate(emus):
        delta=difference(start[i],end[i])
        continuous.append({'console':i,'deltas':delta,
                           'confirmed_inputs_per_second_at_60_hz':60*delta['wolf_net_frame']/delta['wolf_fields']})
    # Save both consoles before asserting, so a failed first peer cannot
    # leave the second peer's diagnostic file from an older run.
    digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()
    for i,row in enumerate(continuous):
        e=emus[i]
        names=('uart_rx_head','uart_rx_tail','uart_tx_head','uart_tx_tail','uart_rx_faults','wolf_net_state','wolf_net_error','pad')
        replies=e.api.commands([f'READ_MEM SRAM {e.sym[k]&4095} 1'for k in names])
        transport={k:r['values'][0]for k,r in zip(names,replies)}
        serial=e.api.memory('SRAM',e.sym['wolf_serial']+34,7)
        transport.update(phase=serial[0],ready=serial[1],reserve=serial[3],pending=serial[5],tx_remaining=serial[6])
        transport.update(rx_queued=(transport['uart_rx_head']-transport['uart_rx_tail'])&127,
                         tx_queued=(transport['uart_tx_head']-transport['uart_tx_tail'])&127)
        row['transport_after_pause']=transport
        diagnostic={'uze_sha256':digest,'deltas':row['deltas'],'clock_settle_deltas':settling[i],
                    'wall_seconds':finished-started,'emulation_settings':emulation_settings[i],
                    'measurement_driver_sha256':hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                    'counter_checkpoints':observations,'transport_after_pause':transport,
                    'emulator_host_cpu_affinity':sorted(os.sched_getaffinity(e.proc.pid)),
                    'guest_fields_per_wall_second':row['deltas']['wolf_fields']/(finished-started),
                    'hardware_tested':False}
        (OUT/f'network-mouse-free-{masks[0]}-{masks[1]}-{i}.json').write_text(json.dumps(diagnostic,indent=2)+'\n')
    for i,(e,row)in enumerate(zip(emus,continuous)):
        delta=row['deltas']
        assert delta['wolf_fields']>=300 and delta['wolf_late_draws']==0,delta
        assert delta['wolf_net_frame']>=delta['wolf_fields']*19//20,('Free-running loopback throughput',continuous,settling)
        assert abs(2*delta['wolf_presented']-delta['wolf_fields'])<=2
        assert abs(delta['wolf_audio_frames']-delta['wolf_fields'])<=1
        assert e.read('wolf_scene')and not e.api.memory('SRAM',e.sym['wolf_game']+0x40,1)[0]
        for k,v in initial_errors[i].items():assert e.read(k)==v,(i,k)
    result['free_running_all_mouse_check']={'windows':continuous,'wall_seconds':finished-started,
        'no_per_field_debugger_stops':True,'initial_resource_refill_fixture':True,
        'resume_clock_settle_fields_minimum':60,'resume_clock_settle_deltas':settling,
        'resume_clock_settle_wall_seconds':started-settle_started,'emulation_settings':emulation_settings,
        'synchronized_peer_boundaries':True,'counters_sampled_before_pausing':True,
        'no_per_field_debugger_reads':True,'controller_update_clock':'host 60 Hz / 16',
        'steady_observation_wall_seconds_minimum':6,'observation_fields_minimum':300,
        'observation_timeout_seconds':30,'counter_checkpoints':observations,
        'emulator_host_cpu_affinity':[sorted(os.sched_getaffinity(e.proc.pid))for e in emus]}
    assert len(matched_steps(64))>=52
    align_states()
    for w in windows:
        assert w['deltas']['wolf_net_frame']>=fields*19//20,('Too little active gameplay in loopback workload',w['deltas'],result.get('free_running_all_mouse_check'))
    return result


def main():
    parser=argparse.ArgumentParser();parser.add_argument('--fields',type=int,default=600)
    parser.add_argument('--case',type=int,choices=(0,1,2))
    parser.add_argument('--resume',action='store_true',help='Reuse complete cases only for the identical ROM, emulator and workload')
    args=parser.parse_args()
    cases=(((1,2),(0,1)),((2,1),(1,0)),((3,3),(0,1)))
    reports=[];digest=hashlib.sha256((OUT/'OPWOLF.UZE').read_bytes()).hexdigest()
    summary=OUT/'network-mouse-checks.json'
    report={'status':'running','uze_sha256':digest,'hardware_tested':False,
            'scope':'Actual AVR poller with synthetic serial packets during real loopback Uzenet gameplay; declared startup/resource fixtures; rendering and confirmed-input waits measured separately; not hardware qualification',
            'cases':reports}
    summary.write_text(json.dumps(report,indent=2)+'\n')
    indices=list(range(3)if args.case is None else [args.case])
    report['concurrent_cases']=1
    report['reused_completed_cases']=[]
    def run_case(index):
        masks,ports=cases[index];name=f'network-mouse-{index}.json'
        cached_path=OUT/name
        if args.resume and cached_path.exists():
            try:cached=json.loads(cached_path.read_text())
            except (OSError,json.JSONDecodeError):cached={}  # Incomplete cache is a miss; rerun every gate.
            from check import emulator_path
            exe=emulator_path()
            workload=cached.get('physical_mouse_workload',{})
            if (cached.get('status')=='passed'and cached.get('uze_sha256')==digest
                and exe.exists()and cached.get('emulator_sha256')==hashlib.sha256(exe.read_bytes()).hexdigest()
                and cached.get('controller_ports')==list(ports)
                and workload.get('fields_per_console')==args.fields
                and workload.get('free_running_all_mouse_check',{}).get('counters_sampled_before_pausing')
                and workload.get('free_running_all_mouse_check',{}).get('no_per_field_debugger_reads')
                and workload.get('measurement_driver_sha256')==hashlib.sha256(Path(__file__).read_bytes()).hexdigest()
                and (index!=1 or cached.get('physical_mouse_repeat_workload',{}).get('measurement_driver_sha256')==hashlib.sha256(Path(__file__).read_bytes()).hexdigest())
                and [w.get('mouse_ports')for w in workload.get('windows',[])]==list(masks)):
                print('Reusing completed identical-ROM mouse/network case',index,flush=True)
                report['reused_completed_cases'].append(index)
                return cached
        command=[sys.executable,str(ROOT/'tools/check_network.py'),'--samples','64','--physical-fields',str(args.fields),
                 '--mouse-ports',*map(str,masks),'--local-ports',*map(str,ports),'--output',name]
        print('Running combined mouse/network case',index,masks,ports,flush=True)
        cached_path.unlink(missing_ok=True)
        subprocess.run(command,cwd=ROOT,check=True)
        result=json.loads((OUT/name).read_text());assert result['uze_sha256']==digest and result['status']=='passed'
        return result
    # Each case owns separate emulator folders, Room/Identity services, ports,
    # output files and controller masks. Keep the aggregate ordered and give
    # only this parent thread ownership of its report.
    try:
        with concurrent.futures.ThreadPoolExecutor(max_workers=1)as pool:
            futures=[pool.submit(run_case,index)for index in indices]
            for future in futures:
                reports.append(future.result())
                summary.write_text(json.dumps(report,indent=2)+'\n')
    except Exception:
        report['status']='failed';summary.write_text(json.dumps(report,indent=2)+'\n');raise
    report['status']='passed';summary.write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))


if __name__=='__main__':main()
