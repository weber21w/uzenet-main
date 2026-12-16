#!/usr/bin/env python3
"""Measure actual AVR completed game frames, profiles and deterministic pixels.

Fixtures select real SPI RAM holes and run a fixed number of game updates.
Reported FPS is tied to emulated VSync, independent of host throttle speed.
Measurements include the already-prepared image at the paused completion marker,
then frames-1 new updates. Cadence replays independently observe publication.
"""
import argparse,bisect,hashlib,json,math,os,re,socket,statistics,struct,subprocess,sys,tempfile,time
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--emulator-root',type=Path,required=True)
p.add_argument('--rom',type=Path,default=ROOT/'default/ArduGolf.uze')
p.add_argument('--elf',type=Path,default=ROOT/'default/ArduGolf.elf')
p.add_argument('--output',type=Path,required=True)
p.add_argument('--full',action='store_true')
p.add_argument('--frames',type=int,default=60)
p.add_argument('--no-profile',action='store_true')
p.add_argument('--motion',action='store_true',help='launch a real shot and trace its animation and final physics state')
p.add_argument('--compare',type=Path,help='require identical frames/physics and no FPS regression against this report')
p.add_argument('--case',action='append',help='select COURSE:HOLE:YAW (course 0/1, hole 1-based, yaw 0..65535)')
p.add_argument('--cadence',action='store_true',help='replay each fixture to check publish deadlines and safe blanking')
p.add_argument('--skip-updates',type=int,default=0,help='advance this many game updates before measurement')
p.add_argument('--diagonal-only',action='store_true',help='use the four diagonal directions instead of cardinals')
p.add_argument('--power',type=int,choices=range(2,129),default=32)
p.add_argument('--hide-guide',action='store_true')
p.add_argument('--verify-preview',action='store_true',help='compare cached guide points with real AVR shot microsteps')
p.add_argument('--screenshots',type=Path)
p.add_argument('--held-buttons',type=lambda x:int(x,0),default=0)
p.add_argument('--check-guide-controls',action='store_true')
p.add_argument('--check-precision-controls',action='store_true')
p.add_argument('--check-bounce-markers',action='store_true')
p.add_argument('--allow-partial-preview',action='store_true',help='verify the available forecast prefix if idle-time prediction has not finished')
a=p.parse_args();sys.path.insert(0,str(a.emulator_root/'tools'))
if a.frames<2:p.error('--frames must be at least 2')
from cuzebox_api import CUzeBoxApi
symbols={};functions=[]
for line in subprocess.check_output(['avr-nm','-S','-n',str(a.elf)],text=True).splitlines():
    items=line.split()
    if len(items)==4:addr,size,kind,name=items;size=int(size,16)
    elif len(items)==3:addr,kind,name=items;size=0
    else:continue
    addr=int(addr,16)
    if kind.lower() in ['b','d']:symbols[name]=addr-0x800000
    elif kind.lower()=='t':
        symbols[name]=addr//2
        if size:functions.append((addr//2,(addr+size)//2,name))
functions.sort();starts=[item[0] for item in functions]
start=symbols['AGFrame']*2
asm=subprocess.check_output(['avr-objdump','-d','--start-address='+str(start),'--stop-address='+str(start+256),str(a.elf)],text=True)
call=re.search(r'^\s*([0-9a-f]+):.*\bcall\b[^\n]*<game_loop>',asm,re.M)
assert call,'AGFrame must call game_loop for the logical completion marker'
complete=int(call[1],16)//2+2
display_call=re.search(r'^\s*([0-9a-f]+):.*\bcall\b[^\n]*<(?:ArduboyDisplay|Display)>',asm,re.M)
assert display_call,'AGFrame must publish the completed image'
published=int(display_call[1],16)//2+2
pack=(ROOT/'data/ArduGolfCourses.dat').read_bytes()
cases=[(0,h) for h in (range(18) if a.full else [0,8,17])]+[(1,h) for h in range(2)]
angles=[0,16384,32768,49152] if a.full else [0,16384]
if a.diagonal_only:angles=[8192,24576,40960,57344]
selected=[]
if a.case:
    selected=[tuple(map(int,item.split(':'))) for item in a.case]
    if not all(len(item)==3 and item[0] in [0,1] and 1<=item[1]<=(18 if item[0]==0 else 2) and 0<=item[2]<65536 for item in selected):
        p.error('invalid --case; use course:hole:yaw')
    cases=list(dict.fromkeys((c,h-1) for c,h,y in selected))
with tempfile.TemporaryDirectory(prefix='ardugolf-benchmark-') as tmp:
    work=Path(tmp);cfg=work/'config.cfg';cfg.write_text('ResidentBootloader=0\nSpiRamPagesMode=0\nSerialRoute=0\n')
    with socket.socket() as s:s.bind(('127.0.0.1',0));port=s.getsockname()[1]
    log=(work/'emulator.log').open('w')
    process=subprocess.Popen([str(a.emulator_root/'cuzebox'),'--headless','--paused','--unthrottled','--config',str(cfg),'--api-port',str(port),str(a.rom.resolve())],cwd=work,stdout=log,stderr=log,env={**os.environ,'SDL_AUDIODRIVER':'dummy','SDL_VIDEODRIVER':'dummy'})
    api=CUzeBoxApi(port=port)
    try:
        api.wait_ready(20)
        def cmd(text):
            r=api.command(text);assert r.get('ok'),(text,r);return r
        def write(name,data):cmd('WRITE_MEM SRAM '+str(symbols[name])+' '+' '.join(map(str,data)))
        def read(name,n=1):return cmd(f'READ_MEM SRAM {symbols[name]} {n}')['values']
        def until_paused(timeout=60):
            end=time.monotonic()+timeout
            while time.monotonic()<end:
                if cmd('GET_STATE')['paused']:return
                time.sleep(.01)
            raise AssertionError('emulator did not pause')
        def logical(n,tag,buttons=0,ranges=None,input_pc=None,observe_pc=None):
            cmd('LOGICAL CLEAR');cmd(f'LOGICAL CONFIG {input_pc if input_pc is not None else symbols["game_loop"]} {observe_pc if observe_pc is not None else complete} 1 20000000 0')
            for name,count in (ranges if ranges is not None else [('sBuffer',1024)]):
                cmd(f'LOGICAL RANGE SRAM {symbols[name]} {count}')
            cmd(f'LOGICAL INPUT {buttons} 100000');cmd(f'LOGICAL START {n}');cmd('RESUME');until_paused()
            status=cmd('LOGICAL STATUS');assert status['records']==n,status
            path=work/(tag+'-'+str(time.monotonic_ns())+'.jsonl');cmd('LOGICAL EXPORT '+str(path))
            return [json.loads(x) for x in path.read_text().splitlines()][1:]
        cmd('LOAD_SYMBOLS '+str(a.elf.resolve()));cmd(f'BREAK SET {symbols["game_loop"]}');cmd('RESUME');until_paused()
        cmd('BREAK CLEAR ALL');assert read('ag_course_count')==[2]
        results=[]
        # Start measurement after the startup-only game_loop call in AGInit.
        logical(2,'startup')
        for c,h in cases:
            offset=struct.unpack_from('<H',pack,12+c*2)[0]
            write('ag_course_index',[c]);write('ag_course_id',[c]);write('ag_course_addr',list(struct.pack('<H',offset)))
            write('ag_num_levels',[pack[offset]]);write('ag_course_name',list(pack[offset+20:offset+52]))
            write('leveli',[h]);write('ag_cached_level',[255]);write('state',[1,0]);write('practice',[1])
            logical(2,'load')
            tee=list(struct.unpack('<hhh',bytes(read('levelext',21))[8:14]))
            for angle in ([y for cc,hh,y in selected if (cc,hh)==(c,h+1)] if selected else angles):
                write('state',[2,0]);write('practice',[2]);write('ag_online_active',[0]);write('shots',[0]*18)
                write('ball',list(struct.pack('<hhh',*tee)));write('nframe',[0]);write('ctrl_cam',[0]*10)
                write('yaw_aim',list(struct.pack('<H',angle)));write('pitch_aim',list(struct.pack('<h',4096)));write('power_aim',[a.power])
                write('yaw',list(struct.pack('<H',angle)));write('pitch',list(struct.pack('<h',4096)))
                dx=round(-1408*math.sin(angle*math.tau/65536))
                dz=round(1408*math.cos(angle*math.tau/65536))
                write('cam',list(struct.pack('<hhh',tee[0]+dx,tee[1]+1100,tee[2]+dz)))
                write('info_offset',[0]);write('power_offset',[0]);write('ab_btn_wait',[8])
                if a.hide_guide and 'ag_preview_enabled' in symbols:write('ag_preview_enabled',[0])
                live_before={name:read(name,n) for name,n in [('ball',6),('ball_vel',6),('ball_vel_ang',6),('steps',2),('stop_vel_steps',1)]} if a.verify_preview else {}
                logical(64 if a.verify_preview else 32,'warm',buttons=a.held_buttons)
                preview=[]
                if a.verify_preview:
                    for attempt in range(16):
                        if read('ag_preview_done')==[1]:break
                        logical(32,'predict-warm')
                    prediction_complete=read('ag_preview_done')==[1]
                    assert prediction_complete or a.allow_partial_preview, ('prediction did not settle',read('ag_preview_ticks',2),read('ag_preview_count'),read('state',2))
                    assert read('ball',6)==list(struct.pack('<hhh',*tee)), 'prediction changed live ball'
                    assert read('ag_predicting')==[0]
                    assert all(read(name,len(data))==data for name,data in live_before.items()), 'prediction changed live motion/watchdog'
                    count=read('ag_preview_count')[0]
                    assert 2<=count<=32
                    raw=bytes(cmd(f'READ_MEM SPIRAM {65536+1088} {count*8}')['values'])
                    preview_raw=[struct.unpack_from('<hhhH',raw,i*8) for i in range(count)]
                    bounce_points=sum(bool(p[3]&0x8000) for p in preview_raw)
                    preview=[p[:3]+(p[3]&0x7fff,) for p in preview_raw]
                    assert preview[0]==tuple(tee)+(0,),preview[0]
                    assert all(x[3]<y[3] for x,y in zip(preview,preview[1:])) and preview[-1][3]<=256
                if a.check_bounce_markers:
                    assert a.verify_preview and bounce_points, 'select a real bouncing --verify-preview fixture'
                    marker_snapshot=work/('markers-'+str(time.monotonic_ns())+'.checkpoint')
                    cmd('LOGICAL CHECKPOINT SAVE '+str(marker_snapshot))
                    marked=bytes.fromhex(logical(2,'markers')[-1]['hex'])
                    cmd('LOGICAL CHECKPOINT LOAD '+str(marker_snapshot))
                    plain=b''.join(struct.pack('<hhhH',*point) for point in preview)
                    cmd(f'WRITE_MEM SPIRAM {65536+1088} '+' '.join(map(str,plain)))
                    unmarked=bytes.fromhex(logical(2,'unmarked')[-1]['hex'])
                    marker_bits=sum((x^y).bit_count() for x,y in zip(marked,unmarked))
                    assert 0<marker_bits<=64 and marker_bits%8==0, ('missing or damaged bounce diamonds',marker_bits)
                    cmd('LOGICAL CHECKPOINT LOAD '+str(marker_snapshot))
                if a.check_precision_controls:
                    precision_snapshot=work/('precision-'+str(time.monotonic_ns())+'.checkpoint')
                    cmd('LOGICAL CHECKPOINT SAVE '+str(precision_snapshot))
                    def control_step(mask):
                        cmd('LOGICAL CLEAR');cmd(f'BREAK SET {symbols["game_loop"]}')
                        cmd('RESUME');until_paused();cmd('BREAK CLEAR ALL')
                        write('ag_btns',list(struct.pack('<H',mask)))
                        logical(1,'precision')
                    def angle_now():return int.from_bytes(bytes(read('yaw_aim',2)),'little')
                    write('yaw_speed',[255])
                    for shoulder in [0x400,0x800,0xc00]:
                        previous_angle=angle_now();previous_power=read('power_aim')
                        control_step(shoulder|128)
                        assert angle_now()==(previous_angle+8)&65535 and read('power_aim')==previous_power
                        assert read('yaw_speed')==[1]
                    previous_angle=angle_now();control_step(128)
                    assert angle_now()==(previous_angle+3)&65535, 'releasing precision jumped to accelerated speed'
                    write('yaw_aim',list(struct.pack('<H',65532)));control_step(0x480)
                    assert angle_now()==4
                    control_step(0x840);assert angle_now()==65532
                    for start,mask,expected in [(32,0x410,33),(33,0x820,32),(2,0x820,2),
                                                (127,0x410,128),(128,0x410,128),(3,32,2),(127,16,128)]:
                        write('power_aim',[start]);control_step(mask)
                        assert read('power_aim')==[expected], ('power adjustment',start,mask,read('power_aim'))
                    control_step(0x400)
                    fine_indicator=bytes(read('sBuffer',1024))[105:128]
                    control_step(0)
                    plain_indicator=bytes(read('sBuffer',1024))[105:128]
                    assert any((x^y)&0x3e for x,y in zip(fine_indicator,plain_indicator)), 'FINE indicator was not drawn'
                    cmd('LOGICAL CHECKPOINT LOAD '+str(precision_snapshot))
                if a.check_guide_controls:
                    saved_controls=work/('controls-'+str(time.monotonic_ns())+'.checkpoint')
                    cmd('LOGICAL CHECKPOINT SAVE '+str(saved_controls))
                    before_state=read('state',2)
                    for expected in [0,1]:
                        cmd('LOGICAL CLEAR');cmd(f'BREAK SET {symbols["game_loop"]}')
                        cmd('RESUME');until_paused();cmd('BREAK CLEAR ALL')
                        write('ag_btns',[2,0]);write('prev_btns',[0,0]);logical(1,'toggle')
                        assert read('ag_preview_enabled')==[expected] and read('ag_preview_valid')==[0]
                        assert read('state',2)==before_state
                    new_angle=(angle+1234)&65535
                    write('yaw_aim',list(struct.pack('<H',new_angle)));logical(3,'invalidate')
                    assert bytes(read('ag_preview_key_saved',11))[6:8]==struct.pack('<H',new_angle), 'stale guide after aim change'
                    cmd('LOGICAL CHECKPOINT LOAD '+str(saved_controls))
                if a.screenshots:
                    logical(5,'refresh-screenshot',buttons=a.held_buttons)
                    a.screenshots.mkdir(parents=True,exist_ok=True)
                    cmd('SCREENSHOT '+str((a.screenshots/f'course{c}-hole{h+1}-yaw{angle}.png').resolve()))
                if a.motion:
                    # Inject the latched A press at the game's input boundary.
                    # This uses normal launch code but avoids comparing the
                    # kernel pad scanner's different video-frame latencies.
                    cmd('LOGICAL CLEAR');cmd(f'BREAK SET {symbols["game_loop"]}')
                    cmd('RESUME');until_paused();cmd('BREAK CLEAR ALL')
                    write('ag_btns',[0,1]);write('prev_btns',[0,0])
                    logical(1,'launch')
                    assert read('state',2)==[3,0],read('state',2)
                if a.verify_preview:
                    assert a.motion, '--verify-preview requires --motion'
                    saved=work/('preview-'+str(time.monotonic_ns())+'.checkpoint');cmd('LOGICAL CHECKPOINT SAVE '+str(saved))
                    if 'ag_physics_micro_begin' in symbols:
                        begin_pc=symbols['ag_physics_micro_begin'];end_pc=symbols['ag_physics_micro_complete']
                    else:
                        micro=next(item for item in functions if item[2]=='physics_micro_step')
                        begin_pc=micro[0];end_pc=micro[1]-2
                    trace=logical(preview[-1][3],'physics',ranges=[('ball',6),('ag_predicting',1)],input_pc=begin_pc,observe_pc=end_pc)
                    positions=[struct.unpack('<hhhB',bytes.fromhex(row['hex'])) for row in trace]
                    assert all(row[3]==0 for row in positions), 'predictor ran in real shot trace'
                    for point in preview[1:]:
                        assert point[:3]==positions[point[3]-1][:3], ('prediction mismatch',c,h,angle,point,positions[point[3]-1])
                    cmd('LOGICAL CHECKPOINT LOAD '+str(saved))
                if a.skip_updates:logical(a.skip_updates+1,'skip')
                if a.cadence:
                    checkpoint_before=work/('before-'+str(time.monotonic_ns())+'.checkpoint')
                    checkpoint_after=work/('after-'+str(time.monotonic_ns())+'.checkpoint')
                    cmd('LOGICAL CHECKPOINT SAVE '+str(checkpoint_before))
                cmd('PROFILE CLEAR');cmd('PROFILE ON')
                rows=logical(a.frames,'measure',buttons=a.held_buttons);cmd('PROFILE OFF')
                data=[bytes.fromhex(row['hex']) for row in rows]
                elapsed=(rows[-1]['cycle']-rows[0]['cycle'])&0xffffffff
                span=elapsed/(1820*262)
                hashes=[hashlib.sha256(x).hexdigest() for x in data]
                result={'course':c,'hole':h+1,'yaw':angle,'mode':'motion' if a.motion else 'aim','observed_frames':a.frames,'new_game_updates':a.frames-1,'video_frame_span':span,
                        'fps':round((a.frames-1)*28636360/elapsed,3),'frame_hashes':hashes,'profile':{}}
                if a.check_bounce_markers:result['bounce_markers']={'visible_diamonds':marker_bits//8,'changed_pixels':marker_bits,'clearing_contact_flags_removes_markers':True}
                if a.check_precision_controls:result['precision_controls']='both shoulders, fixed 8-unit yaw, 1-unit power, release, wrap, limits and FINE indicator passed'
                if a.check_guide_controls:result['guide_toggle_and_invalidation']='pass'
                if a.held_buttons:
                    result['held_buttons']=a.held_buttons
                    result['latched_buttons']=int.from_bytes(bytes(read('ag_btns',2)),'little')
                if a.verify_preview:
                    result['preview']={'points':len(preview),'prediction_complete':prediction_complete,'last_microstep':preview[-1][3], 'wall_contact_points':bounce_points,'exact_points_matched':len(preview)-1,'live_ball_preserved':True}
                if a.motion:
                    result['final_state']={name:read(name,n) for name,n in [('state',2),('ball',6),('ball_vel',6),('shots',18)]}
                if not a.no_profile and angle==0:
                    totals={};hot=[];address=0;limit=int.from_bytes(a.rom.read_bytes()[8:12],'little')//2
                    while address<limit:
                        samples=cmd(f'READ_PROFILE {address} 128')['samples'];assert samples
                        for sample in samples:
                            if sample['cycles']:
                                k=bisect.bisect_right(starts,sample['pc'])-1
                                name=functions[k][2] if k>=0 and sample['pc']<functions[k][1] else 'assembly/other'
                                totals[name]=totals.get(name,0)+sample['cycles']
                                if name not in ['assembly/other','main','ag_net_poll','__prologue_saves__','__epilogue_restores__']:
                                    hot.append((sample['cycles'],sample['pc']*2,name))
                        address+=len(samples)
                    result['profile']={k:round(v/(a.frames-1)) for k,v in sorted(totals.items(),key=lambda kv:-kv[1])[:25]}
                    result['hot_pcs']=[{'address':hex(pc),'cycles_per_update':round(cycles/(a.frames-1)),'function':name} for cycles,pc,name in sorted(hot,reverse=True)[:50]]
                if a.cadence:
                    cmd('LOGICAL CHECKPOINT SAVE '+str(checkpoint_after));cmd('LOGICAL CHECKPOINT LOAD '+str(checkpoint_before))
                    timing_ranges=[('ag_frame_vsync',1),('vsync_counter',2),('sync_phase',1),('sync_pulse',1)]
                    if 'ag_sorted_count' in symbols:timing_ranges.append(('ag_sorted_count',1))
                    timing=logical(a.frames,'cadence',buttons=a.held_buttons,ranges=timing_ranges,input_pc=symbols['AGFrame'],observe_pc=published)
                    snapshots=[bytes.fromhex(row['hex']) for row in timing]
                    periods=[(y[0]-x[0])&255 for x,y in zip(snapshots,snapshots[1:])]
                    first_line=read('first_render_line')[0]
                    unsafe=sum(row[1]!=row[0] or (row[3] and row[4]<253-first_line) for row in snapshots)
                    result['cadence']={'intervals':len(periods),'two_vsync_intervals':periods.count(2),
                        'publish_fps':round(len(periods)*28636360/(sum(periods)*1820*262),3),
                        'missed_deadlines':sum(n>2 for n in periods),'longest_interval_vsyncs':max(periods),
                        'missed_update_ids':[i+1 for i,n in enumerate(periods) if n>2],
                        'missed_update_work_cycles':[(rows[i+1]['cycle']-timing[i]['cycle'])&0xffffffff for i,n in enumerate(periods) if n>2],
                        'missed_sort_counts':[[snapshots[i][5],snapshots[i+1][5]] for i,n in enumerate(periods) if n>2] if 'ag_sorted_count' in symbols else [],
                        'unsafe_publish_completions':unsafe,'publish_hsync_pulses_remaining_min':min(row[4] for row in snapshots if row[3]) if any(row[3] for row in snapshots) else None}
                    assert not unsafe,('publish overlaps scanout',result['cadence'])
                    cmd('LOGICAL CHECKPOINT LOAD '+str(checkpoint_after))
                results.append(result)
                a.output.parent.mkdir(parents=True,exist_ok=True)
                a.output.write_text(json.dumps({'rom_sha256':hashlib.sha256(a.rom.read_bytes()).hexdigest(),'cases':results},indent=2)+'\n')
                print(json.dumps({k:v for k,v in result.items() if k!='frame_hashes'}),flush=True)
        report={'rom_sha256':hashlib.sha256(a.rom.read_bytes()).hexdigest(),'measure':'completed AVR game updates per emulated second','cases':results}
        if a.compare:
            baseline=json.loads(a.compare.read_text())
            assert len(baseline['cases'])==len(results),'different case counts'
            matched=0
            for old,new in zip(baseline['cases'],results):
                key=lambda row:(row['course'],row['hole'],row['yaw'],row.get('mode','aim'))
                assert key(old)==key(new),('different fixtures',key(old),key(new))
                assert old['frame_hashes']==new['frame_hashes'],('changed pixels',key(new))
                assert old.get('final_state')==new.get('final_state'),('changed physics',key(new))
                assert new['fps']>=old['fps']*.99,('FPS regression',key(new))
                matched+=len(new['frame_hashes'])
            before=statistics.mean(row['fps'] for row in baseline['cases'])
            after=statistics.mean(row['fps'] for row in results)
            report['comparison']={'baseline_rom_sha256':baseline['rom_sha256'],
                'matched_framebuffers':matched,'mean_fps_before':before,'mean_fps_after':after,
                'mean_fps_increase_percent':round((after/before-1)*100,2)}
            print(json.dumps(report['comparison']),flush=True)
        a.output.parent.mkdir(parents=True,exist_ok=True);a.output.write_text(json.dumps(report,indent=2)+'\n')
    finally:
        api.close();process.terminate();process.wait(10);log.close()
