"""Verify live video against room packs and independent sprite compositing."""
import json
from pathlib import Path
from PIL import Image
from export_ladx import rgb_dac
from room_pack import read_pack
from test_scanout import symbols
ROOT=Path(__file__).resolve().parents[1]

def check(api,out):
    sym=symbols('sprites')
    fixture=json.loads((out/'fixture.json').read_text())
    def read(name,n=1):return int.from_bytes(api.memory('SRAM',sym[name],n),'little')
    def state():return {k:read(k,2 if k in ('live_frames','live_updates') else 1) for k in
        ('live_enabled','live_busy','live_missed','live_error','live_room','live_count','live_peak','live_frames','live_updates')}
    def press(mask,n=2):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+4)
    def picture(label):
        api.frames(3)
        room=read('live_room');name=fixture['rooms'][room]
        pack=read_pack((ROOT/'default/rooms/packs'/f'{name}.RPK').read_bytes())
        parts=pack['parts'];expected=[];priority=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8
                b=parts['background'][pack['refs'][cell]+(y%8)*2+(x%8)//4]
                color=(b>>(6-2*(x%4)))&3
                expected.append(parts['palettes_dac'][(parts['attributes'][cell]&7)*4+color])
                priority.append(bool(color and parts['attributes'][cell]&128))
        positions=list(zip(*[iter(api.memory('SRAM',sym['positions'],12))]*2))
        for sx,sy in positions:
            for py in range(16):
                for px in range(16):
                    c=fixture['sprite'][py*16+px];i=(sy+py)*160+sx+px
                    if c and not priority[i]:expected[i]=fixture['palette'][c]
        fb=api.memory('SPIRAM',0x12000,10240)
        pal=api.memory('SRAM',sym['live_palette'],128)
        attrs=api.memory('SRAM',sym['attributes'],320)
        actual=[pal[(attrs[y//8*20+x//8]&7)*16+((fb[y*80+x//2]>>(0 if x&1 else 4))&15)] for y in range(128) for x in range(160)]
        assert actual==expected,(label,'SPI framebuffer mismatches',sum(a!=b for a,b in zip(actual,expected)))
        path=out/f'{label}.bmp';api.screenshot(path)
        source=Image.open(path).convert('RGB')
        captured=[source.getpixel((8+int((x+.5)*624/160),49+y)) for y in range(128) for x in range(160)]
        want=[rgb_dac(c) for c in expected]
        assert captured==want,(label,'Actual scanout mismatches',sum(a!=b for a,b in zip(captured,want)))
        image=Image.new('RGB',(160,128));image.putdata(captured)
        image.resize((480,384),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
        print(label,'20480 actual video pixels verified',flush=True)
        return dict(room=name,positions=positions,pixels=20480)
    assert read('live_enabled')==1 and read('live_error')==0,state()
    guard_start=sym['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
    assert guard_end-guard_start>=64,(guard_start,guard_end)
    for a in range(guard_start,guard_end,64):
        api.command(f'WRITE_MEM SRAM {a} '+' '.join(['165']*min(64,guard_end-a)))
    cadence=[];pictures=[]
    for room in range(4):
        assert read('live_room')==room,state()
        first=state()
        for mask in (128,32,64,16):press(mask,60)
        last=state();delta=(last['live_updates']-first['live_updates'])&65535
        assert delta==256,(first,last,delta)
        assert last['live_missed']==0 and last['live_error']==0,last
        cadence.append(dict(room=fixture['rooms'][room],frames=256,updates=delta,peak_tiles=last['live_peak']))
        press(1);assert read('live_pause')==1
        pictures.append(picture(f'room-{room}'))
        if room==0:
            for label,mask in [('right',128),('bottom',32),('left',64),('top',16)]:
                press(mask,160);pictures.append(picture(label))
            other=api.memory('SRAM',sym['positions']+2,2)
            press(128,other[0]);press(32,other[1])
            pictures.append(picture('overlap'))
            press(128,25);pictures.append(picture('overlap-restored'))
        press(1);assert read('live_pause')==0
        if room<3:
            press(256);api.frames(90)
    final=state();assert final['live_missed']==0 and final['live_error']==0,final
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Stack guard',untouched)
    report=dict(cadence=cadence,final=final,pictures=pictures,pixels_verified=sum(p['pixels'] for p in pictures),
        stack_guard_untouched_bytes=untouched,mixer_cycles_per_hsync=213,allocated_scratch_tiles=64,
        spi_ram_bytes=131072,framebuffer_bytes=10240)
    (out/'live-results.json').write_text(json.dumps(report,indent=2))
    return report
