"""Native Stalfos room checks, reached through the real powder gate fixture."""
import json
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick,times,guards):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    assert read('entity_count')==b'\2'
    assert read('actors',18)[10]==30 and read('actors',18)[16]==26
    assert api.memory('SPIRAM',0x10f60,1)==b'\xa7'
    if getattr(api,'bottle_south_fixture',False):
        from check_bottle_south import check as south_check
        return south_check(api,s,tick,times,guards)
    if getattr(api,'bottle_mimic_fixture',False):
        from check_bottle_mimic import check as mimic_check
        return mimic_check(api,s,tick,times,guards)
    if getattr(api,'bottle_east_fixture',False):
        from check_bottle_east import check as east_check
        return east_check(api,s,tick,times,guards)
    if getattr(api,'bottle_west_fast',False):
        from check_bottle_west import earn_key
        result=earn_key(api,s,tick)
        guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
        untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('West stack guard',untouched)
        print('Bottle gameplay guard and steady-track peak',untouched,max(times),flush=True)
        assert max(times)<212800,max(times)
        result.update(stack_guard_untouched_bytes=untouched,worst_cycles=max(times),music_track_load_intervals=api.bottle_music_load_samples,timing_scope='steady-track gameplay; controlled track loads recorded separately');return result
    from export_bottle_stalfos import source
    g=source(0x32)[0]['g'];g.call(0x6cce,1);slot=1
    for at in range(0xc200,0xc490,16):g.write(at+slot,0)
    for at,v in {0xc201:88,0xc211:64,0xc281:5,0xc3a1:26,0xc341:18,0xc351:0,0xc431:8,
        0xffea:5,0xffeb:26,0xffbe:0,0xdbaf:6,0xffe8:6,0xfff7:1}.items():g.write(at,v)
    write('actors',[72,56,1,8,0,0,0,0,0,0,30,0,80,48,0,2,26,0])
    write('attack',[0]);write('jump_time',[0]);write('cut_time',[0]);write('invincible',[240])
    api.command(f'WRITE_MEM SPIRAM {0x10fe0} '+' '.join(['0']*30)) # SPI1:0FE0
    fields=(0xc201,0xc211,0xc261,0xc271,0xc241,0xc251,0xc311,0xc331,0xc321,0xc291,0xc2e1,0xc3b1,0xc2f1,0xc2b1,0xc4f1)
    states=set();screens=[];poses=json.loads((ROOT/'default/bottle-stalfos/manifest.json').read_text())['source_poses']
    raw=(ROOT/'default/bottle/12.bin').read_bytes()
    def pixels_check(m,frame,index=1):
        pal=read('live_palette',128);expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=raw[c*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4
                expected.append(pal[(raw[11520+c]&7)*16+v])
        if m[6] and not((frame^index)&1):
            for x,y,c in poses[7]['ink']:
                x+=m[0]+4;y+=m[1]+10
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        for x,y,c in poses[m[11]+(3 if not index else 0)]['ink']:
            x+=m[0];y+=m[1]-m[6]
            if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        a=read('actors',6);graphic=read('opening_graphic')[0];visible=not(read('invincible')[0]&4)
        hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()[12408+graphic*128:12408+(graphic+1)*128]
        for y in range(16):
            for x in range(16):
                b=hero[y*8+x//2];v=b&15 if x&1 else b>>4
                if v and visible and a[0]+x<160 and a[1]+y<128:expected[(a[1]+y)*160+a[0]+x]={5:0,6:104,7:175}[v]
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Stalfos source pixels',frame,list(m),next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append([frame,m[6],m[11]])
    for i in range(256):
        if not i%64:write('invincible',[240])
        tick();frame=int.from_bytes(read('opening_tick',2),'little')&255
        for at,v in {0xff98:80,0xff99:72,0xffe7:frame,0xffee:g.read(0xc201),0xffef:g.read(0xc211),
            0xffec:(g.read(0xc211)-g.read(0xc311))&255,0xfff0:g.read(0xc291)}.items():g.write(at,v)
        if g.read(0xc2e1):g.write(0xc2e1,g.read(0xc2e1)-1)
        g.setpair(0,slot);g.call((0x4ad9,0x4ae0,0x4b1b,0x4b41)[g.read(0xc291)],6)
        expected=bytearray(g.read(at) for at in fields);expected[0]-=8;expected[1]-=16
        actual=api.memory('SPIRAM',0x10fef,15)
        assert actual==expected,('Native aggressive source state',i,frame,list(actual),list(expected))
        assert read('actors',18)[12:14]==actual[:2]
        states.add(actual[9])
        if i in (0,1,5,10,15,20,25,30,40,50,64,127,191,255):pixels_check(actual,frame)
    assert states=={0,1,2,3}
    print('Native aggressive Stalfos matches 256 original fields and 14 source screens',flush=True)
    # Isolate the evasive actor with held shield input (not a sword animation).
    # Feed the same deterministic platform random bytes to the original routine;
    # its movement/state decisions remain unmodified.
    g=source(0x32)[0]['g'];g.call(0x6cce,1)
    for at in range(0xc200,0xc490,16):g.write(at,0)
    for at,v in {0xc200:72,0xc210:64,0xc280:5,0xc3a0:30,0xc340:18,0xc350:0,0xc430:8,
        0xffea:5,0xffeb:30,0xffbe:0,0xdbaf:21,0xffe8:21,0xfff7:1}.items():g.write(at,v)
    write('actors',[48,56,1,8,0,0,64,48,0,2,30,0,0,0,0,0,26,0]);write('attack',[0])
    api.command(f'WRITE_MEM SPIRAM {0x10fe0} '+' '.join(['0']*30))
    api.command(f'WRITE_MEM SPIRAM {0x10fc7} 167')
    rng=167;original_step=g.step
    def step():
        nonlocal rng
        if g.pc==0x280d:
            rng^=(rng<<3)&255;rng^=rng>>5;rng^=(rng<<1)&255
            g.r[7]=rng;g.pc=g.pop();g.steps+=1
        else:original_step()
    g.step=step
    evasive_fields=(0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc310,0xc330,0xc320,0xc3d0,0xc2e0,0xc3b0,0xc2f0,0xc290,0xc4f0)
    for i in range(256):
        if not i%64:write('invincible',[240])
        held=i%64<20;tick(1 if held else 0);frame=int.from_bytes(read('opening_tick',2),'little')&255
        for at,v in {0xff98:56,0xff99:72,0xffcc:16 if held else 0,0xffe7:frame,
            0xffee:g.read(0xc200),0xffef:g.read(0xc210),0xffec:(g.read(0xc210)-g.read(0xc310))&255,0xfff0:g.read(0xc290)}.items():g.write(at,v)
        for at in (0xc2e0,0xc2f0):
            if g.read(at):g.write(at,g.read(at)-1)
        g.setpair(0,0);g.call(0x4f02,21)
        expected=bytearray(g.read(at) for at in evasive_fields);expected[0]-=8;expected[1]-=16
        actual=api.memory('SPIRAM',0x10fe0,15)
        assert actual==expected,('Native evasive source state',i,frame,list(actual),list(expected))
        assert api.memory('SPIRAM',0x10fc7,1)==bytes([rng])
        if i in (0,1,5,10,20,30,40,50,64,127,191,255):pixels_check(actual,frame,0)
    print('Native evasive Stalfos matches 256 source decisions/fields and held-button jumps',flush=True)
    # Isolated enemy placement, then real controller sword combat and pickup.
    # Each case begins with an empty file's dungeon state; no actor or key-state
    # writes occur between the first input and the completed pickup.
    combats=[];slot=read('selection')[0]
    for kind,index in ((26,1),(30,0)):
        flags_at=0x10f64+slot*32+18;keys_at=0x10f61+slot
        api.command(f'WRITE_MEM SPIRAM {flags_at} 0');api.command(f'WRITE_MEM SPIRAM {keys_at} 0')
        api.command(f'WRITE_MEM SPIRAM {0x10fc8} 0');api.command(f'WRITE_MEM SPIRAM {0x10fe0} '+' '.join(['0']*30))
        actor=[0,0,0,0,0,0,0,0,0,0,0,0];actor[index*6:index*6+6]=[64,64,0,2,kind,0]
        write('actors',[48,64,3,8,0,0]+actor);write('attack',[0]);write('jump_time',[0]);write('invincible',[0]);tick()
        hp=2;damage=[]
        for frame in range(400):
            e=read('actors',18)[6+index*6:12+index*6];motion=api.memory('SPIRAM',0x10fe0+index*15,15)
            tick(256 if not(read('attack')[0] or e[5] or motion[6]) else 0)
            now=read('actors',18)[9+index*6]
            if now!=hp:damage.append(now);hp=now
            if not hp:break
        else:raise AssertionError(('Stalfos controller combat stalled',kind,list(read('actors',18))))
        assert damage==[1,0],(kind,damage)
        tick();assert api.memory('SPIRAM',0x10fc8,2)==bytes([1,112])
        # The key cannot be collected in the air; allow its original bounces.
        for _ in range(128):tick()
        assert api.memory('SPIRAM',0x10fc8,2)==bytes([1,0])
        assert api.memory('SPIRAM',keys_at,1)==b'\0'
        from normal_route import room_plan
        for _ in range(12):
            if api.memory('SPIRAM',keys_at,1)==b'\1':break
            a=tuple(read('actors',2))
            if a==(32,44):tick();continue
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{(32,44)},jumps=False):
                tick(mask|1)
                if api.memory('SPIRAM',keys_at,1)==b'\1':break
                if tuple(read('actors',2))!=dest:break
        assert api.memory('SPIRAM',keys_at,1)==b'\1' and api.memory('SPIRAM',flags_at,1)[0]&16
        assert api.memory('SPIRAM',0x10fc8,1)==b'\0'
        for _ in range(24):tick()
        assert api.memory('SPIRAM',keys_at,1)==b'\1','Duplicate Small Key'
        combats.append(dict(kind=kind,sword_damage=damage,controller_combat_fields=frame+1,real_key_drop_and_pickup=True,duplicate_prevented=True))
    print('Both Stalfos defeated with real sword input; source-height key drops and controller pickups passed',flush=True)
    west=None
    if getattr(api,'bottle_west_fixture',False):
        from check_bottle_west import check as west_check
        west=west_check(api,s,tick)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,('Stalfos stack guard',untouched)
    assert max(times)<212800,max(times)
    return dict(passed=True,native_room_entities=[30,26],source_aggressive_fields=256,source_evasive_fields=256,source_screens=screens,stack_guard_untouched_bytes=untouched,worst_cycles=max(times),combat_and_key_pending=False,first_locked_door_pending=west is None,combat_cases=combats,west_room=west)
def main():
    from check_tail_chain import Api,run_fixture
    import hashlib
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')]
    h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True
    report=run_fixture(images,False,bowwow_fixture=True);report['rom_sha256']=h
    assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-stalfos-results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
