"""Play the opening transitions; compare captured scanout with packed scene art."""
import json
from PIL import Image
from test_scanout import symbols
from export_ladx import rgb_dac
from original_hud import render as hud_reference

def check(api,out):
    s=symbols('combat');pictures=[];page_changes=[]
    def read(n,size=1):return int.from_bytes(api.memory('SRAM',s[n],size),'little')
    def write(n,v):api.command(f'WRITE_MEM SRAM {s[n]} '+' '.join(map(str,v)))
    def press(mask,n=2):
        active=read('dialogue');page=read('dialogue_page')
        api.command(f'SET_INPUT 0 {mask} {n}')
        for _ in range(n+4):
            api.frames(1)
            if active:assert read('live_enabled') and not read('live_missed'), 'Dialogue blanked scanout'
        if active and read('dialogue_page')!=page:page_changes.append((active,page,read('dialogue_page')))
        assert not read('live_error'),read('live_error')
    def picture(label,dialog=False):
        for _ in range(60):
            assert not read('live_error'),read('live_error')
            if read('live_enabled'):break
            api.frames(10)
        assert read('live_enabled'),'Opening load timed out'
        api.frames(3)
        raw=(out/('VILLAGE.DAT' if read('opening_room') else 'BEDROOM.DAT')).read_bytes()
        pal=api.memory('SRAM',s['live_palette'],128);attrs=raw[11520:11880]
        expected=[]
        for y in range(144):
            for x in range(160):
                cell=y//8*20+x//8;b=raw[cell*32+y%8*4+x%8//2]
                expected.append(pal[attrs[cell]*16+((b&15) if x&1 else b>>4)])
        x,y=api.memory('SRAM',s['actors'],2);graphic=read('opening_graphic')
        sprite=raw[12408+graphic*128:12408+(graphic+1)*128]
        for py in range(16):
            for px in range(16):
                b=sprite[py*8+px//2];c=b&15 if px&1 else b>>4
                if c:expected[(y+py)*160+x+px]=pal[attrs[(y+py)//8*20+(x+px)//8]*16+c]
        font=(out/'TEXTFONT.DAT').read_bytes()
        def glyph(cell,g):
            for yy in range(8):
                for xx in range(8):
                    b=font[g*32+yy*4+xx//2];c=b&15 if xx&1 else b>>4
                    expected[(cell//20*8+yy)*160+cell%20*8+xx]=pal[112+c]
        bit=1<<read('selection')
        expected[128*160:]=hud_reference(api.memory('SRAM',s['actors']+3,1)[0],read('wallets',2),bool(read('shields')&bit),bool(read('swords')&bit))
        if dialog:
            for yy in range(80,128):
                for xx in range(8,152):expected[yy*160+xx]=pal[113 if yy in (80,127) or xx in (8,151) else 112]
            data=(out/'DIALOG.DAT').read_bytes();base=read('dialogue_base',2)+1+read('dialogue_page')*32
            for i,g in enumerate(data[base:base+read('dialogue_char')]):
                if g>=240:
                    g=api.memory('SRAM',s['names']+read('selection')*5+g-240,1)[0]
                    g=126 if g==52 else 62 if g==51 else g
                glyph((11+i//16*2)*20+2+i%16,g)
        path=out/f'opening-{label}.bmp';api.screenshot(path);source=Image.open(path).convert('RGB')
        actual=[source.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(144) for x in range(160)]
        im=Image.new('RGB',(160,144));im.putdata(actual);im.resize((480,432),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
        desired=list(map(rgb_dac,expected));errors=sum(a!=b for a,b in zip(actual,desired))
        if errors:
            im.putdata(desired);im.resize((480,432),Image.Resampling.NEAREST).save(out/f'opening-{label}-expected.png')
        assert not errors,(label,errors)
        pictures.append(label)
    def close_dialog():
        for _ in range(50):
            if not read('dialogue'):return
            press(256)
        raise AssertionError('Dialogue did not close')
    assert read('screen')==4
    guard_start=s['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
    for a in range(guard_start,guard_end,64):
        api.command(f'WRITE_MEM SRAM {a} '+' '.join(['165']*min(64,guard_end-a)))
    for _ in range(40):
        if read('dialogue'):break
        api.frames(10)
    assert read('dialogue')==1,('wake',read('opening_phase'),read('opening_tick',2),read('live_error'))
    press(256);api.frames(2);picture('marin',True)
    close_dialog();assert read('opening_phase')==2
    press(128);api.frames(2);assert read('opening_phase')==6
    x,y=api.memory('SRAM',s['actors'],2)
    assert 48<x<63 and y==36,(x,y)
    api.frames(20);assert read('opening_phase')==3
    picture('awake')
    # Walk around Marin from the real landing point, then approach the door.
    # The old teleport landed below her and incorrectly bypassed this route.
    press(64,2);press(32,25);press(128,11);press(32,40)
    assert read('dialogue')==3,('Door route',list(api.memory('SRAM',s['actors'],2)))
    close_dialog();assert not read('opening_room')
    write('actors',[96,64]);press(256);assert read('dialogue')==4
    close_dialog();assert read('opening_phase')==4
    api.frames(140);assert read('dialogue')==5 and read('shields')&(1<<read('selection'))
    close_dialog();api.frames(3);picture('shield')
    write('actors',[72,95]);press(32);api.frames(120)
    assert read('opening_room')==1;picture('village')
    press(16,8);api.frames(120);assert not read('opening_room')
    assert read('opening_phase')==3 and not read('dialogue')
    picture('return')
    assert not read('live_missed'),read('live_missed')
    assert not read('music_underruns',2),('Opening music starvation',read('music_underruns',2))
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Opening stack guard',untouched)
    result=dict(passed=True,pictures=pictures,pixels_verified=len(pictures)*23040,wake=True,shield=True,dialogue_page_transitions=len(page_changes),dialogue_scanout_continuous=True,door_block=True,exit_and_return=True,stack_guard_untouched_bytes=untouched)
    (out/'opening-results.json').write_text(json.dumps(result,indent=2))
    press(4);api.frames(120);assert read('screen')==1
    if 'combat_prepare_begin' in s:
        press(12);api.frames(120);assert read('screen')==3
    return result
