"""Normal room39 puzzle, source Feather/powder and canonical Mimic return loop."""
import hashlib,json
from pathlib import Path
from normal_route import room_plan,stand,CAVE
ROOT=Path(__file__).resolve().parents[1]
def check(api,s,tick,times,guards):
    def read(n,k=1):return api.memory('SRAM',s[n],k)
    def spi(at,k=1):return api.memory('SPIRAM',0x10000+at,k)
    steps=0;screens=[];jump_samples=[];button_fields=0
    m=json.loads((ROOT/'default/bottle-button/manifest.json').read_text());slot=read('selection')[0];keys=0xf61+slot;flags=0xf64+slot*32
    from export_bottle_stalfos import source
    from room_assets import pixels,rgb555
    from export_ladx import dac
    g=source(0x39,bytes([144,145,156,147]))[0]['g'];colors=list(map(dac,rgb555(g.mem[0xdc50:0xdc90])))
    def step(mask=0):
        nonlocal steps,button_fields
        old_room=read('world_room')[0];old_charge=read('bottle_button_charge')[0];old_pressed=read('bottle_button_pressed')[0]
        tick(mask);steps+=1
        assert read('actors',4)[3],('Button loop death',steps,list(read('actors',30)))
        if old_room==25 and read('world_room')==b'\x19' and not read('dialogue')[0] and not read('jump_time')[0] and not read('scroll_state')[0]:
            a=read('actors',2);cell=((a[1]+8)//16)*10+(a[0]+8)//16
            for at,v in {0xc1ca:old_charge,0xc1cb:old_pressed,0xffaf:0xaa if cell==58 else 0x0d,0xc13b:80,0xfff6:0x39}.items():g.write(at,v)
            original=g.step
            def stop():
                if g.pc==0x7840:g.pc=g.pop();g.steps+=1
                else:original()
            g.step=stop;g.call(0x7804,2);g.step=original
            assert (read('bottle_button_charge')[0],read('bottle_button_pressed')[0])==(g.read(0xc1ca),g.read(0xc1cb)),('Native button charge',steps,cell,old_charge,old_pressed)
            button_fields+=1
    def walk(goal):
        step(1);step(1)
        for _ in range(40):
            a=tuple(read('actors',2))
            if a==goal:return
            for old,dest,mask,n,jump in room_plan(read('physics',80),a,{goal},jumps=False):
                step(mask|1);step(1);step(1)
                if tuple(read('actors',2))!=dest:break
        raise AssertionError(('Button loop walk',goal,list(read('actors',30)),list(read('physics',80))))
    def edge(mask,room):
        for _ in range(180):
            if read('world_room')==bytes([room]):break
            step(mask|1)
        else:raise AssertionError(('Button loop edge',room,list(read('actors',30))))
        for _ in range(180):
            if read('scroll_state')==b'\0':break
            step(1)
        else:raise AssertionError('Button loop scroll stalled')
        step(1);step(1)
    def pixels_check(label):
        assert read('world_room')==b'\x19' and read('dialogue')==read('attack')==read('cut_time')==b'\0'
        raw=bytearray((ROOT/'default/bottle/19.bin').read_bytes());pal=read('live_palette',128);state=read('bottle_switch_state')[0];status=spi(flags+25)[0]
        def patch(cell,at):
            for q in range(4):
                c=cell//10*40+cell%10*2+q//2*20+q%2;raw[c*32:c*32+32]=raw[at+q*33+1:at+q*33+33];raw[11520+c]=raw[at+q*33]
        for cell,kind in m['switch_cells']:patch(cell,17000+((2 if state else 0) if not kind else (3 if state else 5))*132)
        if read('bottle_button_pressed')[0]:patch(58,16528)
        if status&8:patch(38 if status&32 else 28,16000+((2 if status&32 else 0)+bool(status&16))*132)
        expected=[]
        for y in range(128):
            for x in range(160):
                c=y//8*20+x//8;b=raw[c*32+(y&7)*4+(x&7)//2];v=b&15 if x&1 else b>>4;expected.append(pal[(raw[11520+c]&7)*16+v])
        def overlay(ink,px,py):
            for x,y,c in ink:
                x+=px;y+=py
                if 0<=x<160 and 0<=y<128:expected[y*160+x]=c
        def oam(entries):
            ink={}
            for sy,sx,t,f in reversed(entries):
                tile=[*pixels(g.vram[(f>>3)&1][t*16:t*16+16]),*pixels(g.vram[(f>>3)&1][t*16+16:t*16+32])]
                for y in range(16):
                    for x in range(8):
                        c=tile[(15-y if f&64 else y)*8+(7-x if f&32 else x)]
                        if c:ink[sx-80+x,sy-80+y]=colors[(f&7)*4+c]
            return [[x,y,c] for (x,y),c in ink.items()]
        a=read('actors',30);e=a[6:12];overlay(m['poses'][0]['ink'],e[0],e[1])
        for e in (a[12:18],a[18:24]):
            if e[3] and e[5]:overlay(m['poses'][2]['ink'],e[0],e[1])
        e=a[24:30]
        if e[3]:
            p=m['floating_poses'][(int.from_bytes(read('opening_tick',2),'little')>>3)&7]['oam'];overlay(oam(p[:1]+p[2:]),e[0],e[1]-e[2])
            if not ((int.from_bytes(read('opening_tick',2),'little')^3)&1):overlay(oam(p[1:2]),e[0],e[1])
        graphic=read('opening_graphic')[0];body=(ROOT/'default/combat/BEDROOM.DAT').read_bytes()[12408+graphic*128:12408+(graphic+1)*128];ink=[]
        for y in range(16):
            for x in range(16):
                b=body[y*8+x//2];v=b&15 if x&1 else b>>4
                if v:ink.append([x,y,{5:0,6:104,7:175}.get(v,pal[v])])
        t=read('jump_time')[0]&63;lift=(33-t)*t//16 if read('jump_time')[0]&128 else 0
        if not(read('invincible')[0]&4):overlay(ink,a[0],max(0,a[1]-lift))
        fb=api.memory('SPIRAM',0x12000,10240);attrs=read('attributes',360);actual=[]
        for y in range(128):
            for x in range(160):
                b=fb[y*80+x//2];v=b&15 if x&1 else b>>4;actual.append(pal[(attrs[y//8*20+x//8]&7)*16+v])
        assert actual==expected,('Button room source raster',label,list(a),next((i,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b))
        screens.append(label)
    def jump(mask,label):
        step(1);step(1);seen=False;samples=[]
        for field in range(45):
            t=read('jump_time')[0]
            if seen and not t:break
            step(1 if (t&63)==1 and seen else mask|257)
            t=read('jump_time')[0]
            if t:seen=True;samples.append(t&63)
            if read('world_room')==b'\x19' and t and (t&63) in (32,24,17,10,1):pixels_check(label+' t'+str(t&63))
        else:raise AssertionError(('Jump never landed',label,list(read('actors',30))))
        step(1);step(1);assert seen and samples==list(range(32,0,-1)),('Original33field flight',label,samples)
        assert stand(read('physics',80),*read('actors',2),CAVE),('Bad landing',label,list(read('actors',30)))
        jump_samples.append(label)
    def close_dialogue():
        for field in range(400):
            if read('dialogue')==b'\0':break
            step(256 if field%4==0 else 0)
        else:raise AssertionError('Button key dialogue failed to close')
        step(1);step(1)
    def crystal(mask):
        step(1);step(1);step(mask|256)
        for _ in range(35):step(1)
    assert read('world_room')==b'\x18' and read('bottle_switch_state')==b'\0'
    walk((64,16));walk((112,16));walk((112,64));walk((136,64));edge(128,25)
    assert read('entity_count')==b'\4' and list(read('actors',30)[10:30:6])==[102,45,45,134]
    pixels_check('normal west entry')
    walk((32,64));jump(128,'west pit');walk((64,64))
    walk((64,60));powder=spi(0x9055+slot)[0];jump(128,'floating powder pit');walk((96,64))
    assert not read('actors',30)[27] and spi(0x9055+slot)==bytes([min(20,powder+10)]),('Actual floating powder pickup',list(read('actors',30)),powder,list(spi(0x9055+slot)))
    walk((96,80));jump(128,'button island');walk((128,80))
    for _ in range(40):step(1)
    assert read('bottle_button_pressed')==b'\x60' and spi(flags+25)[0]&8 and read('physics',80)[28]==0x60
    pixels_check('pressed button and revealed key chest');print('Normal Feather jumps collected floating powder and activated source24field button/chest',flush=True)
    crystal(32);assert read('bottle_switch_state')==b'\2'
    jump(16,'right island north pit');walk((128,48));step(17);step(1);step(1);before=spi(keys)[0];step(256);step(1);step(1)
    assert read('dialogue')!=b'\0' and spi(keys)==bytes([before+1]) and spi(flags+25)[0]&16
    close_dialogue();pixels_check('opened second key chest');walk((128,48));jump(64,'upper west bridge');walk((96,48));jump(16,'upper north pit');walk((64,16));edge(16,20)
    assert list(read('actors',24)[9:18:6])==[2,2]
    print('Normal southern route entered the main Masked Mimic arena',list(read('actors',24)),flush=True)
    for frame in range(1400):
        raw=read('actors',24);a=raw[:6];enemies=[e for e in (raw[6:12],raw[12:18]) if e[3]]
        if not enemies:break
        if not frame%150:print('Canonical Mimic fight',frame,list(raw),flush=True)
        assert not read('jump_time')[0] and not read('exploration')[0]
        if read('attack')[0]:step();continue
        e=min(enemies,key=lambda e:abs(e[0]-a[0])+abs(e[1]-a[1]));dx=e[0]-a[0];dy=e[1]-a[1]
        if e[5]:step();continue
        if (abs(dx)<22 and abs(dy)<10) or (abs(dy)<22 and abs(dx)<10):
            toward=(128 if dx>0 else 64) if abs(dx)>abs(dy) else (32 if dy>0 else 16);away={128:64,64:128,32:16,16:32}[toward]
            step(away);step(toward|256)
        else:
            p=read('physics',80);goals={(x,y) for x in range(max(0,e[0]-20),min(144,e[0]+20)+1) for y in range(max(0,e[1]-20),min(112,e[1]+20)+1) if ((16<=abs(x-e[0])<=20 and abs(y-e[1])<9) or (16<=abs(y-e[1])<=20 and abs(x-e[0])<9)) and stand(p,x,y,CAVE)}
            path=room_plan(p,(a[0],a[1]),goals,jumps=False);step(path[0][2] if path else 0)
    else:raise AssertionError(('Canonical Mimic fight stalled',list(read('actors',24))))
    cache=spi(0xf800+slot*13,13);at=list(cache[1:7]).index(0x34);assert cache[7+at]&3==3
    print('Both Mimics defeated normally; source six-room cache retained both death bits',flush=True)
    # Return via all original rooms; the fixed A6 barrier remains untouched.
    walk((64,96));edge(32,25);walk((64,16));walk((96,16));jump(32,'return upper bridge');walk((96,48));jump(128,'return right island');walk((128,48));jump(32,'return button');walk((128,80));crystal(32);assert read('bottle_switch_state')==b'\0'
    jump(64,'return center island');walk((96,64));jump(64,'return middle pit');walk((64,64));jump(64,'return west pit');walk((8,64));edge(64,24)
    walk((109,64));crystal(64);assert read('bottle_switch_state')==b'\2'
    walk((112,16));walk((64,16));edge(16,19);walk((128,64))
    for _ in range(640):
        spark=read('actors',24)[18:24]
        if (spark[0]<64 or spark[0]>=240) and 64<spark[1]<128:break
        step(1)
    else:raise AssertionError('No safe ordinary Spark doorway window')
    walk((136,48));edge(128,20)
    assert not read('actors',24)[9] and not read('actors',24)[15],('Mimics incorrectly respawned on return',list(read('actors',24)))
    before=spi(keys)[0];walk((32,44))
    for _ in range(180):step(1)
    assert spi(keys)==bytes([before+1]) and spi(flags+20)[0]&16,('Canonical return key lost',list(spi(keys)),before,list(read('actors',24)))
    spiked=None
    if getattr(api,'bottle_spiked_canonical',False):
        # Revisit the same authored southern loop to enter room34's main
        # arena, keeping the fixed A6 barrier and all earned inventory intact.
        walk((8,48));edge(64,19);walk((128,64));walk((64,104));edge(32,24)
        walk((109,64));crystal(64);assert read('bottle_switch_state')==b'\0'
        walk((112,64));edge(128,25);walk((32,64));jump(128,'beetle route west pit');walk((64,64));jump(128,'beetle route middle pit');walk((96,80));jump(128,'beetle route button');walk((128,80));crystal(32)
        assert read('bottle_switch_state')==b'\2'
        jump(16,'beetle route north island');walk((128,48));jump(64,'beetle route open chest');walk((96,48));jump(16,'beetle route upper bridge');walk((64,16));edge(16,20)
        walk((136,48));edge(128,21)
        from check_bottle_spiked import check as spiked_check
        spiked=spiked_check(api,s,tick,times,guards,setup=False)
    guard=b''.join(api.memory('SRAM',at,n) for at,n in guards);untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard));assert untouched>=64,untouched;assert max(times)<212800,max(times)
    return dict(passed=True,canonical_mimic_return_loop=True,canonical_spiked=spiked,no_encounter_setup_writes=True,floating_powder_collected=True,source33field_jumps=jump_samples,source_rasters=screens,source_button_fields=button_fields,both_mimics_defeated=True,original_fixed_blocks_preserved=True,real_return_key_collected=True,stack_guard_untouched_bytes=untouched,worst_cycles=max(times),steps=steps)
def main():
    from check_tail_chain import Api,run_fixture
    Api.bottle_fixture=True;Api.bottle_stalfos_fixture=True;Api.bottle_south_fixture=True;Api.bottle_button_fixture=True
    images=[ROOT/'default'/n for n in ('chain-overworld','chain-tail')];h=hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest();r=run_fixture(images,False,bowwow_fixture=True);r['rom_sha256']=h;assert hashlib.sha256((images[0]/'LINKAWAK.UZE').read_bytes()).hexdigest()==h
    (images[0]/'bottle-button-results.json').write_text(json.dumps(r,indent=2)+'\n');print(json.dumps(r,indent=2))
if __name__=='__main__':main()
