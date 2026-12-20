"""Replay NSV-derived Jungle input at the actual AVR logic boundary.

No game RAM is injected. Each attempt starts through the physical game menu.
Every simulated tick is checked against the host gameplay implementation;
selected completed pictures are checked against the independent pixel oracle.
NES coordinate differences are reported separately, without claiming parity.
"""
import argparse,csv,ctypes as C,hashlib,json,os,shutil,socket,subprocess,time
from pathlib import Path
from emulator_api import Api
from gameplay_types import Game
from streaming_oracle import background
R=Path(__file__).resolve().parents[1];O=R/'build/jungle'
def main():
    p=argparse.ArgumentParser();p.add_argument('movie',type=Path);p.add_argument('--segment',type=int);p.add_argument('--aggregate',action='store_true');a=p.parse_args()
    d=O/('movie-'+a.movie.name);capture=json.loads((d/'capture.json').read_text());assert capture['passed']
    assert hashlib.sha256(a.movie.read_bytes()).hexdigest()==capture['movie_sha256']
    assert hashlib.sha256((d/'nes-trace.csv').read_bytes()).hexdigest()==capture['trace_sha256']
    rows=[{k:int(v) for k,v in row.items()} for row in csv.DictReader((d/'nes-trace.csv').open())]
    uze_sha=hashlib.sha256((R/'build/jungle/direct/CONTRA.UZE').read_bytes()).hexdigest()
    source_sha=hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest()
    report_path=d/('avr-checks.json' if a.segment is None else f'avr-checks-{a.segment}.json')
    if a.aggregate:
        assert a.segment is None,'Aggregate all independently completed segments'
        results=[]
        for index,segment in enumerate(capture['jungle_segments']):
            if not segment.get('native_replay_supported',True):continue
            part=json.loads((d/f'avr-checks-{index}.json').read_text())
            assert part['passed'] and part['movie_sha256']==capture['movie_sha256'] and part['trace_sha256']==capture['trace_sha256']
            assert part['uze_sha256']==uze_sha and part['gameplay_source_sha256']==source_sha
            assert len(part['segments'])==1 and part['segments'][0]['segment']==index
            assert part['segments'][0]['input_frames']==segment['native_input_frames']
            assert hashlib.sha256((d/f'avr-{index}/CONTRA.UZE').read_bytes()).hexdigest()==uze_sha
            results.extend(part['segments'])
        assert results,'No completed supported segments'
        part.update(segments=results)
        report_path.write_text(json.dumps(part,indent=2)+'\n')
        print(json.dumps(dict(passed=True,segments=len(results),input_frames=sum(s['input_frames'] for s in results),uze_sha256=uze_sha),indent=2))
        return
    report_path.unlink(missing_ok=True)
    host_file=d/('host.so' if a.segment is None else f'host-segment-{a.segment}.so')
    subprocess.run(['cc','-std=c99','-O2','-Wall','-Wextra','-Werror','-shared','-fPIC','-DJUNGLE_HOST','-I'+str(R/'src'),'-I'+str(O),str(R/'src/gameplay.c'),'-o',str(host_file)],check=True)
    lib=C.CDLL(str(host_file));lib.JungleGameTickPair.argtypes=[C.c_uint8,C.c_uint8];host=Game.in_dll(lib,'jungle_game')
    sym={q[-1]:int(q[0],16) for l in (O/'CONTRA.sym').read_text().splitlines() if len(q:=l.split())==3}
    payload=(O/'JUNGLE.DAT').read_bytes();assets=json.loads((O/'assets.json').read_text())['sprites'];level=(O/'LEVEL.4BPP').read_bytes()
    exe=Path(os.environ.get('CUZEBOX',str(O/'emulator-net/cuzebox')))
    def uz(pad):return sum(v for bit,v in enumerate((128,64,32,16,8,4,1,256)) if pad&(1<<bit))
    results=[]
    for index,segment in enumerate(capture['jungle_segments']):
        if a.segment is not None and index!=a.segment:continue
        if not segment.get('native_replay_supported',True):continue
        folder=d/f'avr-{index}';folder.mkdir(exist_ok=True);shutil.copy2(R/'build/jungle/direct/CONTRA.UZE',folder/'CONTRA.UZE')
        (folder/'checks.json').unlink(missing_ok=True)
        (folder/'config.cfg').write_text('RenderPath=3\nSpiRamPagesMode=3\nFrameRateLimiter=0\nResidentBootloader=1\n')
        with socket.socket() as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
        log=(folder/'emulator.log').open('w');proc=subprocess.Popen([str(exe),'--headless','--paused','--unthrottled','--api-port',str(port),'--data-dir',str(folder/'user-data'),str(folder/'CONTRA.UZE')],cwd=folder,
            env={**os.environ,'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy'},stdout=log,stderr=log)
        api=None
        try:
            for _ in range(200):
                try:api=Api(port);break
                except OSError:assert proc.poll() is None;time.sleep(.05)
            assert api is not None
            def read(n,k=1):return int.from_bytes(api.memory('SRAM',sym[n],k),'little')
            def state():return Game.from_buffer_copy(api.memory('SRAM',sym['jungle_game'],C.sizeof(Game)))
            def set_pad(p0,p1=0):api.commands([f'SET_INPUT 0 {uz(p0)} 65535',f'SET_INPUT 1 {uz(p1)} 65535'])
            def goto(label):api.command('STEP_INTO');api.command(f'RUN_TO {sym[label]//2}');api.wait()
            def counters():return {n:read(n,2 if n.startswith('jungle_') else 1) for n in ('jungle_fields','jungle_logic_ticks','jungle_presented','jungle_late_draws','audio_underruns','pcm_underruns','video_misses')}
            api.command('LOAD_ROM WAIT '+str(folder/'CONTRA.UZE'));api.frames(900);assert not read('jungle_error')
            if segment['players']==2:set_pad(4);api.frames(4);set_pad(0);api.frames(4)
            api.command(f'BREAK SET {sym["JungleGameStart"]//2}');set_pad(16);api.frames(30)
            assert api.command('READ_REGS')['pc']&0x7fff==sym['JungleGameStart']//2
            api.command('BREAK CLEAR ALL');set_pad(0)
            # The NES row which creates the player corresponds to GameStart,
            # before its first update. Menu/level-loading rows are excluded.
            spawn=next(i for i in range(segment['start'],segment['end']) if rows[i]['state0']==1 and rows[i]['x0']==48 and rows[i]['y0']==32)
            start=spawn+1;movie_rows=rows[start:segment['end']]
            (folder/'inputs.json').write_text(json.dumps([[v['pad0'],v['pad1']] for v in movie_rows])+'\n')
            lib.JungleGameStart(segment['players'])
            # Stop in the loading callback, before any game simulation starts.
            goto('JungleLogicDone');initial=state();assert initial.ticks==0,initial.ticks
            assert bytes(initial)==bytes(host),'AVR GameStart differs from host'
            api.command(f'BREAK SET {sym["JungleLogicDone"]//2}');api.command(f'BREAK SET {sym["JunglePresented"]//2}')
            frame=0;stepped=0;skipped=0;draws=0;pixel_checks=0;first_difference=None;first_life_difference=None;first_weapon_difference=None;first_machine_gun=None;first_game_over=None;nes_equal=0;max_camera=0;weapons=set();enemy_kinds=set();late_events=[];last_late=0
            current_pad=None;fields_at_start=None;logic_at_start=None;startup_loading=0
            per_frame=[];states=(folder/'avr-states.bin').open('wb');states.write(bytes(initial))
            while frame<len(movie_rows):
                row=movie_rows[frame];pad=(row['pad0'],row['pad1'])
                if pad!=current_pad:set_pad(*pad);current_pad=pad
                api.command('BREAK CLEAR ALL');api.command('STEP_INTO');api.wait()
                api.commands([f'BREAK SET {sym["JungleLogicDone"]//2}',f'BREAK SET {sym["JunglePresented"]//2}','RESUME'])
                api.wait();regs=api.command('READ_REGS');pc=regs['pc']&0x7fff
                if pc==sym['JunglePresented']//2:
                    draws+=1
                    if draws%60==1:
                        n=read('jungle_object_count');objects=api.memory('SRAM',sym['objects'],n*5);offsets=api.memory('SRAM',sym['object_offsets'],32)
                        expected=background(api,sym,level)
                        for j in range(n):
                            x,y,w,h,pose=objects[j*5:j*5+5];asset=assets[pose];source=payload[asset['address']:asset['address']+asset['bytes']]
                            offset=int.from_bytes(offsets[j*2:j*2+2],'little')-asset['offset'];stride=asset['width']//2
                            for yy in range(h):
                                for xx in range(w):
                                    v=source[offset+yy*stride+xx];at=(y+yy)*256+x+xx
                                    if v&240:expected[at]=(expected[at]&15)|(v&240)
                                    if v&15:expected[at]=(expected[at]&240)|(v&15)
                        points=api.memory('SRAM',sym['projectile_points'],read('projectile_count')*3);view=read('front_camera_world',2)//4
                        for j in range(0,len(points),3):
                            x=int.from_bytes(points[j:j+2],'little');y=points[j+2]
                            if 0<=x-view<64:expected[y*256+view%192+x-view]=0
                        actual=api.memory('SPIRAM',read('video_high')*256,28672);x=read('video_xbyte')
                        assert all(actual[y*256+x:y*256+x+64]==expected[y*256+x:y*256+x+64] for y in range(112)),('Pixel composition',index,frame)
                        pixel_checks+=1
                        if pixel_checks in (1,5,10):api.screenshot(folder/f'frame-{row["frame"]}.png')
                    continue
                assert pc==sym['JungleLogicDone']//2,regs
                actual=state()
                if fields_at_start is None:
                    if not regs['regs'][24]:
                        assert bytes(host)==bytes(actual)
                        startup_loading+=1
                        continue
                    fields_at_start=(read('jungle_fields',2)-1)&65535
                    logic_at_start=(read('jungle_logic_ticks',2)-1)&65535
                if regs['regs'][24]:
                    assert (actual.old_pad,actual.old_pad2)==pad,('Input cadence',index,frame,pad,(actual.old_pad,actual.old_pad2))
                    lib.JungleGameTickPair(*pad);stepped+=1
                    states.write(bytes(actual))
                else:skipped+=1
                if bytes(host)!=bytes(actual):
                    (folder/'host-expected.bin').write_bytes(bytes(host));(folder/'avr-actual.bin').write_bytes(bytes(actual))
                    raise AssertionError(('AVR/host difference',index,frame,[(i,a,b) for i,(a,b) in enumerate(zip(bytes(host),bytes(actual))) if a!=b]))
                assert read('runtime_mode')==1,'Movie left gameplay'
                max_camera=max(max_camera,actual.camera);weapons.update((actual.player.weapon,actual.player2.weapon) if actual.players==2 else (actual.player.weapon,))
                enemy_kinds.update(e.attributes&176 for e in actual.enemies if e.state)
                world=row['screen']*256+row['scroll']+row['x0'];same=(actual.player.x,actual.player.y)==(world,row['y0'])
                nes_equal+=same and actual.player.state==0 and row['state0']==1
                if not same and first_difference is None:first_difference=dict(movie_frame=row['frame'],avr=[actual.player.x,actual.player.y],nes=[world,row['y0']])
                if (actual.player.state==0)!=(row['state0']==1) and first_life_difference is None:
                    first_life_difference=dict(movie_frame=row['frame'],avr_alive=actual.player.state==0,nes_alive=row['state0']==1)
                inventory=actual.player.weapon|(16 if actual.player.rapid else 0)
                if first_weapon_difference is None and inventory!=row['weapon0']:
                    first_weapon_difference=dict(movie_frame=row['frame'],avr=inventory,nes=row['weapon0'])
                if first_machine_gun is None and actual.player.weapon==1:first_machine_gun=row['frame']
                if first_game_over is None and actual.player.state==2 and (actual.players==1 or actual.player2.state==2):first_game_over=row['frame']
                if frame%120==0 or frame+1==len(movie_rows):
                    c=counters();assert c['audio_underruns']==c['pcm_underruns']==c['video_misses']==0,c
                    if c['jungle_late_draws']!=last_late:late_events.append(dict(movie_frame=row['frame'],camera=actual.camera,misses=c['jungle_late_draws']));last_late=c['jungle_late_draws']
                    per_frame.append(dict(movie_frame=row['frame'],camera=actual.camera,shots=actual.shots,kills=actual.kills,deaths=actual.deaths,boss=actual.boss_phase,**c))
                    (folder/'progress.json').write_text(json.dumps(per_frame,indent=2)+'\n')
                if frame%600==0:print('Replay',index,frame,'/',len(movie_rows),'camera',actual.camera,'misses',read('jungle_late_draws',2),flush=True)
                frame+=1
            states.close()
            final=counters();g=state();fields=(final['jungle_fields']-fields_at_start)&65535;logic=(final['jungle_logic_ticks']-logic_at_start)&65535
            assert fields==logic==len(movie_rows),(fields,logic,len(movie_rows))
            result=dict(passed=True,segment=index,players=segment['players'],movie_start_frame=start,movie_end_frame=segment['end'],input_frames=frame,avr_host_steps=stepped,loading_fields=skipped,startup_loading_fields=startup_loading,
                fields=fields,logic_callbacks=logic,composition_checks=pixel_checks,completed_draws_observed=draws,timing=final,max_camera=max_camera,weapons=sorted(weapons),enemy_kinds=sorted(enemy_kinds),
                final_game=dict(camera=g.camera,shots=g.shots,kills=g.kills,deaths=g.deaths,boss_phase=g.boss_phase),nes_equal_position_frames=nes_equal,nes_first_position_difference=first_difference,
                nes_first_weapon_difference=first_weapon_difference,nes_first_life_state_difference=first_life_difference,
                first_machine_gun_pickup_frame=first_machine_gun,first_game_over_frame=first_game_over,late_events=late_events)
            (folder/'checks.json').write_text(json.dumps(result,indent=2)+'\n');results.append(result)
            print(json.dumps(result,indent=2),flush=True)
        finally:
            if api is not None:
                try:api.command('QUIT');api.close()
                except Exception:pass
            try:proc.wait(timeout=3)
            except subprocess.TimeoutExpired:proc.terminate();proc.wait(timeout=3)
            log.close()
    assert results,'No matching Jungle segments to replay'
    assert hashlib.sha256((R/'build/jungle/direct/CONTRA.UZE').read_bytes()).hexdigest()==uze_sha,'Image changed during replay'
    assert hashlib.sha256((R/'src/gameplay.c').read_bytes()).hexdigest()==source_sha,'Host reference changed during replay'
    report=dict(passed=True,movie=capture['movie'],movie_sha256=capture['movie_sha256'],trace_sha256=capture['trace_sha256'],uze_sha256=uze_sha,gameplay_source_sha256=source_sha,segments=results,
        reference_frames=capture['frames'],later_levels_replayed_on_avr=False,full_nes_gameplay_parity=False,hardware_tested=False)
    report_path.write_text(json.dumps(report,indent=2)+'\n')
if __name__=='__main__':main()
