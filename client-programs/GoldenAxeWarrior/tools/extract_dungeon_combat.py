"""Pack observed dungeon combat sprites into the native preview asset records."""
import json,struct
from build import BUILD
from rom_machine import SmsProbe
from extract_game import rgb332
from extract_dungeons import ROOMS
from check_river_grove_source import run,place

def loot_reference():
    from check_loot_source import call
    data=bytearray()
    for kind in (67,71,95):
        p=SmsProbe.load('lab1-entry');p.rom=bytearray(p.rom);data.append(kind)
        for random in range(256):
            for at in range(0xc4b0,0xc600):p.write(at,0)
            for at,v in [(0xc600,1),(0xc607,kind),(0xc60b,4),(0xc611,112),(0xc613,128),(0xc046,16)]:p.write(at,v)
            p.rom[0x04e1:0x04e4]=bytes([0x3e,random,0xc9]);p.remap();p.cpu.ix=0xc600;call(p,0x4b30);data.append(p.mem[0xc4b0])
    path=BUILD/'dungeons/lab1/dungeon-loot-source.bin';path.write_bytes(data);return path

def install(metadata,patterns,table,replace,macro):
    width=macro('SPRITE_POSE_BYTES');old_count=len(table('sprite_pose_hot_offsets'));pose_at=macro('META_SPRITE_POSES')
    originals=[metadata[pose_at+i*width:pose_at+(i+1)*width] for i in range(old_count)]
    source_patterns=[patterns[i:i+32] for i in range(0,len(patterns),32)]
    packed=[]
    def intern(pattern):
        pattern=bytes(pattern)
        if pattern not in packed:packed.append(pattern)
        return packed.index(pattern)
    def encode(cells):
        ids=[intern(pattern) for x,y,pattern in cells]
        bank=128 if ids and max(ids)>=256 else 0
        assert not ids or min(ids)>=bank and max(ids)<bank+256,'Pose crosses sprite pattern banks'
        data=bytes([len(cells)|bank])
        data+=bytes(v&255 for (x,y,_),p in zip(cells,ids) for v in (x,y,p-bank))
        assert len(data)<=width
        return data.ljust(width,b'\0')
    keep=set(table('hero_walk'))|set(sum(table('hero_attack'),[]))
    keep.update(table('appear_poses'));keep.update(table('death_poses'));keep.update(table('loot_poses'))
    poses=[bytes(width) for _ in originals]
    for index in sorted(keep):
        pose=originals[index];cells=[]
        for n in range(pose[0]&127):
            x,y,p=pose[1+n*3:4+n*3];cells.append((x,y,source_patterns[p+(pose[0]&128)]))
        poses[index]=encode(cells)
    def mirror(pixels,flags):return tuple(pixels[(7-y if flags&2 else y)*8+(7-x if flags&1 else x)] for y in range(8) for x in range(8))
    def capture(name,kind=67):
        p=SmsProbe.load(name)
        palette=[rgb332(c) for c in p.cram[16:]]
        for at in range(0xc630,0xc900):p.write(at,0)
        place(p,40,144);found={};source_cells={}
        for frame in range(16384 if kind==95 else 4096):
            if kind==95:place(p,min(224,p.mem[0xc613]+8),min(144,p.mem[0xc611]+8))
            p.write(0xc305,255);p.frame(0);attack=kind==95 and p.mem[0xc601]==10
            key=(p.mem[0xc60a],p.mem[0xc60b],attack) if kind==95 else (p.mem[0xc60a],p.mem[0xc60b])
            if p.mem[0xc601]<4 or key[1]>(3 if attack else 1) or key in found:continue
            p.write(0xc606,255);run(p,0,3)
            x,y=p.mem[0xc613],p.mem[0xc611];base=(p.regs[5]&126)<<7;cells=[];oracle=[]
            for i in range(64):
                sy=p.vram[base+i]
                if sy==208:break
                sy=sy+1 if sy<240 else sy-255;sx=p.vram[base+128+2*i];tile=p.vram[base+129+2*i]
                if tile>=240 or not(x-8<=sx<x+8 and y-16<=sy<y):continue
                tile|=(p.regs[6]&4)<<6;pixels=p.tile(tile)
                variants=[mirror(pixels,flags) for flags in range(4)];flags=min(range(4),key=lambda f:variants[f]);canonical=variants[flags]
                pattern=bytes((canonical[i]<<4)|canonical[i+1] for i in range(0,64,2))
                cells.append((((sx-x)&63)|(flags<<6),sy-y,pattern));oracle.append((sx-x,sy-y,pixels))
            assert cells and len(cells)<=6,(key,cells)
            encoded=encode(cells)
            if encoded not in poses:poses.append(encoded)
            found[key]=poses.index(encoded);source_cells[str(key)]=oracle
            p.write(0xc606,0)
            if len(found)==(24 if kind==95 else 8):break
        assert len(found)==(24 if kind==95 else 8),found
        return found,source_cells,palette
    found,source_cells,palette=capture('lab1-room-212')
    bats,bat_cells,bat_palette=capture('lab1-room-132')
    assert palette==bat_palette
    bizarrians,bizarrian_cells,bizarrian_palette=capture('lab1-room-147',95)
    room_palettes=[[rgb332(c) for c in SmsProbe.load('lab1-room-'+str(room)).cram[16:]] for room in ROOMS]
    palettes=[];palette_ids=[]
    for colors in room_palettes:
        if colors not in palettes:palettes.append(colors)
        palette_ids.append(palettes.index(colors))
    hot=[];offsets=[255]*len(poses)
    for index,old in enumerate(table('sprite_pose_hot_offsets')):
        if old==255 or index not in keep:continue
        pose=poses[index];n=1+3*(pose[0]&127)
        assert len(hot)<255
        offsets[index]=len(hot);hot.extend(pose[:n])
    replace('sprite_pose_hot_offsets','uint8_t',offsets);replace('sprite_pose_hot_data','uint8_t',hot)
    replace('sprite_palette','uint8_t',palette)
    end=pose_at+old_count*width
    metadata[pose_at:end]=b''.join(poses)
    # UI byte offsets are relative to their own record section, so only its
    # section base moves when the pose catalog grows.
    shift=(len(poses)-old_count)*width
    guard=[[found[d,f] for f in range(2)] for d in range(4)]
    header='static const uint8_t dungeon_guard_poses[4][2] PROGMEM='+str(guard).replace('[','{').replace(']','}')+';\n'
    bat_poses=[[bats[d,f] for f in range(2)] for d in range(4)]
    header+='static const uint8_t dungeon_bat_poses[4][2] PROGMEM='+str(bat_poses).replace('[','{').replace(']','}')+';\n'
    bizarrian_walk=[[bizarrians[d,f,False] for f in range(2)] for d in range(4)]
    bizarrian_attack=[[bizarrians[d,f,True] for f in range(4)] for d in range(4)]
    for name,values,columns in [('dungeon_bizarrian_walk',bizarrian_walk,2),('dungeon_bizarrian_attack',bizarrian_attack,4)]:
        header+='static const uint8_t '+name+'[4]['+str(columns)+'] PROGMEM='+str(values).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t dungeon_palettes[][16] PROGMEM='+str(palettes).replace('[','{').replace(']','}')+';\n'
    header+='static const uint8_t dungeon_room_palette[] PROGMEM={'+','.join(map(str,palette_ids))+'};\n'
    (BUILD/'dungeon_combat_meta.h').write_text(header)
    # Capture first placed source anchors instead of using settled snapshots.
    spawns=[]
    for room in ROOMS:
        q=SmsProbe.load('lab1-entry');anchors=[(0,0,0)]*7
        if room!=228:q.write(0xc0b9,(room+16)&255);place(q,136,24)
        loaded=room==228
        for age in range(400):
            q.write(0xc305,255);q.frame(1 if not loaded else 0)
            if q.mem[0xc0b9]!=room:continue
            loaded=True
            for slot in range(7):
                at=0xc600+slot*48
                if q.mem[at] in (67,71,95) and q.mem[at+19] and q.mem[at+17] and not anchors[slot][2]:anchors[slot]=(q.mem[at+19],q.mem[at+17],q.mem[at])
            if age>60 and all(q.mem[0xc600+i*48] not in (67,71,95) or anchors[i][2] for i in range(7)):break
        assert loaded,room
        spawns.append(anchors)
    info=dict(kind=67,hp=6,contact_damage=4,palette=palette,room_palettes=room_palettes,bats=dict(poses=bat_poses,source_poses=bat_cells),bizarrians=dict(palette=bizarrian_palette,walk=bizarrian_walk,attack=bizarrian_attack,source_poses=bizarrian_cells),source_poses=source_cells,poses=guard,patterns=len(packed),spawns=spawns)
    (BUILD/'dungeons/lab1/combat-assets.json').write_text(json.dumps(info)+'\n')
    return metadata,b''.join(packed),spawns,shift

def install_geometry(intern):
    patches=[];mutations=[]
    for source_room,room,bit,expected_cells in [(164,5,8,[23,24]),(181,9,16,[103,104])]:
        p=SmsProbe.load('lab1-room-'+str(source_room));before=bytes(p.mem[0xdc00:0xdca0]);old_flags=bytes(p.mem[0xd601+i*2] for i in range(640))
        for at in range(0xc600,0xc780,48):
            if not p.mem[at]:continue
            assert p.mem[at] in ((95,) if source_room==164 else (67,71))
            for offset,value in [(24,1),(29,2),(30,0),(31,0xc3),(6,0),(26,0)]:p.write(at+offset,value)
        run(p,0,220)
        cells=[i for i in range(160) if before[i]!=p.mem[0xdc00+i]]
        assert cells==expected_cells and p.mem[0xc0a2]==128
        base=(p.regs[2]&14)<<10;current=[]
        for cell in cells:
            for dy in range(2):
                for dx in range(2):
                    pos=(cell//16*2+dy)*32+(cell%16*2+dx);at=base+pos*2;entry=p.vram[at]|p.vram[at+1]<<8
                    tile=intern(bytes(rgb332(p.cram[c]) for c in p.tile(entry&511,(entry>>11)&1,entry&512,entry&1024)))
                    current.append((pos,tile,int(bool(p.mem[0xd601+pos*2]&0xa0)),room,bit))
        patches.extend(current)
        mutations.append(dict(source_room=source_room,quest_bit=bit,changed_metatiles=cells,patches=current,closed_flags=[old_flags[pos] for pos,*_ in current],open_flags=[p.mem[0xd601+pos*2] for pos,*_ in current]))
        p.save('lab1-cleared-'+str(source_room))
    header='#define DUNGEON_PATCH_COUNT '+str(len(patches))+'u\n'
    for name,ctype,column in [('positions','uint16_t',0),('tiles','uint8_t',1),('solid','uint8_t',2),('rooms','uint8_t',3),('bits','uint8_t',4)]:
        header+='static const '+ctype+' dungeon_patch_'+name+'[] PROGMEM={'+','.join(str(p[column]) for p in patches)+'};\n'
    (BUILD/'dungeon_geometry_meta.h').write_text(header)
    info=dict(mutations=mutations)
    (BUILD/'dungeons/lab1/geometry.json').write_text(json.dumps(info,indent=2)+'\n')
    return info
