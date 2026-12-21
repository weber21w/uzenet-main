"""Trace actual render handoffs, bounded by this update's frame-ready label."""
import hashlib

def trace_update(api, symbols):
    names = ('gauntlet_update_begin','gauntlet_monsters_end','PlayerSpritesDraw',
             'RenderCheckpoint','gauntlet_partial_ready','RenderResume',
             'gauntlet_draw_shots','gauntlet_draw_hud','gauntlet_frame_ready',
             'PlayerTick','NesActorScan','NesCache','ActorTimers','FireballsTick','LevelWallTick')
    targets = {symbols[name]//2:name for name in names}
    returns = {}
    events = []
    timings = {}
    def record(name, regs):
        ram = api.memory('SRAM',0,4096)
        def get(key, size=1):
            return int.from_bytes(bytes(ram[(symbols[key]+i)&4095] for i in range(size)), 'little')
        cache=bytes(ram[(symbols['s240_cache']+i)&4095] for i in range(1952))
        row = dict(event=name,cycle=regs['cycle'],pc=regs['pc']*2,
                   phase=get('sync_phase'),pulse=get('sync_pulse'),first_line=get('first_render_line'),
                   cache_sha256=hashlib.sha256(cache).hexdigest(),frames=get('s240_frames',2),missed=get('s240_missed'),yields=get('s240_yields'),
                   busy=get('s240_busy'),sprites=get('sprite_count'),flags=get('sync_flags'),
                   timer1=int.from_bytes(api.memory('IO',132,2),'little'))
        if name in ('RenderCheckpoint','PlayerTick','NesActorScan','NesCache'):
            if name=='RenderCheckpoint':row['reserve']=regs['regs'][24]
            if name=='NesCache':row['mode']=regs['regs'][24]
            address=int.from_bytes(bytes(ram[(regs['sp']+i)&4095] for i in (1,2)),'big')
            row['caller']=address*2
            assert address not in returns, 'Nested checkpoint return'
            returns[address]=(len(events),name)
            api.command(f'BREAK SET {address}')
        elif name.endswith('_return'):
            row['value']=regs['regs'][24]
            row['entry_event']=returns.pop(regs['pc'])[0]
            if name=='RenderCheckpoint_return':
                assert row['cache_sha256']==events[row['entry_event']]['cache_sha256'], 'Checkpoint mutated live cache'
                assert row['busy']==events[row['entry_event']]['busy'], 'Checkpoint changed ownership mode'
                row['cache_preserved']=True
        if name=='gauntlet_partial_ready':
            assert row['busy']==0, 'Published while busy'
            colors=bytes(ram[(symbols['hero_colors']+i)&4095] for i in range(16))
            expected=bytearray()
            for i in range(16):
                expected.append(colors[i])
                for j in range(i+1,16):expected.extend((colors[i],colors[j]))
            expected.append(colors[0])
            actual=bytes(ram[(symbols['s240_pair_lut']+i)&4095] for i in range(257))
            assert actual==expected, 'Invalid palette at publication'
            row['palette_valid']=True
        events.append(row)
        timings[name]=regs['cycle']
    def registers():
        regs=api.command('READ_REGS')
        regs['pc']&=0x7fff  # Emulator's fast core keeps wrap bits above the PC.
        return regs
    api.command('BREAK CLEAR ALL')
    try:
        for address in targets:api.command(f'BREAK SET {address}')
        regs=registers()
        assert regs['pc']==symbols['gauntlet_update_begin']//2
        for _ in range(200):
            pc=regs['pc']
            name=targets.get(pc,returns[pc][1]+'_return' if pc in returns else None)
            assert name is not None, ('Unexpected trace stop',regs)
            assert not events or name!='gauntlet_update_begin', 'Trace crossed update boundary'
            record(name,regs)
            if name=='gauntlet_frame_ready':
                assert not returns, 'Unfinished checkpoint'
                return events,timings
            api.command(f'BREAK CLEAR {pc}')
            api.command('STEP_INTO');api.wait()
            if pc in targets:api.command(f'BREAK SET {pc}')
            api.command('RESUME');api.wait()
            regs=registers()
        raise AssertionError('Too many render events')
    finally:
        api.command('BREAK CLEAR ALL')
