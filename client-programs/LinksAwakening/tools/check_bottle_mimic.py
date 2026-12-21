"""Real east-door Mimic entry, source mirror motion and controller sword fight."""
import hashlib,json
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
        assert read('actors',4)[3],('Mimic route death',steps,list(read('actors',24)))
    def walk(goal):
        for _ in range(24):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Mimic walk',goal,list(read('actors',24)),list(read('physics',80))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):break
            step(mask|1)
        else:raise AssertionError(('Mimic edge',room,list(read('actors',24))))
        for _ in range(180):
            if read('scroll_state')==b'\0':break
            step(1)
        for _ in range(2):step(1)
    walk((16,64));walk((128,64));walk((136,48));edge(128,19)
    walk((16,64));walk((128,64));walk((136,48));edge(128,20)
    assert read('link_role')==b'\0'
    # The left stub is separated from the fight by authored fixed A6 blocks.
    # This is an isolated combat/render fixture until the southern rooms exist.
    api.command(f'WRITE_MEM SRAM {s["actors"]} 64 96')
    step(1);step(1)
    assert read('entity_count')==b'\3' and list(read('actors',24)[10:24:6])==[143,143,46]
    assert list(read('actors',24)[9:18:6])==[2,2]
    print('Isolated right-side combat setup: both original Masked Mimics and hidden rupee',flush=True)
    manifest=json.loads((ROOT/'default/bottle-mimic/manifest.json').read_text());raw_room=(ROOT/'default/bottle/14.bin').read_bytes()
    hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()
    def pixels_check(frame):
        pal=read('live_palette',128);expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;b=raw_room[cell*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4
                expected.append(pal[(raw_room[11520+cell]&7)*16+v])
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        actors=read('actors',24)
        for e in (actors[6:12],actors[12:18]):
            if e[3]:overlay(manifest['source_poses'][e[2]]['ink'],e[0],e[1])
        if actors[21] and actors[23]:overlay(manifest['rupee_pose']['ink'],actors[18],actors[19])
        assert read('attack')==read('jump_time')==read('cut_time')==b'\0'
        if not(read('invincible')[0]&4):
            graphic=read('opening_graphic')[0];data=hero[12408+graphic*128:12408+(graphic+1)*128];ink=[]
            for y in range(16):
                for x in range(16):
                    b=data[y*8+x//2];v=b&15 if x&1 else b>>4
                    if v:ink.append((x,y,{5:0,6:104,7:175}.get(v,pal[v])))
            overlay(ink,actors[0],actors[1])
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Mimic source raster',frame,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(frame)
    from export_bottle_stalfos import source
    g=source(0x34)[0]['g'];g.call(0x6cce,1)
    for i in range(2):
        for at in range(0xc200,0xc490,16):g.write(at+i,0)
        g.setpair(0,i);g.setpair(1,143);g.call(0x4871,3)
        e=read('actors',24)[6+i*6:12+i*6];m=spi(0xfcc+i*7,7)
        for at,v in {0xc200+i:(e[0]+8)&255,0xc210+i:(e[1]+16)&255,0xc260+i:m[0],0xc270+i:m[1],0xc240+i:m[2],0xc250+i:m[3],0xc380+i:e[2]>>1,0xc3d0+i:m[4],0xc3b0+i:e[2]}.items():g.write(at,v)
    poses=set()
    for frame in range(512):
        button=(64,128,16,32)[(frame//13)%4];held=(2,1,4,8)[(frame//13)%4]
        step(button|1);raw=read('actors',24)
        for i in range(2):
            for at,v in {0xffcb:held,0xff9e:raw[2]^3,0xff98:raw[0]+8,0xff99:raw[1]+16,0xffee:g.read(0xc200+i),0xffef:g.read(0xc210+i),0xffec:g.read(0xc210+i),0xffeb:143,0xffea:5,0xffbe:1,0xdbaf:25,0xffe8:25}.items():g.write(at,v)
            g.setpair(0,i);g.call(0x47f0,25)
            e=raw[6+i*6:12+i*6];m=spi(0xfcc+i*7,7)
            actual=(e[0],e[1],*m[:4],e[2]>>1,m[4],e[2]);expected=tuple(g.read(at+i) for at in (0xc200,0xc210,0xc260,0xc270,0xc240,0xc250,0xc380,0xc3d0,0xc3b0));expected=((expected[0]-8)&255,(expected[1]-16)&255,*expected[2:])
            assert actual==expected,('Native Masked Mimic',frame,i,actual,expected);poses.add(e[2])
        if frame in (0,7,31,127,255,511):pixels_check(frame)
    assert poses==set(range(8)),poses
    print('Both native Masked Mimics matched 1024 source movement/animation updates',flush=True)
    # Approach head-on, turn away for one field, then turn + A on the same
    # press. Original UseSword changes Link's facing before the enemy checks
    # its previous facing, so this exposes its back without altering armor.
    for _ in range(3):step()
    for frame in range(1000):
        raw=read('actors',24);a=raw[:6];enemies=[e for e in (raw[6:12],raw[12:18]) if e[3]]
        if not enemies:break
        if not frame%100:
            print('Mimic fight',frame,list(raw),{n:list(read(n,2 if n=='previous_buttons' else 1)) for n in ('attack','jump_time','exploration','previous_buttons')},flush=True)
        assert read('exploration')==b'\0' and read('jump_time')==b'\0',('Unexpected combat mode',frame,list(raw),list(read('jump_time')))
        p=read('physics',80);assert stand(p,a[0],a[1],CAVE),('Mimic hero in solid terrain',frame,list(raw),list(p))
        if read('attack')!=b'\0':step();continue
        e=min(enemies,key=lambda e:abs(e[0]-a[0])+abs(e[1]-a[1]));dx=e[0]-a[0];dy=e[1]-a[1]
        if e[5]:step();continue
        if (abs(dx)<22 and abs(dy)<10) or (abs(dy)<22 and abs(dx)<10):
            toward=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16)
            away={128:64,64:128,32:16,16:32}[toward]
            step(away);step(toward|256)
        else:
            goals={(x,y) for x in range(max(0,e[0]-20),min(144,e[0]+20)+1)
                for y in range(max(0,e[1]-20),min(112,e[1]+20)+1)
                if ((16<=abs(x-e[0])<=20 and abs(y-e[1])<9) or (16<=abs(y-e[1])<=20 and abs(x-e[0])<9)) and stand(p,x,y,CAVE)}
            assert goals,('No standable sword approach',frame,list(raw))
            path=room_plan(p,(a[0],a[1]),goals,jumps=False)
            step(path[0][2] if path else 0)
    else:raise AssertionError(('Controller Mimic fight stalled',list(read('actors',24))))
    print('Both original Mimics defeated with normal same-press turn and sword input',flush=True)
    slot=read('selection')[0];key=0xf61+slot;before=spi(key)[0]
    for _ in range(180):step(1)
    # The key drops in the left stub; the real return loop will be verified
    # after the southern rooms are implemented. Isolate pickup here.
    api.command(f'WRITE_MEM SRAM {s["actors"]} 32 44')
    for _ in range(16):step(1)
    assert spi(key)==bytes([before+1]) and spi(0xf64+slot*32+20)[0]&16
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,untouched;assert max(times)<212800,max(times)
    return dict(passed=True,canonical_route_verified=False,isolated_combat_position_setup=True,isolated_key_pickup_position_setup=True,controller_only_after_setup=True,native_source_motion_updates=1024,all_eight_poses=True,source_screens=screens,both_mimics_defeated=True,small_key_earned=True,stack_guard_untouched_bytes=untouched,worst_cycles=max(times),steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_mimic_fixture=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    r=run_fixture(images,False,bowwow_fixture=True);r['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-mimic-isolated-results.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
