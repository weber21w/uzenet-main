"""Actual presentation cadence, captured-input latency and framebuffer pixels.

Simulation rates and zero overrun counters do not establish display fidelity.
Keep measured source-target misses explicit, even when functional checks pass.
"""
import bisect,json,struct
from pathlib import Path
from native_picture import asset_dir
import numpy as np
from native_fixture import Scene


def exercise(api,symbols,reset,only_logic=False,roster=(1,2,3,5),presentations=36,profile_fighter=1):
    out=asset_dir();report_path=getattr(api,'report_file',out/'render-checks.json');scene=Scene(api,symbols);data=(out/'MK.DAT').read_bytes();cases=[];measurements=[]
    def raw(n,c=2):return scene.raw(n,c)
    def val(n,p=0):return raw(n)[p]
    def word(n,p=0):return struct.unpack('<HH',raw(n,4))[p]
    def pair(n,p,v):b=list(raw(n));b[p]=v;scene.write(n,b)
    def words(n,p,v):b=list(struct.unpack('<HH',raw(n,4)));b[p]=v&65535;scene.write(n,struct.pack('<HH',*b))
    def run(n):api.command('STEP_INTO');api.command(f'RUN_TO {symbols[n]//2}');api.wait()
    def cycle():return api.command('READ_REGS')['cycle']
    def setup(f,p=0,mirror=False):
        reset(f,mirror);base=scene.camera()>>16;points=[0,0];points[p]=(base+(240 if mirror else 80))<<16;points[1-p]=(base+(80 if mirror else 240))<<16
        scene.place_roots(points);scene.face_players();scene.write('mk_no_repell',[255]);scene.write('mk_no_combos',[1])
        for _ in range(3):run('mk_presented')
    def pixels(allow_blood=False):
        expected=scene.background().copy();xs=struct.unpack('<hh',raw('draw_x',4));ys=raw('draw_y');ws=raw('draw_width');hs=raw('draw_height');addresses=struct.unpack('<II',raw('draw_address',8))
        ice=np.asarray([0,1,*([3]*13),15],np.uint8)
        def unpack(address,w,h):
            image=np.frombuffer(data[address:address+w*h//2],np.uint8).reshape(h,w//2)
            return np.stack((image>>4,image&15),axis=-1).reshape(h,w)
        def overlay(image,x,y):
            h,w=image.shape;l=max(0,x);r=min(160,x+w);t=max(15,y);b=min(126,y+h)
            if l>=r or t>=b:return
            src=image[t-y:b-y,l-x:r-x];dst=expected[t:b,l:r];dst[src!=0]=src[src!=0]
        slots=symbols.get('mk_shot_slots',5)
        shots=raw('mk_shot_draw',slots*6);flags=raw('shot_draw_flip',slots)
        sx=struct.unpack('<'+'h'*slots,raw('shot_draw_x',slots*2));sy=struct.unpack('<'+'h'*slots,raw('shot_draw_y',slots*2))
        def shot(p):
            address,w,h=struct.unpack_from('<IBB',shots,p*6)
            if not h:return
            image=unpack(address,w,h)
            if flags[p]&1:image=image[:,::-1]
            if flags[p]&2:image=ice[image]
            overlay(image,sx[p],sy[p])
        # Frozen copies precede actors; ordinary projectiles and forming
        # objects follow them, matching the existing compositor's order.
        for p in range(slots):
            if flags[p]&2:shot(p)
        for p in scene.draw_order():
            image=unpack(addresses[p],ws[p],hs[p])
            if val('flip',p):image=image[:,::-1]
            if ((val('draw_frozen')>>p)&1 if 'draw_frozen' in symbols else val('mk_action',p)==14):image=ice[image]
            overlay(image,xs[p],ys[p])
        for p in range(slots):
            if not flags[p]&2:shot(p)
        packed=np.frombuffer(api.memory('SPIRAM',val('walk_front')*65536,10240),np.uint8).reshape(128,80)
        actual=np.stack((packed>>4,packed&15),axis=-1).reshape(128,160)
        differences=int(np.count_nonzero(actual[15:126]!=expected[15:126]))
        if not allow_blood:assert differences==0,('rendered fighter/background pixels differ',differences)
        for p in (0,1):
            level=val('draw_stamina' if 'draw_stamina' in symbols else 'mk_stamina',p)//2;bar=np.asarray([2]*level+[15]*(24-level),np.uint8)
            if p:bar=bar[::-1]
            left=132 if p else 4
            assert np.array_equal(actual[12,left:left+24],bar),'cached stamina bar differs from current quantized native energy'
        return differences
    guard=symbols['__bss_end']&4095;api.command(f'WRITE_MEM SRAM {guard} '+' '.join(['165']*16))
    for f in (() if only_logic else roster):
        setup(f);records=[];start=cycle();field0=word('vsync_counter');sim0=word('mk_game_ticks')
        if f==profile_fighter:api.command('PROFILE CLEAR');api.command('PROFILE ON')
        for _ in range(presentations):
            run('mk_presented');records.append(dict(cycle=cycle(),field=word('vsync_counter'),simulation=word('mk_game_ticks'),front=val('walk_front'),phase=val('sync_phase'),pulse=val('sync_pulse')))
        if f==profile_fighter:
            api.command('PROFILE OFF');samples=[];pc=0
            while pc<32768:
                part=api.command(f'READ_PROFILE {pc} 32')['samples'];assert part;samples.extend(v for v in part if v['hits']);pc+=len(part)
            functions=[];labels=[]
            for line in getattr(api,'symbol_file',out/'MK.sym').read_text().splitlines():
                v=line.split()
                if len(v) in (3,4) and v[-2].lower()=='t':
                    address=int(v[0],16)//2;name=v[-1].split('.lto_priv.')[0];labels.append((address,name))
                    if len(v)==4:functions.append((address,address+int(v[1],16)//2,name))
            functions.sort();starts=[v[0] for v in functions];labels.sort();label_starts=[v[0] for v in labels];totals={}
            for v in samples:
                at=bisect.bisect_right(starts,v['pc'])-1
                if at>=0 and v['pc']<functions[at][1]:name=functions[at][2]
                else:
                    at=bisect.bisect_right(label_starts,v['pc'])-1;name=labels[at][1] if at>=0 else '<startup>'
                totals[name]=totals.get(name,0)+v['cycles']
            profile=dict(samples=samples,functions=sorted(totals.items(),key=lambda v:-v[1]));report_path.with_name(report_path.stem+'-profile.json').write_text(json.dumps(profile,indent=2)+'\n')
        pixels();elapsed=records[-1]['cycle']-start;gaps=[(b['field']-a['field'])&65535 for a,b in zip([dict(field=field0)]+records,records)]
        measurement=dict(test='steady real presentations and simulation fields',fighter=f,presentations=len(records),updates_per_second=len(records)*28636360/elapsed,video_fields=(records[-1]['field']-field0)&65535,simulation_fields=(records[-1]['simulation']-sim0)&65535,field_gaps=gaps,records=records)
        assert all(gap>=1 for gap in gaps),('multiple swaps in one IRQ field',f,gaps)
        # Publication is gated in scanout-field space across the vsync edge.
        # The first-raster-row probe below verifies actual two-field holds.
        # Observe the kernel's actual visible banks as well as foreground swaps.
        # Count only the latest completed presentation at actual raster entry.
        run('walk_video');display_start=cycle();last=word('mk_presentations');display_records=[];updates=0
        for _ in range(72):
            run('walk_video');run('walk_line');regs=api.command('READ_REGS')['regs']
            assert regs[8]==128,'visible-bank sample missed the first raster row'
            shown=word('mk_presentations');updates+=shown!=last;last=shown
            display_records.append(dict(field=word('vsync_counter'),presentation=shown,bank=regs[3],simulation=word('mk_game_ticks'),cycle=cycle()))
        changed=[b['field'] for a,b in zip(display_records,display_records[1:]) if a['bank']!=b['bank']]
        visible_gaps=[(b-a)&65535 for a,b in zip(changed,changed[1:])]
        assert visible_gaps and min(visible_gaps)>=2,('visible bank replaced before two raster fields',f,changed)
        measurement['visible_bank_field_gaps']=visible_gaps
        measurement.update(scanout_updates=updates,scanout_samples=len(display_records),scanout_updates_per_second=updates*28636360/(cycle()-display_start),scanout_records=display_records)
        if 'draw_front' in symbols:
            logic_delta=(display_records[-1]['simulation']-display_records[0]['simulation'])&65535
            field_delta=(display_records[-1]['field']-display_records[0]['field'])&65535
            assert abs(logic_delta-field_delta)<=1,('logic did not keep the 60 Hz field clock',f,logic_delta,field_delta)
            measurement['logic_scanout_fields']=logic_delta
            measurement['logic_video_fields']=field_delta
            measurement['display_target_hz']=30
        measurements.append(measurement);cases.append({k:v for k,v in measurement.items() if k!='records'})
        report_path.with_name(report_path.stem+'-measurements.json').write_text(json.dumps(measurements,indent=2)+'\n')
        # The kernel's actual raster interval is [253-68-128,253-68).
        # TimeForRow reserves another12 lines before that interval; Present
        # may finish inside this reserve without entering the active raster.
        assert all(v['phase']==0 or v['pulse']<253-68-128 or v['pulse']>=253-68 for v in records),'presentation escaped blanking'
        print(f'Render cadence {f}: {measurement["updates_per_second"]:.2f}/s, gaps {sorted(set(gaps))}',flush=True)
    latency=[]
    for slot,f in enumerate(() if only_logic else roster):
        for p in (0,1):
            for mirror in (False,True):
                setup(f,p,mirror);before=raw('mk_shown',9)[1+p];request_field=word('vsync_counter');request_cycle=cycle();keys=1024|(64 if mirror else 128)
                api.command(f'SET_INPUT {p} {keys} 120')
                for _ in range(8):
                    run('mk_input_ready')
                    if word('mk_input_raw',p)&keys==keys:break
                else:raise AssertionError('physical Run input never reached captured FIFO')
                consumed_field=word('vsync_counter');irq=word('input_irq_tick');age=(irq-val('mk_input_phase'))%12;captured_field=(consumed_field-age)&65535
                run('mk_simulated');assert val('mk_running',p),'captured Run input did not execute'
                for _ in range(5):
                    run('mk_presented');shown=raw('mk_shown',9)[1+p];shown_field=word('vsync_counter')
                    if shown!=before:break
                else:raise AssertionError('captured Run never reached a displayed scene')
                pixels();delta=(shown_field-captured_field)&65535;assert delta<8,'display exceeded FIFO latency bound'
                run('walk_line');regs=api.command('READ_REGS')['regs'];visible_field=word('vsync_counter')
                assert regs[8]==128 and regs[3]==val('walk_front'),'latency probe did not reach the first raster row of the presented bank'
                record=dict(test='physical captured Run to visible native displacement',fighter=f,player=p,mirror=mirror,captured_to_present_fields=delta,captured_to_visible_fields=(visible_field-captured_field)&65535,request_to_present_fields=(shown_field-request_field)&65535,request_to_visible_ms=(cycle()-request_cycle)*1000/28636360,captured_age_at_consume=age)
                latency.append(record);cases.append(record);api.command(f'CLEAR_INPUT {p}')
    # Isolate raster state changes at the normal post-simulation boundary.
    # Their pixels must invalidate both framebuffer histories independently.
    for slot,f in enumerate(() if only_logic else roster):
        for p in (0,1):
            setup(f);points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1]=points[0]+(40<<16);scene.place_roots(points)
            for frozen in (True,False):
                for _ in range(2):
                    run('mk_world_clock_ready');words('frozen_pose',p,word('mk_dispatch_pose',p));pair('mk_action',p,14 if frozen else 0)
                    run('mk_presented');pixels();pair('mk_action',p,0)
            cases.append(dict(test='overlapping frozen/thawed pixels invalidate both buffers',fighter=f,player=p))
        setup(f);points=[scene.q16(i)+(48<<16) for i in (0,1)];points[1]=points[0]+(24<<16);scene.place_roots(points)
        for front in (1,0,1):
            for _ in range(2):
                run('mk_world_clock_ready');scene.write('mk_front_player',[front])
                run('mk_presented');pixels()
        cases.append(dict(test='overlapping sprite order alone invalidates both buffers',fighter=f))
        saved=[scene.q16(i)+(48<<16) for i in (0,1)]
        for hidden in (True,False):
            for _ in range(2):
                run('mk_world_clock_ready');points=list(saved)
                if hidden:points[1]=scene.camera()-(300<<16)
                scene.place_roots(points)
                scene.write('x',struct.pack('<hh',*[((v//65536-(scene.camera()>>16)-48)>>1)&~1 for v in points]))
                run('mk_presented');pixels()
                assert (struct.unpack('<hh',raw('draw_x',4))[1]+val('draw_width',1)<=0)==hidden,'offscreen fixture did not actually hide/restore the opponent'
        cases.append(dict(test='offscreen and restored opponent invalidates both buffers',fighter=f))
        setup(f);p=slot&1;api.command(f'SET_INPUT {p} 16 120');seen=False;clipped=False
        for _ in range(70):
            run('mk_presented');pixels();seen|=bool(val('mk_native_jump',p));clipped|=val('draw_y',p)==15
            if seen:api.command(f'CLEAR_INPUT {p}')
            if seen and not val('mk_native_jump',p):break
        else:raise AssertionError('rendered jump did not finish its native flight/landing')
        assert seen and clipped,'jump test did not exercise the native top clipping'
        api.command(f'CLEAR_INPUT {p}');cases.append(dict(test='jump rise/apex/landing clipping across both buffers',fighter=f,player=p))
        setup(f);scene.set_camera(scene.camera()+(3<<16));scene.write('mk_blood_age',[9,0]);scene.write('mk_blood_heavy',[slot&1,0]);scene.write('mk_blood_flip',[(slot>>1)&1,0]);scene.write('mk_blood_y',[35,0]);scene.write('mk_blood_x',struct.pack('<hh',(scene.camera()>>17)+55,0))
        visible=0
        for _ in range(2):run('mk_presented');visible+=pixels(allow_blood=True)
        assert visible,'blood cleanup fixture never drew visible blood'
        scene.write('mk_blood_age',[0,0])
        for _ in range(2):run('mk_presented');pixels()
        cases.append(dict(test='expired blood restores actors/background in both buffers',fighter=f,heavy=slot&1,mirror=(slot>>1)&1))
    if 'draw_front' in symbols:
        for f in roster:
            setup(f);run('mk_world_clock_ready');run('Row')
            # Force enough original arena/SPI work to cross a field boundary.
            scene.write('full',[1]);scene.write('row_end',[128])
            presentations=word('mk_presentations');tick=word('mk_game_ticks')
            api.command('SET_INPUT 0 2 120')
            for _ in range(5):
                run('mk_input_ready')
                if word('mk_input_raw')&2:break
            else:raise AssertionError('one-field HP did not reach the input FIFO')
            api.command('CLEAR_INPUT 0');run('mk_simulated')
            assert word('mk_presentations')==presentations,'forced redraw did not exercise logic before presentation'
            assert val('mk_action')==1,('captured HP was lost during an unfinished image',f,val('mk_action'))
            assert word('mk_game_ticks')!=tick,'logic waited for drawing to finish'
            run('mk_presented');pixels()
            cases.append(dict(test='captured HP executes during unfinished full redraw; old scene remains coherent',fighter=f))
    if only_logic and 'shot_draw_flip' in symbols:
        for f in roster:
            for p in (0,1):
                for face in (0,1):
                    setup(f);run('mk_world_clock_ready')
                    pair('mk_projectile',p,f+1);pair('mk_projectile_age',p,3);pair('mk_projectile_flip',p,face)
                    # A logic field may run before Row, and Liu's box reaches 166
                    # pixels. Lift the opponent so no fixture shot can hit.
                    t=1-p;pair('mk_action',t,14);pair('mk_stun',t,250);words('mk_prop_y',t,-500);pair('mk_launch_height',t,255)
                    words('mk_projectile_x',p,(scene.camera()>>16)+160);words('mk_projectile_y',p,-40)
                    run('Row')
                    shot=api.memory('SRAM',(symbols['mk_shot_draw']&4095)+p*6,6)
                    assert shot[4] and shot[5],('projectile fixture did not capture visible artwork',f,p,face,list(shot))
                    pair('mk_projectile',p,0);pair('mk_projectile_flip',p,1-face)
                    scene.set_camera(scene.camera()+(8<<16))
                    run('mk_presented');pixels()
                    for _ in range(2):run('mk_presented');pixels()
                    cases.append(dict(test='shot identity/facing survives live removal and camera change; both histories erase it',fighter=f,player=p,face=face))
    assert raw('__bss_end',16)==bytes([165])*16,'render stack guard overwritten'
    result=dict(passed=True,cases=cases,measurements=measurements,latency=latency,latency_goal=dict(captured_to_visible_fields=2,met=all(v['captured_to_visible_fields']<=2 for v in latency),evidence='Inference from MKSONY mk_vblank_int; MKOS process_dispatch irq_timer reset; MKINIT list construction, wait, opposite-buffer PutDispEnv and DrawOTag. PS1 hardware input/scanout latency has not been measured.'),stack_guard_bytes=16)
    print('Render input latency visible fields:',[v['captured_to_visible_fields'] for v in latency],flush=True)
    return result
