"""Exercise the public title/name/menu path before the combat regression."""
import json
from PIL import Image
from test_scanout import symbols
from export_ladx import rgb_dac
from original_menu import name_input

def check(api,out):
    s=symbols('combat');pictures=[];original_checks=[]
    def read(n,count=1):return api.memory('SRAM',s[n],count)
    def file_cursor(slot):return [((5+slot*3+y)*20+2+x,58+y*2+x) for y in range(3) for x in range(2)]
    def press(mask):
        audio_before=int.from_bytes(read('music_vsyncs',2),'little')
        video_before=int.from_bytes(read('vsync_counter',2),'little')
        expected=None
        if read('screen')==b'\2' and not mask&(4|8):
            slot=read('selection')[0]
            expected=name_input(read('name_cursor')[0],read('name_length')[0],read('names',15)[slot*5:slot*5+5],mask)
        api.command(f'SET_INPUT 0 {mask} 2');api.frames(90)
        for _ in range(60):
            if read('live_enabled')==b'\1':break
            assert read('live_error')==b'\0',list(read('live_error'))
            api.frames(10)
        assert read('live_enabled')==b'\1','Menu/scene load timed out'
        api.frames(2) # Release the old key before issuing the next input.
        audio_delta=(int.from_bytes(read('music_vsyncs',2),'little')-audio_before)&65535
        video_delta=(int.from_bytes(read('vsync_counter',2),'little')-video_before)&65535
        assert audio_delta>=video_delta-2,('Audio stalled during GUI load',audio_delta,video_delta)
        assert read('live_error')==b'\0',list(read('live_error'))
        if expected is not None:
            actual=(read('name_cursor')[0],read('name_length')[0],read('names',15)[slot*5:slot*5+5])
            assert actual==expected,('Original ROM name-input mismatch',mask,actual,expected)
            original_checks.append(mask)
    def picture(label,asset,patches=()):
        if asset=='TITLE':
            mode=read('title_mode')[0];row=2 if mode==3 else int(mode!=0)
            patches=list(patches)+[(285+row*20,54),(315,55 if mode==1 else 56 if mode==2 else 52)]
        if asset=='NAME':
            while read('menu_frame')[0]&15 in (0,1,14,15):api.frames(1)
            patches=list(patches)+[(70+read('name_length')[0],53 if read('name_blink')[0] else 52)]
        raw=(out/f'{asset}.DAT').read_bytes();tiles=bytearray(raw[:11520]);attrs=bytearray(raw[11520:11880]);pal=raw[11880:];font=(out/'FONT.DAT').read_bytes()
        for cell,glyph in patches:
            tiles[cell*32:(cell+1)*32]=font[glyph*32:(glyph+1)*32];attrs[cell]=7
        path=out/f'intro-{label}.bmp';api.screenshot(path);source=Image.open(path).convert('RGB');im=Image.new('RGB',(160,144));errors=0
        for y in range(144):
            for x in range(160):
                cell=y//8*20+x//8;b=tiles[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                expected=rgb_dac(pal[attrs[cell]*16+c]);actual=source.getpixel((8+int((x+.5)*624/160),41+y))
                im.putpixel((x,y),actual);errors+=actual!=expected
        im.resize((480,432),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
        assert not errors,(label,errors)
        pictures.append(dict(name=label,pixels=23040))
    # Startup loads fonts, dialogue, SFX and title/music from SD. Wait for its
    # explicit ready flag instead of assuming a fixed asset-size load time.
    for _ in range(60):
        assert read('live_error')==b'\0',list(read('live_error'))
        if read('live_enabled')==b'\1':break
        api.frames(10)
    assert read('live_enabled')==b'\1','Title load timed out'
    api.frames(2)
    assert read('screen')==b'\0';picture('title','TITLE')
    guard_start=s['__bss_end'];guard_end=min(4096,api.command('READ_REGS')['sp']-48)
    assert guard_end-guard_start>=64
    for a in range(guard_start,guard_end,64):
        api.command(f'WRITE_MEM SRAM {a} '+' '.join(['165']*min(64,guard_end-a)))
    press(32);assert read('title_mode')==b'\1';picture('title-cable','TITLE')
    press(128);assert read('title_mode')==b'\2';picture('title-cable-two','TITLE')
    press(32);assert read('title_mode')==b'\3';picture('title-network','TITLE')
    assert read('link_role')==b'\0' # Highlighting a mode must not start a transport.
    press(32);assert read('title_mode')==b'\0'
    press(256);assert read('screen')==b'\1' # A also confirms the visible choice.
    press(1);assert read('screen')==b'\0'
    press(8);assert read('screen')==b'\1';picture('files','FILES',file_cursor(0))
    # Select slot two, enter uppercase A and lowercase a, then exercise backspace.
    press(32);assert read('selection')==b'\1'
    press(256);assert read('screen')==b'\2'
    picture('name','NAME',[(50+i,52) for i in range(5)]+[(142,53),(49,56)])
    press(256);assert read('name_length')==b'\1'
    press(64);assert read('name_cursor')==bytes([63]) # wraps through the blank positions
    press(256);press(1);assert read('name_length')==b'\1'
    press(128);press(128);press(256) # B overwrites the second character.
    press(1);assert read('names',15)[5:10]==bytes([0,1,52,52,52]) # B moves, doesn't erase.
    press(256)
    for _ in range(4):press(128);press(256)
    assert read('name_length')==b'\4' and read('names',15)[5:10]==bytes([0,1,2,3,5])
    start=tuple(int.from_bytes(read(n,4),'little') for n in ('GbStreamLoops','GbStreamFrameIndex'))
    press(8);assert read('screen')==b'\1' and read('created')==b'\2'
    assert tuple(int.from_bytes(read(n,4),'little') for n in ('GbStreamLoops','GbStreamFrameIndex'))>start
    picture('named-files','FILES',file_cursor(1)+[(185+i,c) for i,c in enumerate([0,1,2,3,5])])
    press(256);assert read('screen')==b'\4'
    # An empty slot can cancel back to the menu; B returns to title.
    press(4);press(32);press(256);assert read('screen')==b'\2'
    api.command('SET_INPUT 0 128 32');api.frames(36);assert read('name_cursor')==bytes([4])
    press(16);assert read('name_cursor')==bytes([52]) # same column, wraps vertically
    press(4);assert read('screen')==b'\1';press(1);assert read('screen')==b'\0'
    press(8);press(16);press(256);assert read('screen')==b'\4'
    assert read('live_missed')==b'\0',list(read('live_missed'))
    assert read('music_underruns',2)==b'\0\0',('Music starvation during menus/loading',list(read('music_underruns',2)))
    guard=api.memory('SRAM',guard_start,guard_end-guard_start)
    untouched=next((i for i,v in enumerate(guard) if v!=165),len(guard))
    assert untouched>=64,('Menu/loading stack guard',untouched)
    result=dict(passed=True,pictures=pictures,pixels_verified=sum(p['pixels'] for p in pictures),session_slots=True,stack_guard_untouched_bytes=untouched,original_rom_input_checks=len(original_checks),music_vsync_continuity=True,music_underruns=0)
    (out/'intro-results.json').write_text(json.dumps(result,indent=2));return result

