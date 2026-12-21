"""Controller-only north Bottle route, following the earned west-door key."""
import hashlib,json
from pathlib import Path
from normal_route import room_plan,stand,CAVE
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    steps=0
    def step(mask=0):
        nonlocal steps
        tick(mask);steps+=1
        assert read('actors',4)[3]>0,('North route death',steps,list(read('actors',12)))
    def walk(goal):
        for _ in range(20):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('North path',goal,list(read('actors',12))))
    screens=[]
    def pixels_check(label):
        raw=bytearray((ROOT/'default/bottle/0E.bin').read_bytes());lit=read('bottle_lit')[0]
        opened=bool(spi(0xf64+read('selection')[0]*32+14)[0]&16)
        for cell,index,base in ((53,2 if lit&1 else 0,12408),(56,3 if lit&2 else 1,12408),(24,1 if opened else 0,16000)):
            for q in range(4):
                cell8=cell//10*40+cell%10*2+q//2*20+q%2;off=base+index*132+q*33
                raw[cell8*32:cell8*32+32]=raw[off+1:off+33];raw[11520+cell8]=raw[off]
        pal=read('live_palette',128);expected=[]
        for y in range(80):
            for x in range(160):
                cell=y//8*20+x//8;b=raw[cell*32+(y&7)*4+(x&7)//2];ink=b&15 if x&1 else b>>4
                expected.append(pal[(raw[11520+cell]&7)*16+ink])
        poses=json.loads((ROOT/'default/bottle-north/manifest.json').read_text())['source_poses']
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<80:expected[y*160+x]=c
        a=read('actors',12);e=a[6:]
        if read('bottle_beak_hold')!=b'\0' and read('dialogue')!=b'\0':overlay(poses[2]['ink'],a[0],a[1]-16)
        if e[3]:overlay(poses[e[2]&1]['ink'],e[0],e[1])
        graphic=read('opening_graphic')[0];hero=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()[12408+graphic*128:12408+(graphic+1)*128]
        if not(read('invincible')[0]&4):
            ink=[]
            for y in range(16):
                for x in range(16):
                    b=hero[y*8+x//2];c=b&15 if x&1 else b>>4
                    if c:ink.append([x,y,{5:0,6:104,7:175}[c]])
            overlay(ink,a[0],a[1])
        frame=api.memory('SPIRAM',0x12000,6400);attrs=read('attributes',200);actual=[]
        for y in range(80):
            for x in range(160):
                b=frame[y*80+x//2];ink=b&15 if x&1 else b>>4
                actual.append(pal[(attrs[y//8*20+x//8]&7)*16+ink])
        assert actual==expected,('North source raster',label,next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(label)
    assert read('world_room')==bytes([16]);walk((64,32));step(273)
    for _ in range(31):step(17)
    for _ in range(180):
        if read('world_room')==bytes([14]):break
        step(17)
    else:raise AssertionError('North doorway stalled')
    print('Entered Hardhat Beetle/Stone Beak room through actual west-room shutter',list(read('actors',12)),flush=True)
    assert read('entity_count')==b'\1' and read('actors',12)[10]==32
    for _ in range(180):
        if read('scroll_state')==b'\0':break
        step(1)
    else:raise AssertionError('North scroll did not finish')
    step(1);step(1)
    pixels_check('entry')
    powder=spi(0x9055+read('selection')[0])[0]
    for x,lit in ((48,1),(96,3)):
        walk((x,96));step(17);step();step(512)
        for _ in range(44):step(1)
        assert read('bottle_lit')==bytes([lit]) and read('bottle_darkness')==bytes([4 if lit==1 else 0])
        pixels_check('north torches '+str(lit))
    assert spi(0x9055+read('selection')[0])==bytes([powder-2])
    walk((64,80));step(273)
    for _ in range(31):step(17)
    step();assert read('jump_time')==b'\0',('North Feather',list(read('jump_time')),list(read('actors',12)))
    print('Crossed original pit band with Feather',list(read('actors',12)),flush=True)
    walk((64,48));step(17);step();step(256)
    slot=read('selection')[0];flags=0xf64+slot*32
    assert spi(flags+14)[0]&16,('North chest interaction',list(read('actors',12)),list(read('dialogue')))
    assert read('dialogue')!=b'\0'
    assert read('physics',80)[24]==0x60
    pixels_check('Stone Beak held above opened chest')
    for _ in range(1200):
        if read('dialogue')==b'\0':break
        step(256 if _%20==0 else 0)
    else:raise AssertionError('Stone Beak dialogue did not close')
    print('Collected persistent Stone Beak and closed source dialogue using controller input',flush=True)
    # Stand north of the beetle and push it into the horizontal pit band.
    for frame in range(1600):
        raw=read('actors',12);a=raw[:6];e=raw[6:]
        if not e[3]:break
        if read('attack')!=b'\0' or e[5]:step(1);continue
        dx=e[0]-a[0];dy=e[1]-a[1]
        # We need to stand north of it to knock it down into row four.
        if abs(dx)<13 and 0<dy<26:step(33);step();step(256)
        else:
            p=read('physics',80)
            goals={(x,y) for x in range(max(0,e[0]-12),min(144,e[0]+12)+1,4)
                for y in range(max(0,e[1]-24),max(0,e[1]-15),4) if stand(p,x,y,CAVE)}
            if not goals:goals={(48,24),(96,24)}
            if goals:
                path=room_plan(p,(a[0],a[1]),goals,jumps=False)
                step((path[0][2] if path else 0)|1)
            else:step(1)
        if not frame%100:print('North beetle fight',frame,list(read('actors',12)),flush=True)
    else:raise AssertionError(('North beetle fight stalled',list(read('actors',12))))
    for _ in range(6):step()
    assert read('bottle_gate')==b'\2',('North gate',list(read('bottle_gate')),list(read('physics',80)[74:76]))
    print('Controller sword/shield recoil put beetle in pit and opened bottom shutter',flush=True)
    for _ in range(32):
        if read('attack')==b'\0':break
        step()
    walk((64,48));step(289)
    assert read('jump_time')!=b'\0','Return Feather did not start'
    for _ in range(31):step(33)
    step();assert tuple(read('actors',2))==(64,80),('Return Feather landing',list(read('actors',12)))
    walk((64,104))
    for _ in range(180):
        if read('world_room')==bytes([16]):break
        step(33)
    else:raise AssertionError('North exit after pit defeat')
    for _ in range(180):
        if read('world_room')==bytes([14]):break
        step(17)
    else:raise AssertionError('North re-entry')
    for _ in range(4):step(1)
    assert read('physics',80)[24]==0x60 and spi(flags+14)[0]&16
    for other in range(3):
        if other!=slot:assert spi(0xf64+other*32+14)==b'\0'
    pixels_check('opened chest restored on re-entry')
    # Now compare the actual AVR/SPI wrapper in a safe controller-idle
    # interval. The pit band separates the beetle from Link at the entry.
    from export_bottle_stalfos import source
    g=source(0x2e)[0]['g'];g.call(0x6cce,1)
    for at in range(0xc200,0xc490,16):g.write(at,0)
    g.setpair(0,0);g.setpair(1,32);g.call(0x4871,3)
    e=read('actors',12)[6:];m=spi(0xfcc,4)
    for at,value in {0xc200:e[0]+8,0xc210:e[1]+16,0xc260:m[0],0xc270:m[1],0xc240:m[2],0xc250:m[3],0xc280:5,0xc3a0:32}.items():g.write(at,value)
    rng=spi(0xfc7)[0];original=g.step
    def source_step():
        nonlocal rng
        if g.pc==0x280d:
            if not rng:rng=0xa7
            rng^=(rng<<3)&255;rng^=rng>>5;rng^=(rng<<1)&255
            g.r[7]=rng;g.pc=g.pop();g.steps+=1
        else:original()
    g.step=source_step
    for frame in range(512):
        a=read('actors',12);counter=(int.from_bytes(read('opening_tick',2),'little')+1)&255
        for at,value in {0xff98:a[0]+8,0xff99:a[1]+16,0xffee:g.read(0xc200),0xffef:g.read(0xc210),0xffec:g.read(0xc210),0xffeb:32,0xffbe:0,0xffe7:counter,0xdbaf:6,0xffe8:6}.items():g.write(at,value)
        g.setpair(0,0);g.call(0x4f54,6);step(1);e=read('actors',12)[6:];m=spi(0xfcc,4)
        actual=(e[0],e[1],*m,e[2]);expected=((g.read(0xc200)-8)&255,(g.read(0xc210)-16)&255,*(g.read(at) for at in (0xc260,0xc270,0xc240,0xc250,0xc3b0)))
        assert actual==expected,('Native beetle motion',frame,actual,expected)
        assert spi(0xfc7)==bytes([rng])
        if frame in (0,7,127,511):pixels_check('source motion '+str(frame))
    print('Native Hardhat Beetle matched 512 original movement fields and source rasters',flush=True)
    return dict(source_motion_fields=512,source_screens=screens,stone_beak_reentry_and_file_isolation=True,passed=True,north_room=14,controller_only=True,stone_beak_collected=True,beetle_pit_defeat=True,steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_west_fixture=True;Api.bottle_west_fast=True;Api.bottle_north_fixture=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()
    report=run_fixture(images,False,bowwow_fixture=True);report['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-north-results.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
