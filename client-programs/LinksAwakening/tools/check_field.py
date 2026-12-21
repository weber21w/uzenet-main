"""Eastward walking route, bush-hidden seashell, ambient actors and slot state."""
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
    press(4,wait=120);press(256,wait=120)
    write('actors',[72,95]);press(32,wait=120)
    slot=read('selection');bit=1<<slot;write('swords',[0])
    shells_before=bytearray(api.memory('SRAM',s['seashells'],3));shells_after=shells_before.copy();shells_after[slot]+=1
    steps=route(goal=(0xa3,19,48));groups=[]
    for step in steps:
        if groups and step['frames']==1 and groups[-1]['frames']<100 and groups[-1]['mask']==step['mask'] and groups[-1]['start'][0]==groups[-1]['end'][0] and groups[-1]['walking']:
            groups[-1]['end']=step['end'];groups[-1]['frames']+=1
        else:groups.append(dict(step,walking=step['frames']==1))
    for g in groups:
        press(g['mask'],g['frames'],120 if g['start'][0]!=g['end'][0] else 4)
        assert (read('world_room'),*api.memory('SRAM',s['actors'],2))==tuple(g['end']),g
    assert read('entity_count')==4
    assert api.memory('SRAM',s['actors']+6,6)==bytes([80,48,0,2,61,0])
    before=api.memory('SRAM',s['actors']+12,18);api.frames(64)
    assert api.memory('SRAM',s['actors']+12,18)!=before,'Butterflies did not move'
    assert api.memory('SRAM',s['actors']+3,1)==b'\6','Ambient actors hurt Link'
    press(128);press(256);assert api.memory('SRAM',s['physics']+32,1)!=b'\0'
    write('swords',[bit])
    for i in range(4):
        press(256);api.frames(16)
        assert api.memory('SRAM',s['physics']+32+i,1)==b'\0'
        if i<3:press(128,16)
    assert api.memory('SRAM',s['actors']+11,1)==b'\1','Shell did not emerge'
    assert api.memory('SRAM',s['seashells']+slot,1)==bytes([shells_before[slot]])
    # CUzeBox pauses at a frame boundary: choose a phase with two unchanged
    # frames so the completed picture and live actor state describe the same
    # positions and wing pose (movement every 4, wing flip every 8 frames).
    for _ in range(10):
        if read('opening_tick',2)&7==2:break
        api.frames(1)
    assert read('opening_tick',2)&7==2,'Gameplay did not advance to the capture phase'
    # Reconstruct the live room independently from backing tiles and actors.
    raw=(out/'RA3.DAT').read_bytes();bg=api.memory('SPIRAM',0,10240)
    pal=api.memory('SRAM',s['live_palette'],128);attrs=api.memory('SRAM',s['attributes'],320)
    expected=[]
    for y in range(128):
        for x in range(160):
            c=y//8*20+x//8;b=bg[c*32+y%8*4+x%8//2];v=b&15 if x&1 else b>>4
            expected.append(pal[attrs[c]*16+v])
    def draw(x,y,g):
        at=18707+(g-48)*128 if g>=48 else 12408+g*128
        for yy in range(16):
            for xx in range(16):
                b=raw[at+yy*8+xx//2];c=b&15 if xx&1 else b>>4
                if c:expected[(y+yy)*160+x+xx]=pal[attrs[(y+yy)//8*20+(x+xx)//8]*16+c]
    tick=read('opening_tick',2)
    for i in range(4):
        x,y,d,hp,t,f=api.memory('SRAM',s['actors']+(i+1)*6,6)
        if hp and (t!=61 or f):draw(x,y,50 if t==61 else 48+((tick+i*8)>>3&1))
    x,y=api.memory('SRAM',s['actors'],2);draw(x,y,read('opening_graphic'))
    path=out/'field-shell.bmp';api.screenshot(path);im=Image.open(path).convert('RGB')
    actual=[im.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(128) for x in range(160)]
    view=Image.new('RGB',(160,128));view.putdata(actual);view.resize((480,384),Image.Resampling.NEAREST).save(out/'field-shell.png')
    desired=list(map(rgb_dac,expected))
    if actual!=desired:
        view.putdata(desired);view.resize((480,384),Image.Resampling.NEAREST).save(out/'field-shell-expected.png')
    assert actual==desired,dict(error='Field sprite/ground pixels differ',pixels=sum(a!=b for a,b in zip(actual,desired)),tick=tick,attack=read('attack'),busy=read('live_busy'),missed=read('live_missed'),actors=list(api.memory('SRAM',s['actors'],30)))
    # Bush collision can leave Link at different positions along the cleared
    # row. Walk far enough to enter the pickup radius, then verify the exact
    # threshold where dialogue stopped him (strictly less than ten pixels).
    pickup_start=list(api.memory('SRAM',s['actors'],12))
    press(128,16);assert read('dialogue')==11,dict(error='Shell pickup did not open dialogue',start=pickup_start,actors=list(api.memory('SRAM',s['actors'],12)),dialogue=read('dialogue'),attack=read('attack'),tick=read('opening_tick',2))
    assert api.memory('SRAM',s['actors'],2)==bytes([71,48]),'Pickup range changed'
    assert api.memory('SRAM',s['seashells']+slot,1)==bytes([shells_after[slot]]) and read('field_shells')&bit
    for _ in range(30):
        if not read('dialogue'):break
        press(256)
    assert not read('dialogue')
    api.frames(10)
    # Return to the house screen and re-enter: the collected shell stays gone.
    write('actors',[0,96,2,6,0,0]);press(64,3,160);assert read('world_room')==0xa2
    write('actors',[144,96,3,6,0,0]);press(128,3,160);assert read('world_room')==0xa3
    assert api.memory('SRAM',s['actors']+9,1)==b'\0'
    assert api.memory('SRAM',s['seashells'],3)==shells_after
    # A different file sees its own uncollected shell.
    other=(slot+1)%3;write('selection',[other])
    write('actors',[0,96,2,6,0,0]);press(64,3,160)
    write('actors',[144,96,3,6,0,0]);press(128,3,160)
    assert api.memory('SRAM',s['actors']+9,1)==b'\2'
    write('selection',[slot]);write('swords',[bit])
    assert not read('live_missed'),read('live_missed')
    result=dict(passed=True,route_frames=sum(g['frames'] for g in groups),original_entities=4,butterflies_harmless=True,hidden_until_cut=True,pixels_verified=20480,pickup_dialogue=True,collected_once=True,independent_slots=True)
    (out/'field-results.json').write_text(json.dumps(result,indent=2))
    return result
