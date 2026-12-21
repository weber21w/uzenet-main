"""Controller southern room entry, original Moblin art, combat and key chest."""
import hashlib,json,re
from pathlib import Path
from normal_route import room_plan,stand,CAVE
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick,times,guards):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    steps=0;screens=[]
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3],('South route death',steps,list(read('actors',24)))
    def walk(goal):
        step(1);step(1)
        for _ in range(40):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1);step(1);step(1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('South walk',goal,list(read('actors',24))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):break
            step(mask|1)
        else:raise AssertionError(('South edge',room,list(read('actors',24))))
        for _ in range(180):
            if read('scroll_state')==b'\0':break
            step(1)
        else:raise AssertionError('South scroll stalled')
        step(1);step(1)
    walk((16,64));walk((128,64));walk((136,48));edge(128,19)
    walk((64,48));step(129);step(1);step(256);step(1);step(1)
    for _ in range(24):step(1)
    assert read('bottle_switch_state')==b'\2'
    walk((64,104));edge(32,24)
    assert read('entity_count')==b'\2' and list(read('actors',18)[10:18:6])==[20,102]
    print('Normal crystal toggle and south door reached original Moblin/chest room',list(read('actors',18)),flush=True)
    manifest=json.loads((ROOT/'default/bottle-south/manifest.json').read_text());raw_room=(ROOT/'default/bottle/18.bin').read_bytes()
    hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes();action=(ROOT/'default/combat/ACTION.DAT').read_bytes()
    text=(ROOT/'default/combat/opening.h').read_text().split('swing_frames[][6] PROGMEM=',1)[1].split(';',1)[0]
    swings=[list(map(int,re.findall(r'-?\d+',v))) for v in re.findall(r'\{([^{}]+)\}',text)]
    def pixels_check(label):
        raw=bytearray(raw_room);pal=read('live_palette',128);state=read('bottle_switch_state')[0]
        for cell,kind in manifest['switch_cells']:
            for q in range(4):
                c=cell//10*40+cell%10*2+q//2*20+q%2;at=17000+(2 if state else 0)*132+q*33
                raw[c*32:c*32+32]=raw[at+1:at+33];raw[11520+c]=raw[at]
        if spi(0xf64+read('selection')[0]*32+24)[0]&16:
            for q in range(4):
                c=166+q//2*20+q%2;at=21527+q*33
                raw[c*32:c*32+32]=raw[at+1:at+33];raw[11520+c]=raw[at]
        expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;b=raw[cell*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4
                expected.append(pal[(raw[11520+cell]&7)*16+v])
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        actors=read('actors',18);e=actors[6:12]
        if e[3]:overlay(manifest['source_poses'][e[2]]['ink'],e[0],e[1])
        else:assert e[4] not in (254,255),('Wait for death effects before raster',list(e))
        overlay(manifest['switch_pose']['ink'],actors[12],actors[13])
        a=actors[:6]
        def graphic(px,py,g):
            at=12408+g*128 if g<48 else 18707+(g-48)*128
            data=action[(g-69)*128:(g-68)*128] if g>=69 else hero[at:at+128];ink=[]
            for y in range(16):
                for x in range(16):
                    b=data[y*8+x//2];v=b&15 if x&1 else b>>4
                    if v:ink.append((x,y,{5:0,6:104,7:175}.get(v,pal[v])))
            overlay(ink,px,py)
        attack=read('attack')[0]
        assert read('jump_time')==read('cut_time')==b'\0'
        if attack:
            f=swings[a[2]*3+(0 if attack>11 else 1 if attack>8 else 2)]
            for i in range(2):
                if i or not(read('invincible')[0]&4):graphic(max(0,min(144,a[0]+f[2+i*2])),max(0,min(112,a[1]+f[3+i*2])),f[i])
        elif not(read('invincible')[0]&4):graphic(a[0],a[1],read('opening_graphic')[0])
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('South source raster',label,list(actors),next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(label)
    pixels_check('entry')
    # Stand in the upper lane, far from the initial patrol, for source AI checks.
    from export_bottle_stalfos import source
    from test_bottle_moblin import ADDR,FIELDS
    g=source(0x38)[0]['g'];g.call(0x6cce,1);g.write(0xd6fb,2)
    for stage in (7,9):g.r[7]=stage;g.call(0x1ed7)
    for at in range(0xc200,0xc490,16):g.write(at,0)
    g.setpair(0,0);g.setpair(1,20);g.call(0x4871,3)
    e=read('actors',18)[6:12];m=spi(0xfcc,11);initial=[e[0]+8,e[1]+16,*m]
    for at,value in zip(ADDR,initial):g.write(at,value)
    variants=set()
    for frame in range(128):
        clock=(int.from_bytes(read('opening_tick',2),'little')+1)&255;a=read('actors',6)
        for at,v in {0xff98:a[0]+8,0xff99:a[1]+16,0xffee:g.read(0xc200),0xffef:g.read(0xc210),0xffec:g.read(0xc210),0xffe7:clock,0xc502:0,0xfff7:1,0xc16b:4,0xdbaf:7,0xffe8:7}.items():g.write(at,v)
        for at in (0xc2e0,0xc2f0):
            if g.read(at):g.write(at,g.read(at)-1)
        g.setpair(0,0);g.call((0x7980,0x79b4,0x79d7)[g.read(0xc290)],7)
        step(1);e=read('actors',18)[6:12];m=spi(0xfcc,11)
        actual=(e[0],e[1],*m);expected=[g.read(at) for at in ADDR];expected[0]=(expected[0]-8)&255;expected[1]=(expected[1]-16)&255
        assert actual==tuple(expected),('Native source Moblin',frame,actual,expected)
        assert not e[5],('Unexpected native recoil',frame,list(e));variants.add(e[2])
        if frame in (0,31,63,127):pixels_check(f'AI{frame}')
    print('Native dungeon Sword Moblin matched 128 original movement/collision updates',sorted(variants),flush=True)
    for frame in range(1200):
        raw=read('actors',18);a=raw[:6];e=raw[6:12]
        if not e[3]:break
        if not frame%100:print('South Moblin fight',frame,list(raw),flush=True)
        assert read('exploration')==read('jump_time')==b'\0'
        p=read('physics',80);assert stand(p,a[0],a[1],CAVE),('Hero in solid terrain',frame,list(raw))
        if read('attack')!=b'\0' or e[5]:step();continue
        dx=e[0]-a[0];dy=e[1]-a[1]
        if (abs(dx)<23 and abs(dy)<10) or (abs(dy)<23 and abs(dx)<10):
            toward=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16)
            step(toward|256);step();step()
        else:
            goals={(x,y) for x in range(max(0,e[0]-22),min(144,e[0]+22)+1) for y in range(max(0,e[1]-22),min(112,e[1]+22)+1)
                if ((16<=abs(x-e[0])<=20 and abs(y-e[1])<9) or (16<=abs(y-e[1])<=20 and abs(x-e[0])<9)) and stand(p,x,y,CAVE)}
            path=room_plan(p,(a[0],a[1]),goals,jumps=False);step(path[0][2] if path else 0)
    else:raise AssertionError(('Moblin combat stalled',list(read('actors',18))))
    print('Original HP2 Sword Moblin defeated using controller sword input',flush=True)
    for _ in range(60):step(1)
    print('Southern blocks before chest',list(read('bottle_switch_state')),list(read('physics',80)),flush=True)
    assert read('bottle_switch_state')==b'\2'
    walk((109,64));step(64|256);step(1);step(1)
    for _ in range(32):step(1)
    assert read('bottle_switch_state')==b'\0',('Southern crystal unreachable',list(read('actors',18)))
    print('Source-length sword reached the enclosed crystal and lowered the chest ring',flush=True)
    walk((112,88));walk((48,88));walk((48,80));step(17);step(1);step(1)
    slot=read('selection')[0];before=spi(0xf61+slot)[0]
    step(256);step(1);step(1)
    assert read('dialogue')!=b'\0' and spi(0xf61+slot)==bytes([before+1]) and spi(0xf64+slot*32+24)[0]&16
    print('Southern chest earned a Small Key and opened its original dialogue',flush=True)
    for field in range(400):
        if read('dialogue')==b'\0':break
        step(256 if field%4==0 else 0)
    else:raise AssertionError('Southern key dialogue did not close')
    for _ in range(4):step(1)
    pixels_check('opened chest')
    walk((64,16));walk((64,8));edge(16,19);edge(32,24)
    assert spi(0xf61+slot)==bytes([before+1]) and spi(0xf64+slot*32+24)[0]&16
    pixels_check('opened chest after north-door reentry')
    print('Opened chest backing, key persistence and real door reentry passed',flush=True)
    if getattr(api,'bottle_button_fixture',False):
        from check_bottle_button import check as button_check
        return button_check(api,s,tick,times,guards)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,untouched;assert max(times)<212800,max(times)
    return dict(passed=True,canonical_southern_room_entry=True,no_encounter_setup_writes=True,native_source_ai_updates=128,source_screens=screens,moblin_defeated=True,key_chest_earned=True,opened_chest_source_pixels_and_reentry=True,stack_guard_untouched_bytes=untouched,worst_cycles=max(times),steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_south_fixture=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    r=run_fixture(images,False,bowwow_fixture=True);r['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-south-results.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
