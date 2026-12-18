"""Time list building with identical engine/world fixtures on each build."""
import os,json,hashlib,statistics

def capture(api,symbols,layout,out,check):
    folder=out.parent/'render-bench'
    state=(folder/'engine.bin').read_bytes()
    world=(folder/'world.bin').read_bytes()[:0xa000]
    name=os.environ['WOLF_WORLD_BENCH'];rows=[]
    cache_fixture=bool(os.environ.get('WOLF_WORLD_CACHE_FIXTURE'))
    cache_address=symbols.get('World_frameCache')
    row_flags=bytes(int(any(v!=255 for v in world[base+z*64:base+(z+1)*64]))
                    for base in (0x6000,0x7000,0x8000) for z in range(64))
    # Preserve conservative marks already accumulated during normal gameplay.
    live_flags=api.memory('SPIRAM',0xb000,192)
    row_flags=bytes(int(a or b) for a,b in zip(row_flags,live_flags))
    def stop(stage):
        api.command(f'RUN_TO {symbols["WolfProfile_"+stage]//2}');api.wait()
        return api.command('READ_REGS')['cycle']
    def write(region,address,data):
        for i in range(0,len(data),128):
            a=address+i
            if region=='SRAM':a &= 4095
            api.command(f'WRITE_MEM {region} {a} '+' '.join(map(str,data[i:i+128])))
    for offset in (0,64):
        previous_lists=None
        for trial in range(8):
            stop('update_begin')
            modified=bytearray(state)
            x=int.from_bytes(state[layout['player']:layout['player']+2],'little')
            modified[layout['player']:layout['player']+2]=(x+offset).to_bytes(2,'little')
            if cache_fixture and previous_lists is not None:
                modified[layout['world']:layout['menu']]=previous_lists
            write('SRAM',symbols['engine'],modified);write('SPIRAM',0,world);write('SPIRAM',0xb000,row_flags)
            if cache_fixture and cache_address is not None:
                # Explicitly restore the cache along with this single-player
                # fixture: one cold build and seven unchanged-world reuses.
                player=layout['player']
                cx=int.from_bytes(modified[player:player+2],'little',signed=True)>>5
                cz=int.from_bytes(modified[player+2:player+4],'little',signed=True)>>5
                write('SRAM',cache_address,bytes((cx&255,cz&255,0,0,8 if trial else 0)))
            before=api.command('READ_REGS')['cycle']
            after=stop('frame_lists_end');check()
            lists=api.memory('SRAM',symbols['engine']+layout['world'],layout['menu']-layout['world'])
            previous_lists=lists
            rows.append(dict(offset=offset,trial=trial,cycles=(after-before)&0xffffffff,lists_sha256=hashlib.sha256(lists).hexdigest()))
        print(f'World benchmark {name}: offset {offset} complete',flush=True)
    baseline=folder/'world-before.json'
    if name!='before':
        prior=json.loads(baseline.read_text())['views']
        assert [v['lists_sha256'] for v in prior]==[v['lists_sha256'] for v in rows]
    report=dict(passed=True,views=rows,mean_cycles=statistics.mean(v['cycles'] for v in rows),
                rom_sha256=hashlib.sha256((out/'Wolfenduino.bin').read_bytes()).hexdigest())
    if cache_fixture:
        report.update(cache_enabled=cache_address is not None,
            mean_cold_cycles=statistics.mean(v['cycles'] for v in rows if not v['trial']),
            mean_warm_cycles=statistics.mean(v['cycles'] for v in rows if v['trial']))
    (folder/f'world-{name}.json').write_text(json.dumps(report,indent=2)+'\n')
    print({k:v for k,v in report.items() if k!='views'},flush=True)
