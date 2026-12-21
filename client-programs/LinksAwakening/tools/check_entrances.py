"""Verify native entrance/return warps, interior pixels and collision."""
import json
from collections import deque
from PIL import Image
from coast_route import route
from test_scanout import symbols
from export_ladx import rgb_dac
from pack_sprites import BASE

def check(api,out):
    s=symbols('combat');entries=json.loads((out/'entrances.json').read_text());verified=[]
    seeded_approaches=[]
    def read(n,k=1):return int.from_bytes(api.memory('SRAM',s[n],k),'little')
    def write(n,v,offset=0):api.command(f'WRITE_MEM SRAM {s[n]+offset} '+' '.join(map(str,v)))
    def settle():
        for _ in range(60):
            assert not read('live_error'),read('live_error')
            if read('live_enabled'):api.frames(3);return
            api.frames(10)
        raise AssertionError('Room loading timed out')
    def press(mask,n=2,wait=4):
        api.command(f'SET_INPUT 0 {mask} {n}');api.frames(n+wait)
        if wait>=120:settle()
        assert not read('live_error'),read('live_error')
    def walk(steps):
        groups=[]
        for st in steps:
            if groups and st['frames']==1 and groups[-1]['frames']<100 and groups[-1]['mask']==st['mask'] and groups[-1]['start'][0]==groups[-1]['end'][0] and groups[-1]['walking']:
                groups[-1]['end']=st['end'];groups[-1]['frames']+=1
            else:groups.append(dict(st,walking=st['frames']==1))
        for g in groups:
            # Isolate the warp's health handling from enemies along the route.
            write('invincible',[255])
            press(g['mask'],g['frames'],150 if g['start'][0]!=g['end'][0] else 4)
            assert (read('world_room'),*api.memory('SRAM',s['actors'],2))==tuple(g['end']),(g,read('interior'))
    def inside_path(goal):
        ph=api.memory('SRAM',s['physics'],80);start=tuple(api.memory('SRAM',s['actors'],2))
        q=deque([start]);prev={start:None}
        while q:
            p=q.popleft()
            if p==goal:break
            for mask,dx,dy in ((16,0,-1),(32,0,1),(64,-1,0),(128,1,0)):
                x,y=p[0]+dx,p[1]+dy
                if not (0<=x<=144 and 0<=y<=112):continue
                if any(ph[yy//16*10+xx//16] not in (0,2,3,5,6,8,9,10,124,125) for xx in (x+3,x+12) for yy in (y+8,y+15)):continue
                if (x,y) not in prev:prev[x,y]=(p,mask);q.append((x,y))
        assert goal in prev,('Indoor collision traps Link',read('interior'),start,goal)
        p=goal;keys=[]
        while prev[p]:p,mask=prev[p];keys.append(mask)
        keys.reverse();groups=[]
        for k in keys:
            if groups and groups[-1][0]==k:groups[-1][1]+=1
            else:groups.append([k,1])
        for k,n in groups:press(k,n)
        assert tuple(api.memory('SRAM',s['actors'],2))==goal
    def picture(e):
        raw=(out/f'I{e["id"]:02X}.DAT').read_bytes();pal=api.memory('SRAM',s['live_palette'],128)
        tiles=bytearray(raw[:11520]);attrs=bytearray(raw[11520:11880])
        if e['id']==8:
            # The Witch replaces eight backing tiles with an animated pose.
            pose=read('blocks_used')-1
            assert 0<=pose<4
            for q in range(8):
                cell=128+q//2*20+q%2
                at=12408+pose*264+q*33
                attrs[cell]=raw[at]
                tiles[cell*32:(cell+1)*32]=raw[at+1:at+33]
        expected=[]
        for y in range(128):
            for x in range(160):
                cell=y//8*20+x//8;b=tiles[cell*32+y%8*4+x%8//2];c=b&15 if x&1 else b>>4
                expected.append(pal[attrs[cell]*16+c])
        ax,ay=api.memory('SRAM',s['actors'],2);g=read('opening_graphic')
        atlas=(out/'SPRITES.DAT').read_bytes();at=int.from_bytes(atlas[g*150+148:g*150+150],'little')-BASE;art=atlas[at:at+128]
        for y in range(16):
            for x in range(16):
                b=art[y*8+x//2];c=b&15 if x&1 else b>>4
                if c:expected[(ay+y)*160+ax+x]=pal[attrs[(ay+y)//8*20+(ax+x)//8]*16+c]
        path=out/f'entrance-{e["id"]:02X}.bmp';api.screenshot(path);im=Image.open(path).convert('RGB')
        actual=[im.getpixel((8+int((x+.5)*624/160),41+y)) for y in range(128) for x in range(160)]
        assert actual==list(map(rgb_dac,expected)),('Interior pixels',e['id'])
        view=Image.new('RGB',(160,128));view.putdata(actual);view.resize((480,384),Image.Resampling.NEAREST).save(path.with_suffix('.png'))
    press(4,wait=150);press(256,wait=150)
    write('actors',[72,95]);press(32,wait=150)
    bit=1<<read('selection');write('swords',[bit]);write('actors',[80,66,0,5,0,0])
    for e in entries:
        if e['id']==7:continue # Enemy/push-block cave has its own gameplay check.
        r,x,y,kind,*_=e['entry']
        start=(read('world_room'),*api.memory('SRAM',s['actors'],2))
        if e['id']==8:
            # This approach is disconnected from the village walking route.
            # Load the actual room through its walkable left edge first.
            write('world_room',[r-1]);write('actors',[144,80,3,5,0,0])
            press(128,2,180)
            assert read('world_room')==r
            write('actors',[x,y+4])
            seeded_approaches.append(r)
        else:
            walk(route(start,(r,x,y-64 if kind==2 else y+4)))
        write('invincible',[255])
        if kind==2:
            press(32,1);press(256);api.frames(16)
            write('actors',[5],3);press(32,20,180)
        else:
            write('actors',[5],3);press(16,4,180)
        settle();assert read('interior')==e['id'],(e,read('interior'),list(api.memory('SRAM',s['actors'],6)))
        assert api.memory('SRAM',s['actors']+3,1)==b'\5',e['id']
        assert read('opening_music')==(out/f'I{e["id"]:02X}.DAT').read_bytes()[12407]
        write('invincible',[0]);inside_path((72,92))
        if e['id']==8:write('opening_tick',[0,0])
        api.frames(4);picture(e)
        if e['phones']:
            px,py=e['phones'][0];inside_path((px,py+17));press(256)
            assert read('dialogue')==(13 if e['id']==5 else 12)
            for _ in range(50):
                if not read('dialogue'):break
                press(256)
            assert not read('dialogue');api.frames(10)
        write('actors',[5],3)
        if e['entry'][10]:
            inside_path((e['entry'][8],e['entry'][9]));press(16,3,180)
        else:
            inside_path((72,95));press(32,1,180)
        assert not read('interior') and read('world_room')==r
        assert tuple(api.memory('SRAM',s['actors'],2))==tuple(e['entry'][6:8])
        assert api.memory('SRAM',s['actors']+3,1)==b'\5',e['id']
        assert read('swords')&bit and read('shields')&bit
        verified.append(e['target'])
    assert not read('live_missed'),read('live_missed')
    result=dict(passed=True,interiors=verified,pixels_verified=len(verified)*20480,return_warps=True,health_and_items_preserved=True,indoor_collision=True,telephones=2,seeded_approaches=seeded_approaches)
    (out/'entrance-results.json').write_text(json.dumps(result,indent=2))
    return result
