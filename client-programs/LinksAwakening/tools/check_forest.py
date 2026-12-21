"""Exercise the northern route, cut backing tiles, sign and forest owl in AVR."""
import json
from PIL import Image
from test_scanout import symbols
from coast_route import route
from export_ladx import rgb_dac

def check(api,out):
    s=symbols('combat')
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def press(mask,n=2,wait=4):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        assert not read('live_error'),read('live_error')
    def close_dialog():
        for _ in range(100):
            if not read('dialogue'):api.frames(120);return
            press(256)
        raise AssertionError('Dialogue stuck')
    press(4,wait=120);press(256,wait=120)
    write('actors',[72,95]);press(32,wait=120)
    assert read('world_room')==0xa2
    bit=1<<read('selection');write('swords',[bit])
    steps=route(goal=(0x90,96,40));groups=[]
    for step in steps:
        if groups and step['frames']==1 and groups[-1]['frames']<100 and groups[-1]['mask']==step['mask'] and groups[-1]['start'][0]==groups[-1]['end'][0] and groups[-1]['walking']:
            groups[-1]['end']=step['end'];groups[-1]['frames']+=1
        else:groups.append(dict(step,walking=step['frames']==1))
    for g in groups:
        for i in range(read('entity_count')):write('actors',[0],(i+1)*6+3)
        press(g['mask'],g['frames'],120 if g['start'][0]!=g['end'][0] else 4)
        assert (read('world_room'),*api.memory('SRAM',s['actors'],2))==tuple(g['end']),g
    # Without a sword the entrance bush remains solid.
    write('swords',[0]);press(16,8);press(256)
    assert api.memory('SRAM',s['actors']+1,1)==bytes([40])
    assert api.memory('SRAM',s['physics']+26,1)!=b'\0'
    write('swords',[bit]);press(256);api.frames(16)
    assert api.memory('SRAM',s['physics']+26,1)==b'\0'
    raw=(out/'R90.DAT').read_bytes();at=18565
    assert not api.memory('SPIRAM',at+26//8,1)[0]&(1<<(26%8))
    def cut_picture():
        write('actors',[80,64,1,6,0,0]);api.frames(3)
        path=out/'forest-cut.bmp';api.screenshot(path);im=Image.open(path).convert('RGB')
        palette=api.memory('SRAM',s['live_palette'],128)
        for i in range(4):
            p=at+10+i*33;cell=2*40+6*2+(i//2)*20+i%2
            assert api.memory('SPIRAM',cell*32,32)==raw[p+1:p+33]
            for y in range(8):
                for x in range(8):
                    b=raw[p+1+y*4+x//2];c=(b&15) if x&1 else b>>4
                    expected=rgb_dac(palette[raw[p]*16+c])
                    xx=cell%20*8+x;yy=cell//20*8+y
                    assert im.getpixel((8+int((xx+.5)*624/160),41+yy))==expected,(xx,yy)
        view=Image.new('RGB',(160,144));view.putdata([im.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(144) for x in range(160)])
        view.resize((480,432),Image.Resampling.NEAREST).save(out/'forest-cut.png')
    cut_picture()
    # Read the sign, then ensure closing its overlay preserves the changed BG.
    sign=next(item for item in json.loads((out/'objects.json').read_text())['readables']
              if item['room']==0x90)
    cell=sign['cell']
    write('actors',[cell%10*16,(cell//10+1)*16,1,6,0,0]);press(256)
    assert read('dialogue')==254
    close_dialog();cut_picture()
    # Walk through the newly opened gap into the forest entrance.
    write('actors',[96,40,1,6,0,0]);press(16,41,120)
    for _ in range(40):
        if read('dialogue')==9:break
        api.frames(10)
    assert read('world_room')==0x80 and read('dialogue')==9,dict(room=read('world_room'),dialogue=read('dialogue'),actor=list(api.memory('SRAM',s['actors'],6)),enabled=read('live_enabled'),phase=read('opening_phase'),music=read('opening_music'))
    api.screenshot(out/'forest-owl.bmp');close_dialog()
    assert read('forest_seen')&bit and read('opening_music')==(out/'R80.DAT').read_bytes()[12407]
    # Re-entry reloads ordinary vegetation, but does not repeat the owl event.
    write('actors',[96,111,0,6,0,0]);press(32,wait=120)
    assert read('world_room')==0x90
    assert api.memory('SRAM',s['physics']+26,1)!=b'\0'
    write('actors',[96,1,1,6,0,0]);press(16,wait=120)
    assert read('world_room')==0x80 and not read('dialogue'),{n:read(n) for n in ('world_room','dialogue','scroll_state','scroll_step','live_missed','live_error','forest_seen','selection')}
    assert not read('live_missed'),read('live_missed')
    from check_scroll import check as check_scroll
    expansion=check_scroll(api,out)
    result=dict(passed=True,route_frames=sum(g['frames'] for g in groups),cut_collision=True,cut_pixels_verified=512,dialogue_preserves_cuts=True,sign=True,forest_owl_once=True,forest_music=True,vegetation_reloads=True)
    result['expansion']=expansion
    (out/'forest-results.json').write_text(json.dumps(result,indent=2))
    return result
