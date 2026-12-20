"""Debugger stage timing on the shipped ROM; optional SPI-count diagnostic build.

Run WOLF_PROFILE=1 with check_game_emulator.py. Marker labels emit no AVR code.
Cycle deltas include video/audio interrupts; SPI counts cover foreground wrapper
calls only, excluding scanout assembly. Counters wrap at 65536 and are sampled
per stage. Diagnostic counters add overhead, so normal-build timings are primary.
"""
import hashlib,json,statistics

def capture(api,symbols,out,rd,check):
    stages=['frame_begin','update_begin','update_end','scene_begin','scene_end',
            'raster_begin','raster_end','wait_begin','wait_end']
    if 'WolfProfile_frame_lists_end' in symbols:
        stages[2:2]=['frame_lists_end','players_end','map_update_end','actors_end']
    counters='WolfProfile_spi' in symbols
    def stop(name):
        api.command(f'RUN_TO {symbols["WolfProfile_"+name]//2}');api.wait()
        tick=api.command('READ_REGS')['cycle']
        counts=[rd('WolfProfile_spi',12)] if counters else []
        if counts: counts=[(counts[0]>>(16*i))&65535 for i in range(6)]
        return tick,counts
    rows=[]
    for scene,mask in [('stationary',0),('turning',128)]:
        api.command(f'SET_INPUT 0 {mask} 6000')
        for frame in range(12):
            prev,old=stop(stages[0]);segments={};transfers={}
            for stage in stages[1:]:
                now,new=stop(stage)
                segments[stage]=(now-prev)&0xffffffff
                if counters:transfers[stage]=[(b-a)&65535 for a,b in zip(old,new)]
                prev,old=now,new
            check();rows.append(dict(scene=scene,cycles=segments,spi=transfers))
    api.command('SET_INPUT 0 0 1')
    report=dict(counter_build=counters,clock_hz=28636360,frames=rows,
        rom_sha256=hashlib.sha256((out/'Wolfenduino.bin').read_bytes()).hexdigest(),
        mean_cycles={scene:{s:round(statistics.mean(r['cycles'][s] for r in rows if r['scene']==scene)) for s in stages[1:]} for scene in ('stationary','turning')})
    (out/('profile-spi.json' if counters else 'profile-timing.json')).write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k!='frames'},indent=2),flush=True)
