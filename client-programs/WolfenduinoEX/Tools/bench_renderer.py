"""Fixed-world renderer A/B benchmark and byte-for-byte framebuffer regression.
Set WOLF_RENDER_BENCH=baseline to record, then a distinct name to compare.
The same engine and bank-0 fixture is restored before each rendered view.
Menu/queue pointers in the engine fixture are not consumed: scene setup rebuilds
all renderer queue entries before use. No game update executes during timing.
"""
from pathlib import Path
import os,json,hashlib,statistics

def capture(api,symbols,layout,out,check):
    folder=out.parent/'render-bench';folder.mkdir(exist_ok=True)
    name=os.environ['WOLF_RENDER_BENCH']
    def stop(stage):
        api.command(f'RUN_TO {symbols["WolfProfile_"+stage]//2}');api.wait()
        return api.command('READ_REGS')['cycle']
    def write(region,address,data):
        for p in range(0,len(data),128):
            a=address+p
            if region=='SRAM':a &= 4095
            api.command(f'WRITE_MEM {region} {a} '+' '.join(map(str,data[p:p+128])))
    stop('scene_begin')
    if name=='baseline':
        (folder/'engine.bin').write_bytes(api.memory('SRAM',symbols['engine'],layout['engine_size']))
        (folder/'world.bin').write_bytes(api.memory('SPIRAM',0,65536))
    state=(folder/'engine.bin').read_bytes();world=(folder/'world.bin').read_bytes()
    assert len(state)==layout['engine_size']
    row_flags=bytes(int(any(v!=255 for v in world[base+z*64:base+(z+1)*64]))
                    for base in (0x6000,0x7000,0x8000) for z in range(64))
    # Preserve conservative marks already accumulated during normal gameplay.
    live_flags=api.memory('SPIRAM',0xb000,192)
    row_flags=bytes(int(a or b) for a,b in zip(row_flags,live_flags))
    # Check the original spawn and a half-cell offset, through all eight octants.
    records=[]
    for offset in (0,16):
        for angle in range(0,256,32):
            for repeat in range(2):
                if records:stop('scene_begin')
                modified=bytearray(state)
                modified[layout['player']+layout['direction']]=angle
                # Player x is the first signed 16-bit member; use a fixed fixture.
                x=int.from_bytes(state[layout['player']:layout['player']+2],'little')
                modified[layout['player']:layout['player']+2]=(x+offset).to_bytes(2,'little')
                write('SRAM',symbols['engine'],modified);write('SPIRAM',0,world[:0xa000]);write('SPIRAM',0xb000,row_flags)
                # The crosshair now alternates rendered frames rather than
                # simulation ticks; it lives outside the engine fixture.
                for symbol,address in symbols.items():
                    if symbol.startswith('sightPhase.'):
                        write('SRAM',address,b'\0')
                t0=api.command('READ_REGS')['cycle']
                t1=stop('scene_end');t2=stop('raster_begin')
                pieces={};previous=t2
                if 'WolfProfile_walls_end' in symbols:
                    for stage in ('background_end','walls_end','sprites_end','weapon_end'):
                        now=stop(stage);pieces[stage]=(now-previous)&0xffffffff;previous=now
                t3=stop('raster_end')
                if pieces:pieces['hud_end']=(t3-previous)&0xffffffff
                pixels=api.memory('SRAM',int.from_bytes(api.memory('SRAM',symbols['sBuffer'],2),'little'),1024)
                key=f'x{offset}-a{angle}-r{repeat}'
                expected=folder/(key+'.bin')
                if name=='baseline':expected.write_bytes(pixels)
                elif not os.environ.get('WOLF_BENCH_ALLOW_CHANGED_PIXELS'):
                    if pixels!=expected.read_bytes():
                        (folder/(name+'-'+key+'-actual.bin')).write_bytes(pixels)
                    assert pixels==expected.read_bytes(),f'Framebuffer mismatch: {key}'
                if os.environ.get('WOLF_BENCH_COMPARE_JSON'):
                    prior=json.loads((folder/(os.environ['WOLF_BENCH_COMPARE_JSON']+'.json')).read_text())
                    expected_hash=next(v['pixel_sha256'] for v in prior['views'] if v['view']==key)
                    assert hashlib.sha256(pixels).hexdigest()==expected_hash, f'PVS changed pixels: {key}'
                check()
                records.append(dict(parts=pieces,view=key,scene_cycles=(t1-t0)&0xffffffff,raster_cycles=(t3-t2)&0xffffffff,
                    pixel_sha256=hashlib.sha256(pixels).hexdigest()))
            print(f'Render benchmark {name}: offset {offset}, angle {angle} passed',flush=True)
    result=dict(passed=True,pixel_comparison=bool(os.environ.get('WOLF_BENCH_COMPARE_JSON')) or not bool(os.environ.get('WOLF_BENCH_ALLOW_CHANGED_PIXELS')),comparison_fixture=os.environ.get('WOLF_BENCH_COMPARE_JSON','baseline'),rom_sha256=hashlib.sha256((out/'Wolfenduino.bin').read_bytes()).hexdigest(),
        views=records,mean_scene_cycles=statistics.mean(r['scene_cycles'] for r in records),
        mean_raster_cycles=statistics.mean(r['raster_cycles'] for r in records))
    if records[0]['parts']: result['mean_parts']={k:statistics.mean(r['parts'][k] for r in records) for k in records[0]['parts']}
    (folder/(name+'.json')).write_text(json.dumps(result,indent=2)+'\n')
    print(json.dumps({k:v for k,v in result.items() if k!='views'},indent=2),flush=True)
