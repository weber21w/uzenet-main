"""Earned-key west-door route, real Keese fight, four-trap source comparison."""
import hashlib,json
from pathlib import Path
from normal_route import room_plan
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    steps=0
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3]>0,('West route death',steps,list(read('actors',42)))
    def walk(goal):
        for _ in range(20):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('West room path',goal,list(read('actors',42))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):return
            step(mask|1)
        raise AssertionError(('West doorway',room,list(read('actors',6))))
    slot=read('selection')[0];key_at=0xf61+slot;flags_at=0xf64+slot*32
    assert spi(key_at)==b'\1' and read('world_room')==b'\x12'
    walk((1,48));edge(64,17);walk((14,48))
    assert spi(key_at)==b'\1' and not(spi(flags_at+17)[0]&2)
    for _ in range(4):step(65)
    assert spi(key_at)==b'\0';assert spi(flags_at+17)[0]&0x42==0x42;assert spi(flags_at+16)[0]&0x41==0x41
    assert read('physics',80)[30:41:10]==bytes([0x7e,0x7f])
    edge(64,16)
    assert read('entity_count')==b'\6' and [read('actors',42)[6+i*6+4] for i in range(6)]==[39,39,39,39,25,25]
    assert read('physics',80)[39:50:10]==bytes([0x7e,0x7f])
    # Cross back and re-enter without another key charge or debug room writes.
    edge(128,17);edge(64,16);assert spi(key_at)==b'\0'
    print('Earned Small Key opened the west pair; both directions and free re-entry passed',flush=True)
    # Feather over the two traps beside the east entry, into the safe center.
    step(321)
    for _ in range(31):step(65)
    step(1);walk((80,64))
    # Every trap remains on x16/x128 or y16/y96. Stay twelve pixels inside
    # those lines while waking/chasing the actual source circling Keese.
    for fight in range(1000):
        raw=read('actors',42);enemies=[raw[30:36],raw[36:42]];enemies=[e for e in enemies if e[3]]
        if not enemies:break
        a=raw[:6];e=min(enemies,key=lambda e:abs(e[0]-a[0])+abs(e[1]-a[1]))
        ex=e[0]-256 if e[0]>=240 else e[0];ey=e[1]-256 if e[1]>=240 else e[1]
        dx=ex-a[0];dy=ey-a[1]
        if read('attack')!=b'\0':step();continue
        if abs(dx)<24 and abs(dy)<24:
            mask=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16)
            # Face without chasing out of the safe rectangle.
            nx=a[0]+(1 if mask==128 else -1 if mask==64 else 0);ny=a[1]+(1 if mask==32 else -1 if mask==16 else 0)
            if 28<=nx<=116 and 28<=ny<=84:step(mask|1)
            step();step(256)
        else:
            gx=max(28,min(116,ex));gy=max(28,min(84,ey));dx=gx-a[0];dy=gy-a[1]
            mask=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16) if dy else 0
            step(mask|1)
        if not fight%100:print('West Keese fight',fight,list(read('actors',6)),[list(e) for e in enemies],flush=True)
    else:raise AssertionError(('West controller Keese fight stalled',list(read('actors',42))))
    for _ in range(6):step()
    assert read('bottle_gate')==b'\2' and read('physics',80)[4:6]==bytes([0x7c,0x7d])
    assert [read('actors',42)[9+i*6] for i in range(4)]==[4]*4,'Trap counted as a killable enemy'
    print('Two real Keese defeats opened the north shutter with all four traps still alive',flush=True)
    powder=spi(0x9055+slot)[0]
    for x,lit in ((48,1),(96,3)):
        walk((x,64));step(33);step();step(512)
        for _ in range(44):step()
        assert read('bottle_lit')==bytes([lit]) and read('bottle_darkness')==bytes([4 if lit==1 else 0])
    assert spi(0x9055+slot)==bytes([powder-2])
    assert read('bottle_gate')==b'\2'
    # Let loose combat drops expire before comparing the full source raster.
    for _ in range(200):step()
    if getattr(api,'bottle_north_fixture',False):
        from check_bottle_north import check as north_check
        return north_check(api,s,tick)
    from export_bottle_stalfos import source
    from export_hideout import object_tiles
    from export_ladx import dac
    from room_assets import rgb555
    g=source(0x30)[0]['g'];a=source(0x30)[0]
    for cell,obj in ((39,0x0b),(49,0x0c)):
        object_tiles(g,cell,obj,list(map(dac,rgb555(a['palettes'][:64]))))
    g.call(0x6cce,1);raw=read('actors',42)
    for i in range(4):
        for at in range(0xc200,0xc490,16):g.write(at+i,0)
        g.setpair(0,i);g.setpair(1,39);g.call(0x4871,3);e=raw[6+i*6:12+i*6];m=spi(0xfcc+i*4,4)
        for at,value in {0xc200+i:(e[0]+8)&255,0xc210+i:(e[1]+16)&255,0xc260+i:m[0],0xc270+i:m[1],0xc240+i:m[2],0xc250+i:m[3],
            0xc290+i:e[2]>>2,0xc2e0+i:e[5],0xc380+i:e[2]&3,0xc2b0+i:(24 if i%2==0 else 136),0xc2c0+i:(32 if i<2 else 112)}.items():g.write(at,value)
    poses=json.loads((ROOT/'default/bottle-west/manifest.json').read_text())['source_poses'];screens=[]
    def pixels_check(frame):
        base=bytearray((ROOT/'default/bottle/10.bin').read_bytes());lit=read('bottle_lit')[0]
        for cell,index,offset in ((53,2 if lit&1 else 0,12408),(56,3 if lit&2 else 1,12408),(4,6,12408),(5,7,12408),(39,2,16000),(49,3,16000)):
            for q in range(4):
                c=cell//10*40+cell%10*2+q//2*20+q%2;at=offset+index*132+q*33
                base[c*32:c*32+32]=base[at+1:at+33];base[11520+c]=base[at]
        pal=read('live_palette',128);expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=base[c*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4
                expected.append(pal[(base[11520+c]&7)*16+v])
        actors=read('actors',42)
        for i in range(6):
            e=actors[6+i*6:12+i*6]
            if not e[3]:continue
            pose=0 if e[4]==39 else 1+((e[2]>>6)&1)
            ox=e[0]-256 if e[0]>=240 else e[0];oy=e[1]-256 if e[1]>=240 else e[1]
            for x,y,color in poses[pose]['ink']:
                x+=ox;y+=oy
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=color
        hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes();graphic=read('opening_graphic')[0];hero=hero[12408+graphic*128:12408+(graphic+1)*128];a=actors[:6]
        for y in range(16):
            for x in range(16):
                b=hero[y*8+x//2];v=b&15 if x&1 else b>>4
                if v:expected[(a[1]+y)*160+a[0]+x]={5:0,6:104,7:175}[v]
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('West four-trap source pixels',frame,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(frame)
    from test_bottle_trap_states import ADDR,FIELDS
    for frame in range(256):
        step();raw=read('actors',42)
        for i in range(4):
            for at,value in {0xff98:raw[0]+8,0xff99:raw[1]+16,0xffee:g.read(0xc200+i),0xffef:g.read(0xc210+i),0xffec:g.read(0xc210+i),
                0xffeb:39,0xffbe:1,0xdbaf:6,0xffe8:6}.items():g.write(at,value)
            if g.read(0xc2e0+i):g.write(0xc2e0+i,g.read(0xc2e0+i)-1)
            g.setpair(0,i);g.call((0x752e,0x753f,0x75a1,0x75c2)[g.read(0xc290+i)],6)
            e=raw[6+i*6:12+i*6];m=spi(0xfcc+i*4,4);actual=[e[0],e[1],*m,e[2]>>2,e[5],e[2]&3,16 if i%2==0 else 128,16 if i<2 else 96]
            expected=[g.read(at+i) for at in ADDR]
            for j,offset in ((0,8),(1,16),(9,8),(10,16)):expected[j]-=offset
            assert actual==expected,('Native four-trap source state',frame,i,dict(zip(FIELDS,actual)),dict(zip(FIELDS,expected)))
        if frame in (0,1,15,31,63,127,191,255):pixels_check(frame)
    # Separate renderer fixtures begin only after the controller route and
    # live-motion comparison have completed. These writes isolate edge clips.
    route_screens=list(screens);clips=[]
    assert read('invincible')==b'\0'
    for variant in (0,1):
        for x,y in ((-2,40),(-1,40),(0,40),(144,40),(147,40),(64,-2),(64,-1),(64,0),(64,112),(64,114),(-2,-2),(147,-2),(-2,114),(147,114)):
            actors=[96,64,1,8,0,0]+[0]*36;actors[30:36]=[x&255,y&255,16,1,25,255]
            api.command(f'WRITE_MEM SRAM {s["actors"]} '+' '.join(map(str,actors)))
            api.command(f'WRITE_MEM SPIRAM {0x10fcc} '+' '.join(['0']*26))
            api.command(f'WRITE_MEM SRAM {s["opening_tick"]} {7 if variant else 0} 0')
            tick();pixels_check((variant,x,y));clips.append([variant,x,y])
    assert spi(key_at)==b'\0' and spi(flags_at+18)[0]&16
    return dict(passed=True,controller_route_without_state_writes=True,controller_steps=steps,paired_west_lock=True,one_key_spent_once=True,
        two_keese_defeated=True,north_shutter_opens_ignoring_four_immune_traps=True,both_original_torches=True,source_trap_fields=1024,source_screens=route_screens,isolated_keese_clip_screens=clips)
def earn_key(api,s,tick):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def step(mask=0):
        tick(mask);assert read('actors',4)[3]>0,('Normal Stalfos battle death',list(read('actors',18)))
    def walk(goal):
        for _ in range(16):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Stalfos room walk',goal,list(read('actors',18))))
    slot=read('selection')[0];keys=0x10f61+slot
    assert api.memory('SPIRAM',keys,1)==b'\0'
    walk((48,64))
    for frame in range(1000):
        raw=read('actors',18);enemies=[(i,raw[6+i*6:12+i*6]) for i in range(2) if raw[9+i*6]]
        if not enemies:break
        a=raw[:6];i,e=min(enemies,key=lambda q:abs(q[1][0]-a[0])+abs(q[1][1]-a[1]))
        if read('attack')!=b'\0':step();continue
        z=api.memory('SPIRAM',0x10fe0+i*15+6,1)[0];dx=e[0]-a[0];dy=e[1]-a[1]
        if z:step();continue
        if abs(dx)>abs(dy):
            if abs(dy)>=13:step((32 if dy>0 else 16));continue
            mask=128 if dx>0 else 64
        else:
            if abs(dx)>=13:step((128 if dx>0 else 64));continue
            mask=32 if dy>0 else 16
        if abs(dx)<24 and abs(dy)<24:step(mask);step();step(256)
        else:step(mask)
        if not frame%100:print('Controller Stalfos battle',frame,list(read('actors',18)),flush=True)
    else:raise AssertionError(('Normal Stalfos battle stalled',list(read('actors',18))))
    for _ in range(256):
        step()
        if api.memory('SPIRAM',keys,1)==b'\1' or api.memory('SPIRAM',0x10fc8,2)==bytes([1,0]):break
    else:raise AssertionError('Original key drop never reached pickup height')
    if api.memory('SPIRAM',keys,1)==b'\0':
        assert api.memory('SPIRAM',0x10fc8,2)==bytes([1,0]),('Key after real fight',list(api.memory('SPIRAM',0x10fc8,4)),list(api.memory('SPIRAM',keys,1)),list(read('actors',18)))
        walk((32,44));step()
    for _ in range(256):
        if api.memory('SPIRAM',keys,1)==b'\1':break
        step()
    else:raise AssertionError(('Key pickup at rest',list(api.memory('SPIRAM',0x10fc8,4)),list(read('actors',18)),list(read('jump_time')),list(read('world_room')),list(read('selection'))))
    print('Both original Stalfos defeated and first Small Key earned using controller input only',flush=True)
    return check(api,s,tick)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_west_fixture=True;Api.bottle_west_fast=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,bowwow_fixture=True);report['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-west-results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
