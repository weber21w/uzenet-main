"""Collect the Full Moon Cello, read both dialogs and return outside."""
import time
from pathlib import Path
from boss_pixels import check as check_pixels
ROOT=Path(__file__).resolve().parents[1]


def check(api,enter,t,into=None):
    def symbols(folder,file):
        return {n:int(a,16)&65535 for line in (ROOT/f'default/{folder}/{file}.sym').read_text().splitlines()
                if len(v:=line.split())==3 for a,_,n in (v,)}
    s=symbols('chain-boss','boss');p=symbols('chain-overworld','combat')
    programs={id(d):(ROOT/f'default/{folder}/{file}.bin').read_bytes()
              for d,folder,file in ((s,'chain-boss','boss'),(t,'chain-tail','combat'),(p,'chain-overworld','combat'))}
    probe=next(i for i in range(min(map(len,programs.values()))) if len({b[i] for b in programs.values()})==3)
    def read(d,name,n=1):return api.memory('SRAM',d[name],n)
    def run(d,name):
        api.command(f'RUN_TO {d[name]//2}')
        for _ in range(1000):
            st=api.command('RUN_STATUS')
            if st['paused'] and not st['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(name)
    def healthy(d):
        assert read(d,'live_error')==read(d,'live_missed')==read(d,'chain_error')==b'\0',{k:list(read(d,k)) for k in ('live_error','live_missed','chain_error')}
        assert read(d,'music_underruns',2)==bytes(2)
    def await_scene(d,room,interior=240):
        program=programs[id(d)]
        for fields in range(20,2020,20):
            api.frames(20)
            if api.command('READ_REGS')['pc']>=0x7800:continue
            if api.command('MEM_REGIONS')['regions']['FLASH']<len(program):continue
            if api.memory('FLASH',probe,1)!=program[probe:probe+1]:continue
            if read(d,'world_room')!=bytes([room]) or read(d,'interior')!=bytes([interior]):continue
            if read(d,'live_enabled')!=b'\x01' or read(d,'chain_resumed')!=b'\x01':continue
            run(d,'boss_prepare_end' if d is s else 'opening_prepare_end');healthy(d)
            assert api.memory('FLASH',0,len(program))==program
            return fields
        raise AssertionError(('Cello scene did not start',room,interior,api.command('READ_REGS')))
    def press(mask,n=2):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+2)
        run(s,'boss_prepare_end');healthy(s)
    if into is None:
        enter(6);api.command('SET_INPUT 0 16 100')
        into=await_scene(s,1)
    print('Bundled Cello room started',flush=True)
    assert read(s,'boss_scene')==b'\x01' and read(s,'boss_reward')==b'\0'
    assert read(s,'max_health',3)==bytes([8,6,6])
    assert read(s,'music_track')==bytes([0x18])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([127,0,0])
    for name,bank,at in (('CELLO.DAT',0,0),('OBTAIN.GBR',1,0x9200),('CELLO.GBR',1,0xa000)):
        data=(ROOT/'default/boss'/name).read_bytes();assert api.memory('SPIRAM',(bank<<16)+at,len(data))==data,name
    for _ in range(16):
        press(0,8);check_pixels(api,s)
    print('Cello background and color cycling passed',flush=True)
    # Walk back out, then return before collecting: no instrument/health changes.
    api.command('SET_INPUT 0 32 4');await_scene(t,5)
    assert api.memory('SPIRAM',0x10f53,3)==bytes([127,0,0])
    api.command('SET_INPUT 0 16 4');await_scene(s,1)
    # Leave the narrow doorway before approaching the instrument.
    press(16,16)
    x=read(s,'actors',1)[0]
    if x!=64:press(128 if x<64 else 64,abs(x-64))
    press(16,80)
    assert read(s,'boss_reward')==b'\x01',list(read(s,'actors',12))
    assert read(s,'music_track')==bytes([0x1b])
    held=read(s,'actors',2)
    press(32|256,8)
    assert read(s,'actors',2)==held and read(s,'actors',6)[4]==0
    for _ in range(100):
        if read(s,'dialogue')!=b'\0':break
        press(0,1)
    else:raise AssertionError('Cello pickup message did not appear')
    assert api.memory('SPIRAM',0x10f53,3)==bytes([255,0,0])
    def dismiss():
        pages=[]
        for _ in range(30):
            if read(s,'dialogue')==b'\0':return pages
            press(256)
            if read(s,'dialogue')!=b'\0' or read(s,'boss_reward')[0]<4:check_pixels(api,s)
            page=read(s,'dialogue_page')[0]
            if read(s,'dialogue')!=b'\0' and read(s,'dialogue_char')==bytes([32]):
                pages.append(page)
                label='pickup' if read(s,'boss_reward')==bytes([1]) else f'hint-{page}'
                api.screenshot(ROOT/f'default/chain-boss/cello-{label}.png')
            press(0);press(256);press(0)
        raise AssertionError('Cello dialogue did not finish')
    pickup_pages=dismiss()
    print('Cello pickup message and holding pose passed',flush=True)
    for _ in range(100):
        if read(s,'boss_reward')==bytes([2]):break
        press(0,8)
    else:raise AssertionError(('Cello melody did not start',list(read(s,'music_track')),list(read(s,'music_end',2)),list(read(s,'GbStreamFrameIndex',4))))
    assert read(s,'music_track')==bytes([0x20])
    frames=[]
    for _ in range(200):
        if read(s,'boss_reward')!=bytes([2]):break
        start=run(s,'boss_prepare_begin');end=run(s,'boss_prepare_end');frames.append(end-start)
        healthy(s);check_pixels(api,s)
    # Allow the remaining melody fields to advance without changing input.
    while read(s,'boss_reward')==bytes([2]):press(0,8)
    assert read(s,'boss_reward')==bytes([3]);check_pixels(api,s)
    print('Cello melody and particles passed',flush=True)
    for _ in range(80):
        press(0,8)
        check_pixels(api,s)
        if read(s,'dialogue')!=b'\0':break
    else:raise AssertionError('Swamp hint did not appear')
    assert read(s,'boss_reward')==bytes([4])
    hint_pages=dismiss()
    outside=await_scene(p,0xd3,0)
    assert read(p,'actors',4)==bytes([96,18,0,8]),list(read(p,'actors',6))
    assert read(p,'max_health',3)==bytes([8,6,6])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([255,0,0])
    from check_world_feather import check as check_feather
    feather=check_feather(api,p)
    from check_world_ledges import check as check_ledges
    ledges=check_ledges(api,p)
    from check_post_tail_owl import check as check_owl
    owl=check_owl(api,p)
    from check_hideout import check as check_hideout
    hideout=check_hideout(api,p)
    api.command('SET_INPUT 0 16 8');await_scene(t,22)
    assert api.memory('SPIRAM',0x10f56,3)==bytes([3,0,0])
    hideout['rescue_survives_dungeon_reentry']=True
    assert read(t,'owl_seen')[0]&(8<<read(t,'selection')[0])
    # The acquired instrument must remain gone on a native room re-entry.
    enter(6);api.command('SET_INPUT 0 16 100');api.frames(200)
    run(t,'opening_prepare_end');healthy(t)
    assert read(t,'world_room')==bytes([1])
    assert api.memory('FLASH',0,len(programs[id(t)]))==programs[id(t)]
    assert read(t,'max_health',3)==bytes([8,6,6])
    assert api.memory('SPIRAM',0x10f53,3)==bytes([255,0,0])
    api.command('SET_INPUT 0 32 8');api.frames(200)
    run(t,'opening_prepare_end');healthy(t)
    assert read(t,'world_room')==bytes([5]),('Empty instrument room exit',list(read(t,'world_room')),list(read(t,'actors',6)))
    assert api.memory('FLASH',0,len(programs[id(t)]))==programs[id(t)]
    assert max(frames)<212800,max(frames)
    print(f'Full Moon Cello pickup, both dialogs, melody, fade and overworld return passed at {max(frames)} cycles',flush=True)
    return {'enter_frames_upper_bound':into,'outside_frames_upper_bound':outside,
            'pickup_pages':pickup_pages,'hint_pages':hint_pages,'original_assets_and_music':True,
            'native_backout_and_reentry':True,'acquired_instrument_gone_on_reentry':True,
            'selected_file_health_and_instrument_preserved':True,'source_pixels_checked':True,
            'particle_render_worst_cycles':max(frames),'post_tail_owl':owl,'world_feather':feather,'world_ledges':ledges,'bowwow_hideout':hideout}
