"""AVR fixtures for Zol splitting, Gel clinging and the one-time forest chest."""
import json,time,re
from PIL import Image
from export_ladx import rgb_dac
from test_scanout import symbols
from paths import ROOT

def check(api,out,during_frame=None):
    print('Eastern forest: sprite deadline, Zol/Gel combat and chest checks',flush=True)
    s=symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=1):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+3)
    def run_to(n):
        api.command(f'RUN_TO {(s[n] if isinstance(n,str) else n)//2}')
        for _ in range(300):
            state=api.command('RUN_STATUS')
            if state['paused'] and not state['run_target_active']:return api.command('READ_REGS')['cycle']
            time.sleep(.005)
        raise TimeoutError(n)
    assert read('world_room')==0x71
    from pack_sprites import BASE
    atlas=(out/'SPRITES.DAT').read_bytes();effects=(out/'SFX.DAT').read_bytes()
    assert api.memory('SPIRAM',BASE,len(atlas))==atlas,'SPI sprite atlas corrupted before stress test'
    sfx_base=int(re.search(r'#define SFX_BASE (\d+)U',(ROOT/'default/combat/sfx.h').read_text())[1])
    sfx_bank=int(re.search(r'#define SFX_BANK (\d+)U',(ROOT/'default/combat/sfx.h').read_text())[1])
    assert api.memory('SPIRAM',sfx_bank*65536+sfx_base,len(effects))==effects,'SPI effects corrupted before stress test'
    assert read('opening_phase')==3 and not read('jump_time'),('Fixture is still jumping',read('opening_phase'),read('jump_time'))
    assert [api.memory('SRAM',s['actors']+i*6+4,1)[0] for i in (1,2,3)]==[27,27,11]
    # Finish restoring the loaded room's random actor positions before seeding
    # the stress layout. Teleporting six actors in one API write would require
    # both disjoint layouts in the same frame, unlike ordinary movement.
    write('entity_count',[0]);write('actors',[9,9,3,6,0,0]);write('attack',[0]);api.frames(3)
    assert not read('live_error')
    # Keep six enemy/projectile slots visible, unaligned, plus Link's sword.
    # gameplay update, mixer, restore and flush all remain active.
    timing=[]
    raw=(out/'R71.DAT').read_bytes()
    def picture():
        attrs=api.memory('SRAM',s['attributes'],360);pal=api.memory('SRAM',s['live_palette'],128)
        expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;b=raw[cell*32+y%8*4+x%8//2]
                expected.append(pal[attrs[cell]*16+((b>>(0 if x&1 else 4))&15)])
        def overlay(x,y,g):
            at=12408+g*128 if g<48 else 18707+(g-48)*128
            source=raw
            if g>=69:source=(out/'ACTION.DAT').read_bytes();at=(g-69)*128
            for yy in range(16):
                for xx in range(16):
                    c=(source[at+yy*8+xx//2]>>(0 if xx&1 else 4))&15
                    if c:expected[(y+yy)*160+x+xx]=pal[attrs[(y+yy)//8*20+(x+xx)//8]*16+c]
        tick=read('opening_tick',2)
        for i in range(6):
            x,y,d,hp,kind,cooldown=api.memory('SRAM',s['actors']+(i+1)*6,6)
            if not hp:continue
            g=63+((tick>>4)&1) if kind==27 else 65+((tick>>3)&1) if kind==28 else 51+d*2+((tick>>3)&1) if kind==11 else 59+d
            if kind in (27,28):
                phase=(tick+i*17)&63
                if phase<24:y=max(0,y-phase*(24-phase)//32)
            overlay(x,y,g)
        x,y,d=api.memory('SRAM',s['actors'],3)
        phase=0 if read('attack')>11 else 1 if read('attack')>8 else 2
        f=api.memory('FLASH',s['swing_frames']+(d*3+phase)*6,6)
        for i in range(2):
            dx=int.from_bytes(f[2+i*2:3+i*2],'little',signed=True)
            dy=int.from_bytes(f[3+i*2:4+i*2],'little',signed=True)
            overlay(max(0,min(144,x+dx)),max(0,min(112,y+dy)),f[i])
        fb=api.memory('SPIRAM',0x12000,10240)
        actual=[pal[attrs[y//8*20+x//8]*16+((fb[y*80+x//2]>>(0 if x&1 else 4))&15)] for y in range(128) for x in range(160)]
        if actual!=expected:
            diffs=[(i%160,i//160,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b]
            (out/'east-pixel-errors.json').write_text(json.dumps(dict(errors=diffs[:80],count=len(diffs),cached=read('cached_graphic'),sprite=list(api.memory('SRAM',s['sprite'],16)),swing=list(f),invincible=read('invincible'),phase=read('opening_phase'),jump=read('jump_time'),attrs=list(attrs[:20]),tick=tick,actors=list(api.memory('SRAM',s['actors'],42)),attack=read('attack'),interior=read('interior'),room=read('world_room'))))
            for name,values in [('actual',actual),('expected',expected)]:
                im=Image.new('RGB',(160,128));im.putdata(list(map(rgb_dac,values)));im.resize((480,384),Image.Resampling.NEAREST).save(out/f'east-{name}.png')
        assert actual==expected,'Six-slot compositing pixels'
        im=Image.new('RGB',(160,128));im.putdata(list(map(rgb_dac,actual)));im.resize((480,384),Image.Resampling.NEAREST).save(out/'east-stress.png')
    for frame in range(128):
        if during_frame:during_frame(frame)
        kind=27 if frame<64 else 28;extra=int(frame>=64)
        write('actors',[9,9,3,6,0,0,41,25,3,2,kind,20,89,57,2,2,kind,20,121,89,0,2,11,20,49,57,3,1,12,0,105,9,2,extra,28,20,9,81,1,extra,28,20])
        write('attack',[12]);write('invincible',[0]);write('entity_count',[6])
        music_before={n:read(n) for n in ('music_track','music_resume','music_request')}
        begin=run_to('opening_prepare_begin')
        if frame==121:
            from paths import artifact
            trace=[];last=begin
            for line in artifact('combat','.lss').read_text().splitlines():
                m=re.match(r'\s*([0-9a-f]+):.*\bcall\b.*<([^>]+)>',line)
                if m and s['opening_prepare_begin']<int(m[1],16)<s['opening_prepare_end'] and m[2]!='NetFrame':
                    cycle=run_to(int(m[1],16));trace.append(dict(next_call=m[2],cycles=cycle-last));last=cycle
            end=run_to('opening_prepare_end');trace.append(dict(next_call='end',cycles=end-last))
            print('Preparation call trace',trace,flush=True);(out/'east-call-trace.json').write_text(json.dumps(trace,indent=2))
        else:end=run_to('opening_prepare_end')
        if frame in (0,32,64,96):picture()
        deadline=run_to('live_render')
        timing.append(dict(cycles=(end-begin)&0xffffffff,budget=(deadline-begin)&0xffffffff,tiles=read('live_count')))
        if timing[-1]['budget']>=220000:
            print('Extended preparation interval',dict(frame=frame,timing=timing[-1],music_before=music_before,music_after={n:read(n) for n in music_before}),flush=True)
        if read('live_error') or read('live_missed'):
            diag={n:read(n,k) for n,k in (('live_error',1),('live_missed',1),('music_head',1),('music_tail',1),('music_prefetch',4),('music_bytes',4),('music_cached',2),('music_capacity',2),('music_underruns',2),('GbStreamFrameIndex',4),('position',4))}
            diag['ring']=list(api.memory('SRAM',s['music_buffer'],128));diag['timing']=timing[-1]
            (out/'audio-failure.json').write_text(json.dumps(diag,indent=2))
            raise AssertionError((frame,diag))
    print('Eastern forest timing',max(timing,key=lambda t:t['cycles']),'peak tiles',max(t['tiles'] for t in timing),flush=True)
    (out/'east-timing.json').write_text(json.dumps(timing,indent=2))
    assert max(t['tiles'] for t in timing)>=40
    assert all(t['cycles']<t['budget']<220000 for t in timing),max(timing,key=lambda t:t['cycles'])
    # A facing shield blocks a Zol; unshielded contact hurts.
    write('entity_count',[0]);write('attack',[0]);api.command('SET_INPUT 0 1 20');api.frames(3)
    write('actors',[72,96,2,6,0,0,62,96,3,2,27,0]);write('entity_count',[1]);write('opening_tick',[40,0]);write('invincible',[0])
    api.command('SET_INPUT 0 1 12');api.frames(3)
    assert read('shield_use') and api.memory('SRAM',s['actors']+3,1)==b'\6','Zol shield block'
    write('entity_count',[0]);press(0)
    write('actors',[72,96,2,6,0,0,62,96,3,2,27,0]);write('entity_count',[1]);write('opening_tick',[40,0]);write('invincible',[0]);api.frames(3)
    assert api.memory('SRAM',s['actors']+3,1)==b'\5','Zol contact damage'
    # A sword hit splits one Zol into two Gels, including when the spare slot
    # was occupied by an arrow. Each child can subsequently be defeated.
    write('actors',[72,96,2,6,0,0,56,96,3,2,27,0,120,32,0,1,12,0]);write('entity_count',[2])
    write('opening_tick',[40,0]);write('attack',[0]);press(256)
    assert [api.memory('SRAM',s['actors']+i*6+4,1)[0] for i in (1,2)]==[28,28],'Zol split'
    # With free slots, splitting must preserve the live archer and arrow.
    api.frames(22);write('attack',[0])
    write('actors',[72,96,2,6,0,0,56,96,3,2,27,0,120,32,0,2,27,20,121,89,0,2,11,20,49,57,3,1,12,0,0,0,0,0,12,0,0,0,0,0,12,0])
    write('entity_count',[6]);write('opening_tick',[40,0]);press(256)
    assert api.memory('SRAM',s['actors']+28,1)==b'\x0c','Splitting consumed an arrow despite free slots'
    assert sum(api.memory('SRAM',s['actors']+i*6+4,1)==b'\x1c' for i in range(1,7))==2
    api.frames(22);write('attack',[0])
    write('actors',[72,96,2,6,0,0,120,96,3,1,28,20,56,96,0,2,27,0,121,89,0,2,11,20,49,57,3,1,12,0,9,81,0,1,28,20,0,0,0,0,12,0])
    write('opening_tick',[40,0]);press(256)
    assert sum(api.memory('SRAM',s['actors']+i*6+4,1)==b'\x1c' for i in range(1,7))==4,'Both Zols must split'
    assert api.memory('SRAM',s['actors']+27,2)==bytes([1,12]),'Split pairs lost the arrow'
    api.frames(22);write('actors',[72,96,2,6,0,0,56,96,3,1,28,0]);write('entity_count',[1]);write('attack',[0]);press(256)
    assert api.memory('SRAM',s['actors']+9,1)==b'\0','Gel sword hit'
    write('attack',[0]);press(0)
    write('actors',[72,96,3,6,0,0,72,96,2,1,28,0]);write('opening_tick',[40,0]);api.frames(3)
    assert api.memory('SRAM',s['actors']+11,1)[0]>=128,'Gel did not cling'
    assert api.memory('SRAM',s['actors']+3,1)==b'\6','Gel should slow, not damage'
    start_x=api.memory('SRAM',s['actors'],1)[0]
    api.command('SET_INPUT 0 128 8');api.frames(8)
    assert 3<=api.memory('SRAM',s['actors'],1)[0]-start_x<=5,'Clinging Gel did not slow walking'
    api.frames(50)
    assert api.memory('SRAM',s['actors']+11,1)[0]<128,'Gel did not release'
    write('entity_count',[0]);write('actors',[64,96,1,6,0,0]);write('attack',[0]);write('invincible',[0]);press(0)
    slot=read('selection');before=api.memory('SRAM',s['seashells']+slot,1)[0]
    press(256);api.frames(10)
    assert read('dialogue')==11 and read('forest_chests')&(1<<slot),'Chest did not open'
    assert read('music_track')==0x10 and read('music_resume'),'Original item fanfare missing'
    assert api.memory('SRAM',s['seashells']+slot,1)==bytes([before+1])
    for _ in range(30):
        if not read('dialogue'):break
        press(256)
    assert not read('dialogue'),'Chest dialogue stuck'
    raw=(out/'R71.DAT').read_bytes()
    for i,cell in enumerate((208,209,228,229)):
        patch=raw[21395+i*33:21395+(i+1)*33]
        assert api.memory('SPIRAM',cell*32,32)==patch[1:],'Open chest backing pixels'
        assert api.memory('SPIRAM',11520+cell,1)==patch[:1],'Open chest palette'
    press(256)
    assert not read('dialogue') and api.memory('SRAM',s['seashells']+slot,1)==bytes([before+1]),'Chest awarded twice'
    api.screenshot(out/'forest-chest.bmp')
    result=dict(passed=True,zol_split=True,gel_sword_hit=True,gel_cling_and_release=True,zol_damage=True,shield_block=True,chest_once=True,
        treasure_sound=True,max_tiles=max(t['tiles'] for t in timing),worst=max(timing,key=lambda t:t['cycles']),frames=len(timing))
    (out/'east-results.json').write_text(json.dumps(result,indent=2))
    return result

