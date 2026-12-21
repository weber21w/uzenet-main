"""Coastal route, original event thresholds, shield interactions and scanout."""
import json
from PIL import Image
from test_scanout import symbols
from export_ladx import rgb_dac
from original_hud import render as hud_reference
from coast_route import route

def check(api,out):
    s=symbols('combat');shots=[]
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=2,wait=4):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        assert not read('live_error'),read('live_error')
    def picture(label):
        raw=(out/f'R{read("world_room"):02X}.DAT').read_bytes();pal=api.memory('SRAM',s['live_palette'],128);attrs=raw[11520:11880]
        expected=[]
        for y in range(144):
            for x in range(160):
                cell=y//8*20+x//8;b=raw[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                expected.append(pal[attrs[cell]*16+c])
        def draw(x,y,g):
            sp=raw[12408+g*128:12408+(g+1)*128]
            for yy in range(16):
                for xx in range(16):
                    b=sp[yy*8+xx//2];c=b&15 if xx&1 else b>>4
                    if c:expected[(y+yy)*160+x+xx]=pal[attrs[(y+yy)//8*20+(x+xx)//8]*16+c]
        actors=[api.memory('SRAM',s['actors']+i*6,6) for i in range(5)];tick=read('opening_tick',2)
        for a in actors[1:read('entity_count')+1]:
            x,y,d,hp,typ,f=a
            if hp:draw(x,y,29+(tick>>4&3) if typ==197 else 33+d*2+(tick>>3&1))
        if read('world_room')==242 and not read('swords')&bit:draw(80,80,45)
        if not read('invincible')&4:draw(actors[0][0],actors[0][1],read('opening_graphic'))
        if read('opening_phase')==5:draw(actors[0][0],max(0,actors[0][1]-16),45)
        expected[128*160:]=hud_reference(actors[0][3],read('wallets',2),bool(read('shields')&bit),bool(read('swords')&bit))
        path=out/f'coast-{label}.bmp';api.screenshot(path);src=Image.open(path).convert('RGB')
        actual=[src.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(144) for x in range(160)]
        im=Image.new('RGB',(160,144));im.putdata(actual);im.resize((480,432),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
        desired=list(map(rgb_dac,expected));errors=sum(a!=b for a,b in zip(actual,desired))
        if errors:
            im.putdata(desired);im.resize((480,432),Image.Resampling.NEAREST).save(out/f'coast-{label}-expected.png')
        assert not errors,(label,errors)
        shots.append(label)
    def close_dialog():
        for _ in range(60):
            if not read('dialogue'):return
            press(256)
        raise AssertionError('Dialogue stuck')
    press(4,wait=120);press(256,wait=120)
    write('actors',[72,95]);press(32,wait=120)
    assert read('world_room')==0xa2 and read('opening_room')==1
    bit=1<<read('selection')
    guard_start=s['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
    for a in range(guard_start,guard_end,64):api.command(f'WRITE_MEM SRAM {a} '+' '.join(['165']*min(64,guard_end-a)))
    # Traverse the real collision geometry with enemies removed only for this
    # deterministic route check. Entity interactions are exercised below.
    write('swords',[bit]);write('owl_seen',[bit])
    steps=route();groups=[]
    for step in steps:
        if groups and step['frames']==1 and groups[-1]['frames']<100 and groups[-1]['mask']==step['mask'] and groups[-1]['start'][0]==groups[-1]['end'][0] and groups[-1].get('walking'):
            groups[-1]['end']=step['end'];groups[-1]['frames']+=1
        else:groups.append(dict(step,walking=step['frames']==1))
    visited=[]
    for g in groups:
        for i in range(read('entity_count')):write('actors',[0],(i+1)*6+3)
        tick_before=read('opening_tick',2);frame_before=read('vsync_counter',2)
        # A jump consumes its triggering frame plus 32 motion frames.
        press(g['mask'],g['frames'],120 if g['start'][0]!=g['end'][0] else 4)
        state=(read('world_room'),*api.memory('SRAM',s['actors'],2))
        assert state==tuple(g['end']),('Route',g,state,read('jump_time'),read('live_missed'),read('music_underruns',2),
            (read('opening_tick',2)-tick_before)&65535,(read('vsync_counter',2)-frame_before)&65535)
        if state[0] not in visited:visited.append(state[0])
    picture('beach')
    # Shield pushing is directional, slow (3/16 pixel per collision), and
    # protects Link; unshielded contact must still damage him.
    # Latch B before placing an overlapping enemy: the kernel samples the pad
    # at VBlank, so newly queued API input is not visible to an earlier tick.
    api.command('SET_INPUT 0 1 64');api.frames(3);assert read('shield_use')
    write('actors',[80,64,0,6,0,0]);write('actors',[80,74,0,2,197,0],6);write('entity_count',[1]);write('invincible',[0])
    press(33,32,0);assert api.memory('SRAM',s['actors']+7,1)[0]>74
    assert api.memory('SRAM',s['actors']+3,1)==b'\6',dict(actors=list(api.memory('SRAM',s['actors'],12)),shield_use=read('shield_use'),shields=read('shields'),selection=read('selection'),buttons=read('previous_buttons',2),invincible=read('invincible'))
    # Hold the shield without movement for capture. RUN_FRAMES can stop after
    # preparing the next pose but before displaying it; use a stable pose and
    # a point away from the urchin's 16-frame animation boundary.
    api.command('SET_INPUT 0 1 32');api.frames(3)
    for _ in range(16):
        if read('opening_tick',2)&15==2:break
        api.frames(1)
    picture('shield-push')
    write('actors',[80,64,0,6,0,0]);write('actors',[80,74,0,2,197,0],6);write('invincible',[0]);press(0)
    assert api.memory('SRAM',s['actors']+3,1)==b'\5'
    write('entity_count',[0]);api.command('SET_INPUT 0 1 64');api.frames(3)
    write('actors',[80,64,1,6,0,0]);write('actors',[80,74,0,2,197,0],6);write('entity_count',[1]);write('invincible',[0]);api.frames(3)
    assert api.memory('SRAM',s['actors']+3,1)==b'\5', 'Shield must not protect behind Link'
    write('actors',[80,64,0,6,0,0]);write('actors',[80,82,0,2,9,0],6);press(256)
    assert api.memory('SRAM',s['actors']+9,1)==b'\0'
    # Original F2 owl region: X in [40,70), Y >= 44 in GB coordinates.
    write('entity_count',[0]);write('swords',[0]);write('owl_seen',[0]);write('invincible',[0]);write('actors',[56,52,0,6,0,0])
    press(0,wait=120);assert read('dialogue')==7
    close_dialog();api.frames(120);assert read('owl_seen')&bit
    write('actors',[80,68,0,6,0,0]);press(32)
    assert read('opening_phase')==7 and read('swords')&bit
    for _ in range(60):
        if read('dialogue')==8:break
        api.frames(4)
    else:raise AssertionError('Sword pickup dialogue did not follow its hold animation')
    close_dialog()
    # Video stays enabled during the music load now. The first animation tick
    # marks the return to gameplay, so measure the original 82-tick pose there.
    for _ in range(240):
        assert read('live_enabled') and not read('live_error') and not read('live_missed')
        if read('opening_phase')==5 and read('opening_tick',2)>0:break
        api.frames(1)
    else:raise AssertionError('Sword pose did not resume after music load')
    api.frames(3);picture('sword')
    api.frames(100);assert read('opening_phase')==3
    assert not read('live_missed'),read('live_missed')
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,untouched
    result=dict(passed=True,route_rooms=visited,route_frames=sum(g['frames'] for g in groups),shield_push=True,contact_damage=True,sword_attack=True,owl_and_sword=True,pictures=shots,pixels_verified=len(shots)*23040,stack_guard_untouched_bytes=untouched,geometry_test_enemies_disabled=True)
    (out/'coast-results.json').write_text(json.dumps(result,indent=2))
    return result
