"""Isolated room35 entry setup, source motion, real shield/sword and key door.
The debug selector/inventory fixture is confined to setup; the encounter and
both real door crossings use controller input without actor/HP/enemy writes.
"""
import hashlib,json
from pathlib import Path
from normal_route import room_plan,stand,CAVE
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick,times,guards,setup=True):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    steps=0;flips=set();screens=[]
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3],('Spiked hero died',steps,list(read('actors',18)))
        if read('world_room')==b'\x15':
            for i in range(2):
                if spi(0xfcc+i*17+3)==b'\x03':flips.add(i)
    def walk(goal):
        step(1);step(1)
        for _ in range(40):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1);step(1);step(1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Spiked walk',goal,list(read('actors',18))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):break
            step(mask|1)
        else:raise AssertionError(('Spiked door blocked',room,list(read('actors',18))))
        for _ in range(180):
            if read('scroll_state')==b'\0':break
            step(1)
        step(1);step(1)
    # Room selector setup loads all real room assets and actor constructors.
    # Start in room34's main arena, then enter room35 through its west door.
    slot=read('selection')[0];key=0xf61+slot;flags=0xf64+slot*32
    if setup:
        step();write('exploration',[1]);write('world_room',[19]);step(136);step();write('exploration',[0])
        assert read('world_room')==b'\x14'
        api.command(f'WRITE_MEM SPIRAM {0x10000+key} 1')
        walk((136,48));edge(128,21)
    else:assert read('world_room')==b'\x15' and spi(key)[0]>0
    walk((16,64))
    assert read('entity_count')==b'\x02' and list(read('actors',18)[10:18:6])==[44,44]
    print('Actual west doorway entered original room35 Beetles; isolated setup='+str(setup),list(read('actors',18)),flush=True)
    m=json.loads((ROOT/'default/bottle-spiked/manifest.json').read_text())['rooms'][0]
    hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
    def pixels_check(label):
        raw=bytearray((ROOT/'default/bottle/15.bin').read_bytes());pal=read('live_palette',128)
        if spi(flags+21)[0]&1:
            for i,cell in enumerate((7,8)):
                for q in range(4):
                    c=cell//10*40+cell%10*2+q//2*20+q%2;at=16264+i*132+q*33
                    raw[c*32:c*32+32]=raw[at+1:at+33];raw[11520+c]=raw[at]
        expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=raw[c*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4;expected.append(pal[(raw[11520+c]&7)*16+v])
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        a=read('actors',18);clock=int.from_bytes(read('opening_tick',2),'little')
        for i in range(2):
            e=a[6+i*6:12+i*6]
            if e[3]:
                if e[5] and not((clock^i)&1):overlay(m['poses'][4]['ink'],e[0]+4,e[1]+10)
                overlay(m['poses'][e[2]]['ink'],e[0],e[1]-e[5])
            else:assert e[4] not in (254,255),('Spiked effects still active',list(e))
        assert not read('attack')[0] and not read('jump_time')[0]
        graphic=read('opening_graphic')[0];frame=hero[12408+graphic*128:12536+graphic*128];ink=[]
        for y in range(16):
            for x in range(16):
                b=frame[y*8+x//2];v=b&15 if x&1 else b>>4
                if v:ink.append([x,y,{5:0,6:104,7:175}.get(v,pal[v])])
        if not(read('invincible')[0]&4):overlay(ink,a[0],a[1])
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Spiked source raster',label,list(a),next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b));screens.append(label)
    pixels_check('entry')
    from export_bottle_stalfos import source
    from test_bottle_spiked import ADDR,FIELDS
    g=source(0x35)[0]['g'];g.call(0x6cce,1);original=g.step;rng=spi(0xfc7)[0]
    def source_step():
        nonlocal rng
        if g.pc==0x280d:
            if not rng:rng=0xa7
            rng^=(rng<<3)&255;rng^=rng>>5;rng^=(rng<<1)&255
            g.r[7]=rng;g.pc=g.pop();g.steps+=1
        else:original()
    g.step=source_step
    for i in range(2):
        e=read('actors',18)[6+i*6:12+i*6];motion=spi(0xfcc+i*17,15)
        g.setpair(0,i);g.setpair(1,44);g.call(0x4871,3)
        for at,v in zip(ADDR,[e[0]+8,e[1]+16,*motion]):g.write(at+i,v)
    for frame in range(64):
        a=read('actors',6);clock=(int.from_bytes(read('opening_tick',2),'little')+1)&255
        for i in range(2):
            for at,v in {0xff98:a[0]+8,0xff99:a[1]+16,0xffee:g.read(0xc200+i),0xffef:g.read(0xc210+i),0xffec:(g.read(0xc210+i)-g.read(0xc310+i))&255,0xfff0:g.read(0xc290+i),0xffe7:clock,0xfff7:1,0xc502:0,0xc16b:4,0xdbaf:7,0xffe8:7}.items():g.write(at,v)
            if g.read(0xc2e0+i):g.write(0xc2e0+i,g.read(0xc2e0+i)-1)
            g.setpair(0,i);g.call(0x77c7,7)
        step(1)
        for i in range(2):
            e=read('actors',18)[6+i*6:12+i*6];actual=(e[0],e[1],*spi(0xfcc+i*17,15));expected=[g.read(at+i) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
            assert actual==tuple(expected),('Native Spiked source',frame,i,actual,expected)
        assert spi(0xfc7)==bytes([rng])
        if frame in (0,31,63):pixels_check('motion '+str(frame))
    print('Both native Beetles matched 128 original movement/gravity/state updates',flush=True)
    for frame in range(1800):
        raw=read('actors',18);a=raw[:6];enemies=[(i,raw[6+i*6:12+i*6]) for i in range(2) if raw[9+i*6]]
        if not enemies:break
        if not frame%100:print('Spiked shield/sword fight',frame,list(raw),[list(spi(0xfcc+i*17,15)) for i in range(2)],flush=True)
        if read('attack')[0]:step(1);continue
        i,e=min(enemies,key=lambda ie:abs(ie[1][0]-a[0])+abs(ie[1][1]-a[1]));motion=spi(0xfcc+i*17,15);z=motion[13];state=motion[3]
        tx,ty=e[0],max(0,e[1]-(z if state==3 else 0));dx=tx-a[0];dy=ty-a[1]
        toward=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16)
        if (abs(dx)<23 and abs(dy)<9) or (abs(dy)<23 and abs(dx)<9):
            if state==3 and not motion[8] and not motion[10]:step(toward|256)
            else:step(toward|1)
        else:
            p=read('physics',80);goals={(x,y) for x in range(max(0,tx-22),min(144,tx+22)+1) for y in range(max(0,ty-22),min(112,ty+22)+1) if ((16<=abs(x-tx)<=20 and abs(y-ty)<8) or (16<=abs(y-ty)<=20 and abs(x-tx)<8)) and stand(p,x,y,CAVE)}
            path=room_plan(p,(a[0],a[1]),goals,jumps=False);step((path[0][2] if path else toward)|1)
    else:raise AssertionError(('Spiked combat stalled',list(read('actors',18))))
    assert flips=={0,1},('Missing actual shield flip',flips)
    for _ in range(80):step(1)
    # Collect actual drops before comparing a source background with no actors.
    for i in range(2):
        e=read('actors',18)[6+i*6:12+i*6]
        if e[4] in (252,253):walk((e[0],e[1]))
    for _ in range(32):step(1)
    pixels_check('both defeated');assert read('bottle_clear_mask')[0]&3==3
    print('Both HP2 Spiked Beetles flipped with shield and defeated by real sword input',flush=True)
    walk((120,16));before=spi(key)[0];edge(16,15)
    assert spi(key)==bytes([before-1]) and spi(flags+21)[0]&1 and spi(flags+15)[0]&2
    edge(32,21);walk((120,16));assert spi(key)==bytes([before-1]);pixels_check('open door reentry')
    assert not read('actors',18)[9] and not read('actors',18)[15]
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,untouched;assert max(times)<212800,max(times)
    return dict(passed=True,isolated_room34_selector_and_one_key_setup=setup,earned_key_from_canonical_return=not setup,no_encounter_actor_or_hp_writes=True,native_source_ai_updates=128,source_rasters=screens,both_actual_shield_flips=True,both_hp2_sword_defeats=True,one_key_spent_for_paired_door=True,death_history_reentry=True,stack_guard_untouched_bytes=untouched,worst_cycles=max(times),steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    import sys
    canonical='--canonical' in sys.argv
    Api.bottle_fixture=True;Api.bottle_spiked_fixture=not canonical
    if canonical:Api.bottle_stalfos_fixture=True;Api.bottle_south_fixture=True;Api.bottle_button_fixture=True;Api.bottle_spiked_canonical=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest();r=run_fixture(images,False,bowwow_fixture=True);r['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/('bottle-spiked-canonical-results.json' if canonical else 'bottle-spiked-results.json')).write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
