"""Check actual transition frames, all four directions, and forest combat."""
import json
from PIL import Image
from test_scanout import symbols
from export_ladx import rgb_dac

def check(api,out):
    s=symbols('combat');shots=[];transitions=[]
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=1):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+3)
    def decode(raw,attrs,pal,tiled=False):
        return [pal[attrs[y//8*20+x//8]*16+((raw[(y//8*20+x//8)*32+y%8*4+x%8//2 if tiled else y*80+x//2]>>(0 if x&1 else 4))&15)] for y in range(128) for x in range(160)]
    def stand(raw,x,y):
        return all(raw[11880+yy//16*10+xx//16] in (0,2,3,5,6,9,10) for xx in (x+3,x+12) for yy in (y+8,y+15))
    guard_start=s['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
    for at in range(guard_start,guard_end,64):api.command(f'WRITE_MEM SRAM {at} '+' '.join(['165']*min(64,guard_end-at)))
    east=None;chest_visits=0;original_slot=read('selection')
    cave=None
    for dest,direction in ((0x70,1),(0x71,3),(0x70,2),(0x71,3),(0x70,2),(0x71,3),(0x61,1),(0x62,3),(0x72,0),(0x73,3),(0x63,1),(0x73,0),(0x72,2),(0x62,1),(0x61,2),(0x60,2),(0x61,3),(0x60,2),(0x70,0),(0x80,0)):
        origin=read('world_room');src=(out/f'R{origin:02X}.DAT').read_bytes();dst=(out/f'R{dest:02X}.DAT').read_bytes()
        if dest==0x71 and read('forest_chests')&(1<<read('selection')):
            dst=bytearray(dst)
            for i,cell in enumerate((208,209,228,229)):
                patch=dst[21395+i*33:21395+(i+1)*33]
                dst[11520+cell]=patch[0];dst[cell*32:(cell+1)*32]=patch[1:]
        horizontal=direction>=2;reverse=direction in (1,2);limit=20 if horizontal else 16
        for p in range(16,97):
            start=(143 if direction==3 else 1,p) if horizontal else (p,1 if direction==1 else 111)
            end=(0 if direction==3 else 144,p) if horizontal else (p,112 if direction==1 else 0)
            edge=(144 if direction==3 else 0,p) if horizontal else (p,0 if direction==1 else 112)
            if stand(src,*start) and stand(src,*edge) and stand(dst,*end):break
        else:raise AssertionError(('No connected edge',origin,dest))
        write('entity_count',[0]);write('actors',[*start,direction,6,0,0]);api.frames(3)
        attrs=api.memory('SRAM',s['attributes'],360);pal=api.memory('SRAM',s['live_palette'],128)
        old=decode(api.memory('SPIRAM',0x12000,10240),attrs,pal)
        new=decode(dst,dst[11520:11880],dst[11960:12088],True)
        hud=api.memory('SPIRAM',0x14800,1280)
        api.command(f'SET_INPUT 0 {(32,16,64,128)[direction]} 1')
        started=False;seen=set();duration=0
        for duration in range(240):
            api.frames(1);state=read('scroll_state');step=read('scroll_step')
            assert not read('live_error'),('Transition error',origin,dest,read('live_error'))
            assert not read('live_missed'),('Missed transition frame',origin,dest,state,step,read('live_missed'))
            assert read('live_enabled'),('Blanked transition',origin,dest,state)
            if state:started=True
            if state==2 and step in (4,8,12) and step not in seen:
                seen.add(step);path=out/f'scroll-{origin:02X}-{dest:02X}-{step:02}.bmp'
                api.screenshot(path);im=Image.open(path).convert('RGB')
                actual=[im.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(128) for x in range(160)]
                # CAPTURE returns the completed host frame. The AVR may have
                # prepared another source while the preceding raster is still
                # awaiting host-frame publication (especially with vsync audio).
                # Allow two states of lag, but require one whole exact image;
                # mixed/tearing frames must still fail every comparison.
                matched=None
                for frame in (step,max(0,step-1),max(0,step-2)):
                    off=(limit-frame if reverse else frame)*8;first,second=(new,old) if reverse else (old,new)
                    expected=[]
                    for y in range(128):
                        for x in range(160):
                            xx=x+off if horizontal else x;yy=y if horizontal else y+off
                            panel=second if (xx>=160 if horizontal else yy>=128) else first
                            expected.append(rgb_dac(panel[(yy%128)*160+xx%160]))
                    if actual==expected:matched=frame;break
                if matched is None:
                    diagnostic=Image.new('RGB',(160,128));diagnostic.putdata(expected);diagnostic.resize((480,384),Image.Resampling.NEAREST).save(out/'scroll-failed-expected.png')
                    (out/'scroll-pixel-errors.json').write_text(json.dumps([(i%160,i//160,a,b) for i,(a,b) in enumerate(zip(actual,expected)) if a!=b]))
                assert matched is not None,('Scroll pixels',origin,dest,step)
                view=Image.new('RGB',(160,128));view.putdata(actual);view.resize((480,384),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
                shots.append(path.with_suffix('.png').name)
                assert api.memory('SPIRAM',0x14800,1280)==hud,'HUD moved during scroll'
            if started and not state:break
        assert started and not read('scroll_state'),('Transition timeout',origin,dest,duration)
        assert read('world_room')==dest and tuple(api.memory('SRAM',s['actors'],2))==end
        assert seen,('No visible intermediate frames',origin,dest)
        assert read('opening_music')==dst[12407]
        transitions.append(dict(source=origin,target=dest,frames=duration+1,direction=direction))
        if dest==0x62 and cave is None:
            from check_cave import check as check_cave
            cave=check_cave(api,out)
        if dest==0x71 and east is None:
            from check_east import check as check_east
            east=check_east(api,out)
        if dest==0x71:
            chest_visits+=1
            if chest_visits==2:
                assert read('forest_chests')&(1<<original_slot)
                write('selection',[(original_slot+1)%3])
            if chest_visits==3:
                assert not read('forest_chests')&(1<<read('selection'))
                assert api.memory('SPIRAM',208*32,32)==dst[208*32:209*32]
                write('selection',[original_slot]);east['per_file_chest']=True
        if dest in (0x70,0x60,0x61):
            api.frames(3);api.screenshot(out/f'forest-{dest:02X}.bmp')
        if dest==0x70 and direction==1:
            assert read('entity_count')==4
            assert [api.memory('SRAM',s['actors']+i*6+4,1)[0] for i in (1,2)]==[11,11]
            # Isolate enemy interactions in an open patch of original floor.
            pairs=[(x,y) for y in range(24,89) for x in range(24,113) if stand(dst,x,y) and stand(dst,x+16,y) and stand(dst,x+24,y) and stand(dst,x+10,y)]
            assert pairs;lx,ly=pairs[len(pairs)//2]
            write('actors',[lx,ly,3,6,0,0]);write('entity_count',[2])
            write('actors',[lx+24,ly,2,2,11,0],6);write('actors',[0,0,0,0,12,0],12)
            write('opening_tick',[127,0]);api.frames(1)
            api.frames(1)
            assert api.memory('SRAM',s['actors']+15,2)==bytes([1,12]),'Moblin did not shoot'
            write('actors',[0],15);write('opening_tick',[40,0]);write('actors',[lx+16,ly,2,2,11,0],6)
            press(256);assert api.memory('SRAM',s['actors']+9,1)==b'\1','First sword hit'
            api.frames(22);write('actors',[lx+16,ly,2,1,11,0],6);press(256)
            assert api.memory('SRAM',s['actors']+9,1)==b'\0','Second sword hit'
            write('entity_count',[0]);api.command('SET_INPUT 0 1 20');api.frames(3)
            assert read('shield_use')
            write('entity_count',[1]);write('actors',[lx,ly,3,6,0,0]);write('invincible',[0])
            write('actors',[lx+10,ly,2,1,12,0],6);api.frames(3)
            assert api.memory('SRAM',s['actors']+3,1)==b'\6','Shield damage'
            shot=api.memory('SRAM',s['actors']+6,6)
            assert shot[2:5]==bytes([3,1,12]) and shot[5],'Arrow did not recoil from shield'
            api.command('SET_INPUT 0 0 3');api.frames(3)
            write('invincible',[0]);write('actors',[lx+10,ly,2,1,12,0],6);api.frames(3)
            assert api.memory('SRAM',s['actors']+3,1)==b'\5','Arrow damage'
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Transition stack guard',untouched)
    result=dict(passed=True,transitions=transitions,pictures=shots,blank_frames=0,missed_frames=0,fixed_hud=True,moblin_arrows=True,sword_hits=True,shield_block=True,arrow_damage=True,stack_guard_untouched_bytes=untouched)
    result['east']=east
    result['cave']=cave
    (out/'scroll-results.json').write_text(json.dumps(result,indent=2));return result
