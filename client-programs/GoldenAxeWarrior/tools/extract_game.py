"""Extract native outdoor rooms, two village interiors, and original sprite poses.

The Z80/VDP probe is an offline build tool, not part of the native game.
"""
import hashlib
import re
from build import ROOT, BUILD
from rom_machine import SmsProbe
from trace_audio import ROM_SHA256

ROOMS = ['west-enemies', 'west-field', 'west-out', 'field', 'bridge', 'north-field', 'village-upper', 'village-lower', 'west-road', 'east-bridge','west-north','north-woods','north-east','north-west-road','west-lanes','graveyard','graveyard-east','east-river','river-grove','sea-coast','western-clearing','southern-glade','western-junction','river-bend','ocean-shore','statue-forest','forest-clearing','eastern-forest','temple-approach','snake-grove','southern-field','eastern-shore','rocky-pass','northern-grove','southern-meadow','mountain-foot','southern-road','north-house','southern-crossroads','southern-lowlands','southern-copse','eastern-road']
ROOM_IDS = [146,147,148,149,131,115,0,2,145,132,114,99,116,113,112,96,97,133,134,135,144,160,128,161,176,81,82,83,98,100,164,177,117,101,180,85,181,1,182,197,198,183]

def run(p, buttons, frames):
    for _ in range(frames): p.frame(buttons)

def bootstrap():
    rom=(ROOT/'assets/Golden Axe Warrior (1991)(Sega).bin').read_bytes()
    assert hashlib.sha256(rom).hexdigest()==ROM_SHA256
    stamp=BUILD/'probe'/'game-cache-version.txt'
    if stamp.exists() and stamp.read_text()=='3' and all((BUILD/'probe'/f'{n}.cpu').exists() for n in ROOMS[:4]): return
    p=SmsProbe(rom)
    for f in range(900): p.frame(16 if 600<=f<604 or 800<=f<804 else 0)
    run(p,16,4);run(p,0,116)
    for _ in range(9): run(p,32,3);run(p,0,9)
    run(p,0,240)
    for f in range(600): p.frame(32 if f%120<4 else 0)
    assert p.mem[0xc0b9]==149 and p.mem[0xc01d]==12
    p.save('field')
    for name,route in [('west-out',[(4,60),(1,20),(4,90),(0,50)]),
                       ('west-field',[(2,20),(4,150),(0,35)]),
                       ('west-enemies',[(4,80),(1,20),(4,110),(0,60)])]:
        for buttons,frames in route: run(p,buttons,frames)
        p.save(name)
    stamp.write_text('3')

def expand():
    if all((BUILD/'probe'/f'{n}.cpu').exists() for n in ROOMS[4:6]):return
    p=SmsProbe.load('west-field')
    # Place the offline probe at an open northern gate, then let the original
    # game perform both transitions and load its own maps/actors.
    for a,v in [(0xc313,64),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
    for name,target,held,total in [('bridge',131,35,120),('north-field',115,180,250)]:
        for f in range(total):
            p.write(0xc305,255);p.frame(1 if f<held else 0)
        assert p.mem[0xc0b9]==target
        p.save(name)

def interiors():
    for name,x,y,target in [('village-upper',136,80,0),('village-lower',80,112,2)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load('west-out')
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(220):p.frame(1 if f<30 else 0)
        assert p.mem[0xc0b9]==target
        p.save(name)

def outer_routes():
    for source,name,button,target,x,y in [
        ('west-enemies','west-road',4,145,24,24),
        ('bridge','east-bridge',8,132,240,24)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load(source)
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(100):p.write(0xc305,255);p.frame(button if f<35 else 0)
        assert p.mem[0xc0b9]==target,(name,p.mem[0xc0b9])
        p.save(name)
    if not (BUILD/'probe/west-north.cpu').exists():
        p=SmsProbe.load('north-field')
        for a,v in [(0xc313,24),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(4 if f<40 else 0)
        assert p.mem[0xc0b9]==114
        p.save('west-north')
    if not (BUILD/'probe/north-woods.cpu').exists():
        p=SmsProbe.load('north-field')
        for a,v in [(0xc313,112),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(1 if f<40 else 0)
        assert p.mem[0xc0b9]==99
        p.save('north-woods')
    for source,name,button,target,x in [('north-field','north-east',8,116,240),('west-north','north-west-road',4,113,24)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load(source)
        for a,v in [(0xc313,x),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(button if f<40 else 0)
        assert p.mem[0xc0b9]==target
        p.save(name)

    for source,name,button,target,x,y in [
        ('north-west-road','west-lanes',4,112,24,64),
        ('west-lanes','graveyard',1,96,224,24)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load(source)
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(button if f<40 else 0)
        assert p.mem[0xc0b9]==target,(name,p.mem[0xc0b9])
        p.save(name)

    if not (BUILD/'probe/graveyard-east.cpu').exists():
        p=SmsProbe.load('graveyard')
        for a,v in [(0xc313,240),(0xc311,96),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(160):
            p.write(0xc305,255);p.frame(8 if f<40 else 0)
            if p.mem[0xc0b9]==97 and p.mem[0xc01d]==12 and p.mem[0xc600]==43 and p.mem[0xc618]==14:
                assert bytes(p.mem[0xdc00:0xdca0]).count(102)==0
                p.save('graveyard-east');break
        else:raise AssertionError('No unmodified eastern-graveyard map captured')

    if not (BUILD/'probe/east-river.cpu').exists():
        p=SmsProbe.load('east-bridge')
        for a,v in [(0xc313,240),(0xc311,104),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(8 if f<40 else 0)
        assert p.mem[0xc0b9]==133;p.save('east-river')
    if not (BUILD/'probe/river-grove.cpu').exists():
        p=SmsProbe.load('east-river')
        for a,v in [(0xc313,240),(0xc311,104),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(8 if f<40 else 0)
        assert p.mem[0xc0b9]==134 and p.mem[0xc01d]==12
        assert list(p.mem[0xc600:0xc6f0:48])==[32,32,32,46,0]
        p.save('river-grove')
    if not (BUILD/'probe/sea-coast.cpu').exists():
        p=SmsProbe.load('river-grove')
        for a,v in [(0xc313,240),(0xc311,104),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(8 if f<40 else 0)
        assert p.mem[0xc0b9]==135 and list(p.mem[0xc600:0xc6f0:48])==[38,46,46,51,38]
        p.save('sea-coast')
    if not (BUILD/'probe/western-clearing.cpu').exists():
        p=SmsProbe.load('west-road')
        for a,v in [(0xc313,24),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(4 if f<40 else 0)
        assert p.mem[0xc0b9]==144 and list(p.mem[0xc600:0xc6f0:48])==[33,33,33,33,39]
        p.save('western-clearing')
    if not (BUILD/'probe/southern-glade.cpu').exists():
        p=SmsProbe.load('western-clearing')
        for a,v in [(0xc313,112),(0xc311,152),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(2 if f<40 else 0)
        assert p.mem[0xc0b9]==160 and list(p.mem[0xc600:0xc6f0:48])==[39,39,39,39,0]
        p.save('southern-glade')
    if not (BUILD/'probe/western-junction.cpu').exists():
        p=SmsProbe.load('west-lanes')
        for a,v in [(0xc313,48),(0xc311,152),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(2 if f<40 else 0)
        assert p.mem[0xc0b9]==128 and list(p.mem[0xc600:0xc6f0:48])==[33,33,33,33,36]
        p.save('western-junction')
    for name,button,target,x,y,kinds in [
        ('river-bend',8,161,240,24,[39,39,32,32,32]),
        ('ocean-shore',2,176,32,152,[51,39,39,0,0])]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load('southern-glade')
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(140):p.write(0xc305,255);p.frame(button if f<40 else 0)
        assert p.mem[0xc0b9]==target and list(p.mem[0xc600:0xc6f0:48])==kinds
        p.save(name)

    if not (BUILD/'probe/statue-forest.cpu').exists():
        p=SmsProbe.load('graveyard-east')
        for a,v in [(0xc313,40),(0xc311,24),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(180):
            p.write(0xc305,255);p.frame(1 if f<40 else 0)
            if p.mem[0xc0b9]==81 and p.mem[0xc01d]==12 and p.mem[0xc600]==45:
                assert 102 not in p.mem[0xdc00:0xdca0]
                p.save('statue-forest');break
        else:raise AssertionError('Statue forest entry failed')

    for source,name,target,button,x,y,first in [
        ('statue-forest','forest-clearing',82,8,240,56,43),
        ('forest-clearing','eastern-forest',83,8,240,56,58),
        ('eastern-forest','temple-approach',98,4,24,64,45)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load(source)
        if name=='temple-approach':
            for at,value in [(0xc313,152),(0xc311,152),(0xc312,0),(0xc310,0),(0xc304,0),
                             (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(at,value)
            for field in range(140):p.write(0xc305,255);p.frame(2 if field<40 else 0)
            assert p.mem[0xc0b9]==99
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for f in range(180):
            p.write(0xc305,255);p.frame(button if f<40 else 0)
            if p.mem[0xc0b9]==target and p.mem[0xc01d]==12 and p.mem[0xc600]==first:
                assert 102 not in p.mem[0xdc00:0xdca0]
                p.save(name);break
        else:raise AssertionError(('Forest route failed',name,p.mem[0xc0b9]))

    for source,name,target,button,x,y,first in [
        ('north-woods','snake-grove',100,8,240,56,41),
        ('west-out','southern-field',164,2,112,152,38),
        ('ocean-shore','eastern-shore',177,8,240,40,38),
        ('east-river','rocky-pass',117,1,80,24,33),
        ('rocky-pass','northern-grove',101,1,112,24,44),
        ('southern-field','southern-meadow',180,2,112,152,38),
        ('northern-grove','mountain-foot',85,1,112,24,0),
        ('southern-meadow','southern-road',181,8,240,56,38),
        ('southern-road','southern-crossroads',182,8,240,56,32),
        ('southern-road','southern-lowlands',197,2,112,152,38),
        ('southern-crossroads','southern-copse',198,2,112,152,32),
        ('southern-crossroads','eastern-road',183,8,240,56,32)]:
        if (BUILD/'probe'/f'{name}.cpu').exists():continue
        p=SmsProbe.load(source)
        for a,v in [(0xc313,x),(0xc311,y),(0xc312,0),(0xc310,0),(0xc304,0),
                    (0xc314,0),(0xc315,0),(0xc316,0),(0xc317,0)]:p.write(a,v)
        for field in range(180):
            p.write(0xc305,255);p.frame(button if field<40 else 0)
            if p.mem[0xc0b9]==target and p.mem[0xc01d]==12 and p.mem[0xc600]==first:
                assert p.mem[0xc040]==0
                p.save(name);break
        else:raise AssertionError(('Outer extension failed',name,p.mem[0xc0b9]))

    if not (BUILD/'probe/north-house.cpu').exists():
        # Follow the actual on-foot route; do not force an unreachable portal.
        p=SmsProbe.load('mountain-foot')
        for f in range(220):p.frame(1 if f<60 else 0)
        assert p.mem[0xc0b9]==1 and p.mem[0xc040]==1 and p.mem[0xc01d]==12
        p.save('north-house')


def rgb332(v):
    return ((v&3)*7+1)//3 | ((((v>>2)&3)*7+1)//3)<<3 | (v>>4)<<6

def extract():
    from pack_text import pack
    dialogue=pack()
    bootstrap()
    expand()
    interiors()
    outer_routes()
    namespaces=[];backgrounds=[];maps=[];collision=[];enemy_collision=[];spawns=[];patterns=[];poses=[];source_poses=[];burn_cells=[];burn_tiles=[];statue_origins=[];hud_weapon=[];water_sites=[];water_site_offsets=[0];jump_sites=[];jump_offsets=[0];shot_collision=[];water_runs=[];water_offsets=[0]
    def intern(items,value):
        if value not in items: items.append(value)
        return items.index(value)
    def mirror(pixels,flags):
        return [pixels[(7-y if flags&2 else y)*8+(7-x if flags&1 else x)] for y in range(8) for x in range(8)]
    def pose(p,x,y,hero,height=16):
        cells=[];source_cells=[];base=(p.regs[5]&126)<<7
        for i in range(64):
            sy=p.vram[base+i]
            if sy==208: break
            sy=sy+1 if sy<240 else sy-255
            sx=p.vram[base+128+2*i]
            t=p.vram[base+129+2*i]
            if (hero and t>=240) or (not hero and x-8<=sx<x+8 and y-height<=sy<y and t<240):
                pixels=p.tile(t|((p.regs[6]&4)<<6))
                source_cells.append((sx-x,sy-y,pixels))
                variants=[mirror(pixels,flags) for flags in range(4)]
                flags=min(range(4),key=lambda f:variants[f])
                canonical=variants[flags]
                assert mirror(canonical,flags)==pixels
                assert -32<=sx-x<32
                # Signed six-bit X offset plus two mirror flags. No extra
                # pose bytes or compositor RAM are needed for flipped art.
                offset=((sx-x)&63)|(flags<<6)
                packed=bytes((canonical[j]<<4)|canonical[j+1] for j in range(0,64,2))
                cells.append((offset if offset<128 else offset-256,sy-y,intern(patterns,packed)))
        if not cells or len(cells)>6:return None
        index=intern(poses,tuple(cells))
        if index==len(source_poses):source_poses.append(source_cells)
        return index
    for room,name in enumerate(ROOMS):
        p=SmsProbe.load(name)
        assert p.mem[0xc0b9]==ROOM_IDS[room]
        namespaces.append(p.mem[0xc040])
        bg=[];base=(p.regs[2]&14)<<10
        for i in range(768):
            if i>=640:
                bg.append(intern(backgrounds,bytes(64)));continue
            entry=p.vram[base+2*i]|p.vram[base+2*i+1]<<8
            pixels=p.tile(entry&511,(entry>>11)&1,entry&512,entry&1024)
            bg.append(intern(backgrounds,bytes(rgb332(p.cram[c]) for c in pixels)))
        maps.append(bg)
        if room==3:
            # Resample the complete framed weapon from 32 to 24 lines,
            # retaining both borders and the original horizontal pixels.
            weapon=[]
            for ty in range(20,24):
                row=[]
                for tx in range(11,15):
                    at=base+2*(ty*32+tx);entry=p.vram[at]|p.vram[at+1]<<8
                    row.append(p.tile(entry&511,(entry>>11)&1,entry&512,entry&1024))
                for y in range(8):weapon.append([rgb332(p.cram[t[y*8+x]]) for t in row for x in range(8)])
            for ty in range(3):
                for tx in range(4):
                    hud_weapon.append(intern(backgrounds,bytes(weapon[((ty*8+y)*31+11)//23][tx*8+x] for y in range(8) for x in range(8))))
        if room in (16,25,26):
            cells=[i for i in range(160) if p.mem[0xdc00+i]==3]
            assert len(cells)==({16:68,25:45,26:105}[room]) and 102 not in p.mem[0xdc00:0xdca0]
            burn_cells.append(cells)
            for i in range(4):
                at=0xc900+102*8+2*i;entry=p.mem[at]|p.mem[at+1]<<8
                assert not entry&0xa000 # Ground marks do not change collision.
                pixels=p.tile(entry&511,(entry>>11)&1,entry&512,entry&1024)
                marked_tile=intern(backgrounds,bytes(rgb332(p.cram[c]) for c in pixels))
                if room==16:burn_tiles.append(marked_tile)
                else:assert marked_tile==burn_tiles[i]
        if 46 in p.mem[0xc600:0xc6f0:48]:
            allowed=bytes(p.mem[0x5871:0x5873])
            assert allowed==bytes([87,8])
            sites=[i for i in range(16,144) if 1<=(i&15)<=14 and p.mem[0xdc00+i] in allowed]
            assert sites
            water_sites.extend(sites)
        water_site_offsets.append(len(water_sites))
        if 51 in p.mem[0xc600:0xc6f0:48]:
            for cell in range(16,144):
                if not 1<=cell%16<=14 or p.mem[0xdc00+cell]!=8:continue
                x=(cell%16)*16+8;y=(cell//16)*16+16;mask=0
                for variant,(ox,oy) in enumerate([(-72,-24),(-72,8),(56,-24),(56,8)]):
                    tx=(x+ox)//8;ty=(y+oy)//8
                    if 0<=tx<32 and 0<=ty<20 and p.mem[0xd601+(ty*32+tx)*2]&0xc0==0xc0:mask|=1<<variant
                if mask:jump_sites.append((cell,mask))
        jump_offsets.append(len(jump_sites))
        collision.append([sum(bool(p.mem[0xd601+(i*8+b)*2]&0xa0)<<b for b in range(8)) for i in range(80)])
        shot_collision.append([sum(bool(p.mem[0xd601+(i*8+b)*2]&128)<<b for b in range(8)) for i in range(80)])
        for y in range(10):
            x=0
            while x<16:
                if p.mem[0xd601+(y*64+x*2)*2]&0xa0!=0x20:x+=1;continue
                start=x
                while x<16 and p.mem[0xd601+(y*64+x*2)*2]&0xa0==0x20:x+=1
                water_runs.append((y,start|((x-1)<<4)))
        water_offsets.append(len(water_runs))
        enemy_collision.append([sum(bool(p.mem[0xd601+(i*8+b)*2]&0xa0)<<b for b in range(8)) for i in range(80)])
        spawn=[(0,0,0)]*7
        slots=list(range(19,23)) if room==25 else list(range(18,20)) if room==28 else list(range(16,23))
        if room in (25,28):
            assert [p.mem[0xc600+i*48] for i in range(8)]==([45,45,0,43,43,43,43,0] if room==25 else [45,45,41,41,0,0,0,0])
            for field in range(64):
                if all(p.mem[0xc613+i*48] and p.mem[0xc611+i*48] for i in range(2)):break
                p.write(0xc305,255);p.frame(0)
            else:raise AssertionError(('Unplaced statue',name))
            origins=[(p.mem[0xc613+i*48],p.mem[0xc611+i*48]) for i in range(2)]
            assert origins==([(104,80),(168,96)] if room==25 else [(184,80),(88,80)])
            statue_origins.append(origins)
        for f in range(512):
            pending=False
            for index,i in enumerate(slots):
                at=0xc300+i*48;t=p.mem[at];x=p.mem[at+19];y=p.mem[at+17]
                assert t in (0,32,33,35,36,38,39,41,42,43,44,46,51,58),(name,t)
                if t and not spawn[index][2]:
                    if x and y:spawn[index]=(x,y,t)
                    else:pending=True
            if not pending:break
            p.write(0xc305,255);p.frame(0)
        assert not p.mem[0xc300+23*48],('Unmodelled eighth source actor',name)
        spawns.append(spawn)
        assert sum(t in (35,36) for x,y,t in spawn)<=1,'Only one flight steering state is resident'
        assert all(not p.mem[0xc300+i*48] or spawn[index][2] for index,i in enumerate(slots)),('unplaced source actor',name,spawn)
    hero=[]
    for direction,button in enumerate([1,2,4,8]):
        p=SmsProbe.load('field');found={}
        for f in range(48):
            # Keep the actor in open ground; preserve animation state.
            p.write(0xc313,136);p.write(0xc311,112)
            p.frame(button)
            idx=pose(p,p.mem[0xc313],p.mem[0xc311],True)
            if idx is not None:found.setdefault(p.mem[0xc30b]&3,idx)
        assert len(found)==4,(direction,found)
        hero.extend(found[i] for i in range(4))
    attacks=[]
    for direction,button in enumerate([1,2,4,8]):
        p=SmsProbe.load('field');run(p,button,5);run(p,0,5)
        frames=[]
        for f in range(24):
            p.frame(32 if f<2 else 0)
            idx=pose(p,p.mem[0xc313],p.mem[0xc311],True)
            frames.append(idx if idx is not None else hero[direction*4])
        attacks.append(frames)
    enemies=[]
    for kind,source in [(32,'west-enemies'),(38,'west-enemies'),(33,'north-field'),(39,'bridge'),(41,'north-woods'),(42,'north-woods'),(58,'north-west-road'),(43,'graveyard-east'),(44,'northern-grove')]:
        p=SmsProbe.load(source);frames=[]
        keep=next(i for i in range(16,21) if p.mem[0xc300+i*48]==kind)
        for other in range(16,32):
            if other!=keep:
                for offset in range(48):p.write(0xc300+other*48+offset,0)
        p.write(0xc313,40);p.write(0xc311,144)
        for f in range(100):
            for a in range(0xc780,0xc900):p.write(a,0)
            p.frame(0)
            for slot in range(16,21):
                at=0xc300+slot*48
                if p.mem[at]!=kind or p.mem[at+1]<4:continue
                if kind in (43,44,58) and p.mem[at+1]>=10:continue
                idx=pose(p,p.mem[at+19],p.mem[at+17],False,24 if kind in (32,33) else 16)
                if idx is not None and idx not in frames:frames.append(idx)
        assert frames,kind
        enemies.append(frames[:8])
    # Capture the skeleton's distinct 64-field resting animation from the
    # original state machine, with the SAT settled before extracting pixels.
    p=SmsProbe.load('northern-grove');skeleton_rest=[]
    for other in range(17,32):
        for offset in range(48):p.write(0xc300+other*48+offset,0)
    for f in range(2048):
        p.write(0xc305,255);p.frame(0)
        if p.mem[0xc601]!=10:continue
        p.write(0xc606,255);run(p,0,3)
        idx=pose(p,p.mem[0xc613],p.mem[0xc611],False)
        if idx is not None and idx not in skeleton_rest:skeleton_rest.append(idx)
        p.write(0xc606,0)
        if len(skeleton_rest)>=2:break
    assert skeleton_rest,'Missing original skeleton resting pose'
    skeleton_rest_poses=[len(skeleton_rest)]+skeleton_rest
    # Common protected appearance: three source poses, sixteen fields each.
    p=SmsProbe.load('rocky-pass');appear={};previous=None
    while p.mem[0xc601]!=2:p.write(0xc305,255);p.frame(0)
    for field in range(48):
        frame=p.mem[0xc60b]
        if frame<3 and frame==previous:
            idx=pose(p,p.mem[0xc613],p.mem[0xc611],False)
            if idx is not None:appear.setdefault(frame,idx)
        previous=frame;p.write(0xc305,255);p.frame(0)
    assert set(appear)=={0,1,2},('Missing appearance pose',appear)
    appear_poses=[appear[i] for i in range(3)]
    # The bird's four headings each have a two-frame wing animation.
    p=SmsProbe.load('western-junction');found={}
    for slot in range(16,32):
        if slot!=20:
            for offset in range(48):p.write(0xc300+slot*48+offset,0)
    for f in range(512):
        p.write(0xc305,255);p.frame(0)
        a=0xc6c0;key=(p.mem[a+10],p.mem[a+11])
        if key not in found:
            # Let the source SAT catch up to the actor anchor, as for the
            # sea jumper. A moving anchor otherwise records partial poses.
            p.write(a+6,255);run(p,0,3)
            assert key==(p.mem[a+10],p.mem[a+11])
            idx=pose(p,p.mem[a+19],p.mem[a+17],False)
            if idx is not None:found[key]=idx
            p.write(a+6,0)
        if len(found)==8:break
    assert set(found)=={(d,f) for d in range(4) for f in range(2)},found
    fly_poses=[[2,found[d,0],found[d,1]] for d in range(4)]
    p.write(0xffff,2);fly_sine=[v if v<128 else v-256 for v in p.mem[0x8000:0x8100]]
    # Non-shooting type 35 uses the same orbit with four-unit acceleration,
    # but its own original sprite artwork and two-frame wing poses.
    p=SmsProbe.load('rocky-pass');found={};a=0xc690
    for _ in range(100):p.write(0xc305,255);p.frame(0)
    for slot in range(16,32):
        if slot!=19:
            for offset in range(48):p.write(0xc300+slot*48+offset,0)
    for f in range(768):
        p.write(0xc305,255);p.frame(0);key=(p.mem[a+10],p.mem[a+11])
        if key not in found:
            p.write(a+6,255);run(p,0,3)
            idx=pose(p,p.mem[a+19],p.mem[a+17],False)
            if idx is not None:found[key]=idx
            p.write(a+6,0)
        if len(found)==8:break
    assert set(found)=={(d,f) for d in range(4) for f in range(2)},found
    moth_poses=[[2,found[d,0],found[d,1]] for d in range(4)]
    # Capture the leaf's vulnerable, stationary startup separately from walking.
    p=SmsProbe.load('north-west-road');leaf_start={}
    for at in range(0xc600,0xc900):p.write(at,0)
    p.write(0xc600,58)
    for _ in range(1024):
        p.write(0xc305,255);p.frame(0)
        if p.mem[0xc601]==2:break
    else:raise AssertionError('Missing leaf startup')
    # SAT publication trails actor state; freeze a stable phase before capture.
    for age in range(32):
        phase=p.mem[0xc60b]
        if age in (3,9):
            p.write(0xc606,3);run(p,0,3)
            idx=pose(p,p.mem[0xc613],p.mem[0xc611],False)
            assert idx is not None
            leaf_start[phase]=idx
        p.write(0xc305,255);p.frame(0)
    assert set(leaf_start)=={0,1},leaf_start
    leaf_start_poses=[2,leaf_start[0],leaf_start[1]]
    # Observe the leaf enemy's distinct charging pose in original gameplay.
    p=SmsProbe.load('north-west-road');charge=[]
    slot=next(i for i in range(16,21) if p.mem[0xc300+i*48]==58);at=0xc300+slot*48
    for other in range(16,32):
        if other!=slot:
            for offset in range(48):p.write(0xc300+other*48+offset,0)
    for f in range(320):
        p.write(0xc305,255)
        if f%16==0:
            for a,v in [(0xc313,200),(0xc311,112),(at+17,112),(at+19,136),(at+4,0),(at+1,8),(at+10,3),(at+20,0),(at+21,0),(at+22,0),(at+23,0)]:p.write(a,v)
        p.frame(0)
        if p.mem[at+1] in (10,12):
            idx=pose(p,p.mem[at+19],p.mem[at+17],False)
            if idx is not None and idx not in charge:charge.append(idx)
    assert charge,'No leaf charge pose observed'
    # The source's type-43 floor-marking animation differs from its walk.
    p=SmsProbe.load('north-west-forest');burn_poses=[]
    for other in range(17,32):
        for offset in range(48):p.write(0xc300+other*48+offset,0)
    for f in range(45):
        p.write(0xc305,255);p.frame(0)
        if p.mem[0xc601] in (10,12):
            idx=pose(p,p.mem[0xc613],p.mem[0xc611],False)
            if idx is not None and idx not in burn_poses:burn_poses.append(idx)
    assert burn_poses,'Missing type-43 marking poses'
    p=SmsProbe.load('east-river')
    for a in range(0xc600,0xc6c0):p.write(a,0)
    turret={2:{},4:{},6:{},8:{}};last=None
    for f in range(900):
        for a in range(0xc780,0xc900):p.write(a,0)
        p.write(0xc305,255);p.frame(0);at=0xc6c0;state=p.mem[at+1];frame=p.mem[at+11]
        if p.mem[at]==46 and state in turret and last==(state,frame):
            idx=pose(p,p.mem[at+19],p.mem[at+17],False)
            if idx is not None:turret[state].setdefault(frame,idx)
        last=(state,frame)
    turret_poses=[]
    for state,count in [(2,2),(4,4),(6,4)]:
        assert all(i in turret[state] for i in range(count)),(state,turret[state])
        turret_poses.append([count,*[turret[state][i] for i in range(count)],*([0]*(4-count))])
    p=SmsProbe.load('sea-coast');at=0xc690;leaper={12:{},16:{},18:{}}
    for other in range(16,32):
        if other!=19:
            for offset in range(48):p.write(0xc300+other*48+offset,0)
    for f in range(2000):
        p.write(0xc305,255);p.frame(0);state=p.mem[at+1];frame=p.mem[at+11]
        if state in leaper and frame not in leaper[state]:
            p.write(at+6,255);run(p,0,3)
            y=p.mem[at+17];y=y-256 if y>=224 else y
            idx=pose(p,p.mem[at+19],y,False)
            if idx is not None:leaper[state][frame]=idx
            p.write(at+6,0)
    leap_poses=[]
    for state,count in [(12,3),(16,2),(18,4)]:
        assert all(i in leaper[state] for i in range(count)),('leap poses',state,leaper[state])
        leap_poses.append([count,*[leaper[state][i] for i in range(count)],*([0]*(4-count))])
    projectiles=[]
    for kind,source in [(16,'west-enemies'),(17,'north-field'),(23,'north-woods'),(20,'east-river'),(19,'sea-coast')]:
        directions=[]
        for direction in range(4):
            p=SmsProbe.load(source)
            for slot in range(16,32):
                for offset in range(48):p.write(0xc300+48*slot+offset,0)
            at=0xc780
            for offset,value in [(0,kind),(17,112),(19,128),(10,direction)]:p.write(at+offset,value)
            run(p,0,1 if kind in (19,20,23) else 3);frames=[]
            for frame in range(4):
                idx=pose(p,p.mem[at+19],p.mem[at+17],False)
                assert idx is not None,('projectile',kind,direction,frame)
                frames.append(idx);run(p,0,3 if kind in (20,23) else 5)
            directions.append(frames)
        projectiles.append(directions)
    # Original type-1 defeat burst. Capture settled SAT cells for each of
    # its four four-field poses, independent of the eventual reward.
    p=SmsProbe.load('field');death={};previous=None
    for at in range(0xc4b0,0xc900):p.write(at,0)
    for at,value in [(0xc600,1),(0xc607,32),(0xc611,112),(0xc613,128),(0xc313,40),(0xc311,144)]:p.write(at,value)
    for field in range(17):
        p.write(0xc305,255);p.frame(0);frame=p.mem[0xc60b]
        if p.mem[0xc600]==1 and frame<4 and previous==frame:
            idx=pose(p,128,112,False)
            if idx is not None:death.setdefault(frame,idx)
        previous=frame
    assert set(death)==set(range(4)),('Missing defeat burst pose',death)
    death_poses=[death[i] for i in range(4)]
    loot=[]
    for kind in range(8,15):
        p=SmsProbe.load('field');p.write(0xc313,40)
        for slot in range(9,32):
            for offset in range(48):p.write(0xc300+48*slot+offset,0)
        at=0xc4b0
        for offset,value in [(0,kind),(17,112),(19,128)]:p.write(at+offset,value)
        run(p,0,10)
        idx=pose(p,128,112,False)
        assert idx is not None,('loot',kind)
        loot.append(idx)
    rom=p.rom;base=12*0x4000;n=rom[base+0x226d]
    ids=rom[base+0x226e:base+0x226e+n]
    loot_tables=[]
    for kind in (32,33,38,39,41,42,58,43,46,51,36,44):
        group=rom[base+0x226e+n+ids.index(kind)] if kind in ids else 0 # default outdoor group
        table=rom[base+0x22ae+group*16:base+0x22be+group*16]
        assert all(not table[i] or 8<=table[i+1]<=14 for i in range(0,16,2))
        loot_tables.append(table)
    font=(ROOT.parents[1]/'gfx/fonts/8x8/font-8x8.inc').read_text()
    font=bytes(int(v,16) for v in re.findall(r'0x([0-9a-f]+)',font))
    # Keep unused punctuation out of the resident tile budget; map it to '?'.
    used_chars=" !',-.0123456789:?@ABCDEFGHIKLMNOPRSTUVWXYZ[]"
    letters=[intern(backgrounds,font[(i if chr(i+32) in used_chars else 31)*64:((i if chr(i+32) in used_chars else 31)+1)*64]) for i in range(64)]
    bars=[intern(backgrounds,bytes(0x3f if y==6 and x<n else 0 for y in range(8) for x in range(8))) for n in range(9)]
    # Title-only gold glyphs borrow RAM tiles. They need no resident background
    # slots, leaving room for the forest while retaining all 30 sprite tiles.
    title_letters=[0]*64
    for i,char in enumerate(sorted(set('GOLDENAXWARRIOR'))):title_letters[ord(char)-32]=i
    # Two overlapping flash windows share every common tile physically. The
    # video kernel still sees at most 226 background indices in either biome.
    source_maps=maps;source_backgrounds=backgrounds
    ui=set(letters+bars+hud_weapon)
    needs=[set(room)|ui|(set(burn_tiles) if i in (16,25,26) else set()) for i,room in enumerate(maps)]
    assert all(len(need)<=226 for need in needs)
    # First-fit room order can needlessly strand a small interior in a third
    # window. Try deterministic orders, keeping the two-window hardware limit.
    ranked=sorted(range(len(maps)),key=lambda i:(not namespaces[i],-len(needs[i]),i))
    large=sorted(range(len(maps)),key=lambda i:(-len(needs[i]),i))
    trials=[ranked,large,list(range(len(maps))),list(reversed(range(len(maps))))]
    trials += [ranked[n:]+ranked[:n] for n in range(1,len(ranked))]
    for trial in trials:
        groups=[];room_groups=[0]*len(maps)
        for i in trial:
            candidates=[b for b,g in enumerate(groups) if len(g|needs[i])<=226]
            if candidates:
                bank=min(candidates,key=lambda b:(len(needs[i]-groups[b]),b))
                groups[bank]|=needs[i]
            elif len(groups)<2:
                bank=len(groups);groups.append(set(needs[i]))
            else:break
            room_groups[i]=bank
        else:break
    else:raise AssertionError('Additional tile-window ordering is needed')
    common=groups[0]&groups[1] if len(groups)==2 else groups[0]
    first=sorted(groups[0]-common)
    order=first+sorted(common)+(sorted(groups[1]-common) if len(groups)==2 else [])
    remap={old:new for new,old in enumerate(order)}
    bases=[0,len(first)] if len(groups)==2 else [0]
    world_bases=[bases[b] for b in room_groups]
    local_maps=[[remap[t]-base for t in room] for room,base in zip(maps,world_bases)]
    ordered=[backgrounds[i] for i in order]
    for original,local,base in zip(maps,local_maps,world_bases):
        assert all(0<=t<226 for t in local)
        assert [ordered[base+t] for t in local]==[backgrounds[t] for t in original]
    source_burn_tiles=burn_tiles
    burn_tiles=[[remap[t]-world_bases[r] for t in burn_tiles] for r in (16,25,26)]
    backgrounds=ordered;maps=local_maps
    letters=[remap[t] for t in letters];bars=[remap[t] for t in bars];hud_weapon=[remap[t] for t in hud_weapon]
    assert max(letters+bars)<226
    assert len(patterns)<=384 and len(poses)<256,(len(backgrounds),len(patterns),len(poses))
    def array(name,ctype,values,shape=''):
        def fmt(v):return '{'+','.join(fmt(x) if isinstance(x,(tuple,list,bytes)) else str(x) for x in v)+'}'
        return f'static const {ctype} {name}[]{shape} PROGMEM='+fmt(values)+';\n'
    # Checkpoints need only flags for actual initial spawns. A clone in an
    # originally empty slot is transient and cannot spawn on Continue anyway.
    save_masks=[sum(bool(t)<<i for i,(x,y,t) in enumerate(room)) for room in spawns]
    save_bits=sum(mask.bit_count() for mask in save_masks)
    assert len(ROOMS)<=48 and save_bits<=360,'Expand the current checkpoint layout'
    (BUILD/'checkpoint_meta.h').write_text('#ifndef GAW_CHECKPOINT_META_H\n#define GAW_CHECKPOINT_META_H\n'+
        f'#define GAME_SAVE_ENEMY_BITS {save_bits}u\n'+array('save_spawn_masks','uint8_t',save_masks)+'#endif\n',encoding='ascii')
    text='#ifndef GAW_GAME_ASSETS_H\n#define GAW_GAME_ASSETS_H\n'
    text+=array('world_tiles','uint8_t',backgrounds,'[64]')
    text+=array('world_bases','uint16_t',world_bases)
    metadata=bytearray()
    def resident(name,values,shape=''):
        nonlocal text
        flat=[]
        def flatten(v):
            for x in v:
                if isinstance(x,(tuple,list,bytes)):flatten(x)
                else:flat.append(x)
        flatten(values)
        text+=f'#define META_{name.upper()} {len(metadata)}u\n'
        # Preserve readable tables for independent host-side source oracles.
        text+='#ifdef GAW_ASSET_ORACLE\n'+array(name,'uint8_t',values,shape)+'#endif\n'
        metadata.extend(flat)
    resident('burn_index',[[cells.index(i) if i in cells else 255 for i in range(160)] for cells in burn_cells],'[160]')
    text+=array('statue_origins','uint8_t',statue_origins,'[2][2]')
    text+=array('burn_tiles','uint8_t',burn_tiles,'[4]')
    resident('water_sites',water_sites)
    assert len(water_sites)<256 and len(water_runs)<256
    resident('water_site_offsets',water_site_offsets)
    assert len(jump_sites)<256
    resident('jump_sites',jump_sites,'[2]')
    resident('jump_offsets',jump_offsets)
    resident('water_runs',water_runs,'[2]')
    resident('water_offsets',water_offsets)
    text+=array('turret_poses','uint8_t',turret_poses,'[5]')
    text+=array('leap_poses','uint8_t',leap_poses,'[5]')
    text+=array('world_ids','uint8_t',ROOM_IDS)
    neighbors=[]
    outdoor_ids={r:i for i,r in enumerate(ROOM_IDS) if not namespaces[i]}
    for i,r in enumerate(ROOM_IDS):
        neighbors.append([outdoor_ids.get(r+d,255) if not namespaces[i] else 255 for d in (-16,16,-1,1)])
    resident('world_neighbors',neighbors,'[4]')
    text+=array('font_tiles','uint8_t',letters)
    text+=array('title_font_tiles','uint8_t',title_letters)
    text+=array('life_tiles','uint8_t',bars)
    text+=array('hud_weapon','uint8_t',hud_weapon)
    text+=array('skeleton_rest_poses','uint8_t',skeleton_rest_poses)
    collision_rows=[]
    assert collision==enemy_collision
    for name,rooms in [('world_solid',collision)]:
        indices=[[intern(collision_rows,bytes(room[i:i+4])) for i in range(0,80,4)] for room in rooms]
        assert all(b''.join(collision_rows[i] for i in ids)==bytes(room) for ids,room in zip(indices,rooms))
    assert len(collision_rows)<=256
    assert not any(t for room in (2,3,35) for x,y,t in spawns[room]),'Startup rooms must remain empty before SPI readiness'
    resident('world_spawns',[s+[(0,0,0)]*(7-len(s)) for s in spawns],'[7][3]')
    resident('loot_tables',loot_tables,'[16]')
    text+=array('sprite_palette','uint8_t',[rgb332(v) for v in p.cram[16:]])
    pose_data=[];pose_offsets=[]
    for cells in poses:
        # Both the C oracle and AVR admission helper use needed[24]. Prove
        # the maximum union for every fine alignment before emitting a pose.
        for fy in range(8):
            for fx in range(8):
                touched=set()
                for packed,y,_ in cells:
                    x=packed&63;x=x-64 if x&32 else x
                    touched.update((tx,ty) for ty in range((fy+y)//8,(fy+y+7)//8+1)
                                   for tx in range((fx+x)//8,(fx+x+7)//8+1))
                assert len(touched)<=24,('sprite admission capacity',len(pose_offsets),fx,fy,len(touched))
        # A pose uses one of two overlapping 256-pattern SPI windows.
        # The unused count high bit selects base 128, preserving 3-byte cells.
        window=128 if any(t>=256 for x,y,t in cells) else 0
        assert all(window<=t<window+256 for x,y,t in cells),('pose pattern window',cells)
        pose_offsets.append(len(pose_data));pose_data.extend([len(cells)|window,*sum(([x,y,t-window] for x,y,t in cells),[])])
    text+='#ifdef GAW_ASSET_ORACLE\n'+array('sprite_pose_offsets','uint16_t',pose_offsets)+array('sprite_pose_data','int8_t',pose_data)+'#endif\n'
    assert max(len(cells) for cells in poses)<=6,'Review pose stack bounds before adding larger poses'
    text+='#define SPRITE_POSE_BYTES 19u\n'
    # Avoid SPI setup on tiny sprites and common hero/snake poses. A byte
    # offset map keeps this bounded flash cache cheaper than a pointer table.
    hot_ids={hero[0],attacks[0][3],*enemies[4]}
    hot_data=[];hot_offsets=[]
    for i,o in enumerate(pose_offsets):
        n=pose_data[o]&127
        if n<=2 or i in hot_ids:
            hot_offsets.append(len(hot_data));hot_data.extend(b&255 for b in pose_data[o:o+1+3*n])
        else:hot_offsets.append(255)
    assert len(hot_data)<=255,'Review the hot-pose flash budget'
    text+=array('sprite_pose_hot_offsets','uint8_t',hot_offsets)
    text+=array('sprite_pose_hot_data','uint8_t',hot_data)

    resident('sprite_poses',[[b&255 for b in (pose_data[o:o+1+3*(pose_data[o]&127)]+[0]*19)[:19]] for o in pose_offsets],'[19]')
    resident('ui_text',dialogue)
    # Random-access SD records: one resident sprite bank and two sectors per
    # room. Only the current room occupies SPI RAM; adding maps costs no flash.
    import binascii
    sprites=b''.join(bytes(row) for row in patterns)
    collision_bank=bytes(sum(indices,[]))+b''.join(collision_rows)
    records=[sprites]+[bytes(room) for room in maps]+[collision_bank,bytes(metadata)]
    header=bytearray(512);header[:8]=b'GAWAST3\0'
    import struct
    struct.pack_into('<HHHH',header,8,len(maps),len(patterns),len(collision_rows),len(collision_bank))
    offsets=[];payload=bytearray(header)
    for data in records:
        offsets.append(len(payload)//512)
        payload.extend(data);payload.extend(bytes((-len(data))%512))
    crcs=[binascii.crc_hqx(data,0xffff) for data in records]
    for i,(offset,data,crc) in enumerate(zip(offsets,records,crcs)):
        struct.pack_into('<HHH',payload,16+i*6,offset,len(data),crc)
    header_crc=binascii.crc_hqx(payload[:510],0xffff)
    struct.pack_into('<H',payload,510,header_crc)
    (BUILD/'GAWAST.DAT').write_bytes(payload)
    (BUILD/'asset_meta.h').write_text(
        f'#define ASSET_SPRITE_BYTES {len(sprites)}u\n#define ASSET_ROOM_COUNT {len(maps)}u\n'
        f'#define ASSET_COLLISION_BYTES {len(collision_bank)}u\n'
        f'#define ASSET_METADATA_BYTES {len(metadata)}u\n'
        f'#define ASSET_HEADER_CRC {header_crc}u\n'
        'static const uint16_t asset_records[][3] PROGMEM={'+
        ','.join('{'+f'{o},{len(d)},{c}'+'}' for o,d,c in zip(offsets,records,crcs))+'};\n')

    text+=array('hero_walk','uint8_t',hero)
    text+=array('projectile_poses','uint8_t',projectiles,'[4][4]')
    text+=array('hero_attack','uint8_t',attacks,'[24]')
    text+=array('enemy_poses','uint8_t',[[len(s),*s,*([0]*(8-len(s)))] for s in enemies],'[9]')
    text+=array('fly_poses','uint8_t',fly_poses,'[3]')
    text+=array('moth_poses','uint8_t',moth_poses,'[3]')
    text+=array('fly_sine','int8_t',fly_sine)
    text+=array('leaf_start_poses','uint8_t',leaf_start_poses)
    text+=array('leaf_charge_poses','uint8_t',[len(charge),*charge])
    text+=array('burn_poses','uint8_t',[len(burn_poses),*burn_poses])
    text+=array('loot_poses','uint8_t',loot)
    text+=array('death_poses','uint8_t',death_poses)
    text+=array('appear_poses','uint8_t',appear_poses)
    text+='#endif\n'
    (BUILD/'game_assets.h').write_text(text,encoding='ascii')
    # Host-only oracle: raw source RGB tiles, collision flags and uncompressed
    # sprite cells. It does not decode any of the production packed formats.
    reference=bytearray(b'GAWPIX3\0'+bytes([len(ROOMS),len(source_poses)])+bytes(rgb332(v) for v in p.cram[16:]))
    for room,solid,enemy,shots in zip(source_maps,collision,enemy_collision,shot_collision):
        for ty in range(20):
            for py in range(8):
                for t in room[ty*32:(ty+1)*32]:reference.extend(source_backgrounds[t][py*8:py*8+8])
        reference.extend(solid);reference.extend(enemy);reference.extend(shots)
    # Source metatile writes applied to all eligible cells, independent of
    # the native terrain bitmap or packed background map representation.
    for r,cells in zip((16,25,26),burn_cells):
        marked=list(source_maps[r])
        for cell in cells:
            at=(cell//16)*64+(cell%16)*2
            for i,offset in enumerate((0,1,32,33)):marked[at+offset]=source_burn_tiles[i]
        for ty in range(20):
            for py in range(8):
                for t in marked[ty*32:(ty+1)*32]:reference.extend(source_backgrounds[t][py*8:py*8+8])
    for cells in source_poses:
        for x,y in [(35,51),(-1,11)]:
            canvas=bytearray(64*64)
            for ox,oy,pixels in cells:
                for py in range(8):
                    for px in range(8):
                        xx=x+ox+px;yy=y+oy+py;c=pixels[py*8+px]
                        if c and 0<=xx<64 and 0<=yy<64:canvas[yy*64+xx]=c
            reference.extend(canvas)
    (BUILD/'game_asset_reference.bin').write_bytes(reference)
    print(f'Game assets: {len(backgrounds)} background tiles in {len(groups)} overlapping windows, {len(patterns)} mirrored sprite tiles, {len(poses)} poses; {len(collision_rows)} collision rows')

if __name__=='__main__':extract()
