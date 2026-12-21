"""Extract the complete first SMS labyrinth for a separate native asset bank.

Uses original room loading, not fabricated maps. Retargeting the entry's north
transition is an offline capture technique; it does not prove puzzle solutions.
Never linked as SMS emulation. Production GAW.UZE is not changed by this tool.
"""
import binascii,json,struct
from build import BUILD
from rom_machine import SmsProbe
from check_river_grove_source import place,run
from extract_game import rgb332

ROOMS=(117,132,133,147,148,164,165,179,180,181,182,196,197,212,228,229)
OUT=BUILD/'dungeons'/'lab1'

def capture():
    OUT.mkdir(parents=True,exist_ok=True)
    # Real outdoor gates, including both return routes.
    for source,name,target,x,y,button in [
        ('eastern-road','lab1-beach',184,240,64,8),
        ('lab1-beach','lab1-approach',185,240,112,8)]:
        p=SmsProbe.load(source);place(p,x,y);run(p,button,40);run(p,0,140)
        assert (p.mem[0xc0b9],p.mem[0xc040])==(target,0)
        p.save(name)
    p=SmsProbe.load('lab1-approach');place(p,136,104);run(p,1,30);run(p,0,160)
    assert (p.mem[0xc0b9],p.mem[0xc040],p.mem[0xc065])==(228,2,0x83)
    p.save('lab1-entry')
    q=SmsProbe.load('lab1-entry');place(q,136,152);run(q,2,15);run(q,0,120)
    assert (q.mem[0xc0b9],q.mem[0xc040])==(185,0)
    for source,target,x,y in [('lab1-beach',183,24,64),('lab1-approach',184,24,112)]:
        q=SmsProbe.load(source);place(q,x,y);run(q,4,40);run(q,0,140)
        assert (q.mem[0xc0b9],q.mem[0xc040])==(target,0)
    tiles=[];records=[];payload=bytearray()
    for room in ROOMS:
        p=SmsProbe.load('lab1-entry')
        if room!=228:
            # Keep the original entry map and open north gate, but choose the
            # desired destination before the original transition loads it.
            p.write(0xc0b9,(room+16)&255);place(p,136,24)
            run(p,1,35);run(p,0,120)
        assert (p.mem[0xc0b9],p.mem[0xc040])==(room,2)
        p.save('lab1-room-'+str(room))
        base=(p.regs[2]&14)<<10;mapping=[]
        for i in range(640):
            entry=p.vram[base+2*i]|p.vram[base+2*i+1]<<8
            rgb=bytes(rgb332(p.cram[c]) for c in p.tile(entry&511,(entry>>11)&1,entry&512,entry&1024))
            if rgb not in tiles:tiles.append(rgb)
            mapping.append(tiles.index(rgb))
        actors=[dict(kind=p.mem[at],hp=p.mem[at+24],x=p.mem[at+19],y=p.mem[at+17],state=p.mem[at+1],damage=p.mem[at+25]) for at in range(0xc600,0xc780,48)]
        # Preserve all raw source collision bits, including water/shot flags.
        flags=bytes(p.mem[0xd601+i*2] for i in range(640))
        raw=struct.pack('<640H',*mapping)+flags+bytes(p.mem[0xdc00:0xdca0])
        offset=len(payload);payload.extend(raw)
        records.append(dict(source_room=room,offset=offset,bytes=len(raw),crc16=binascii.crc_hqx(raw,0xffff),music=p.mem[0xc065],actors=actors,
            geographic_candidates=[ROOMS.index(room+d) if room+d in ROOMS else 255 for d in (-16,16,-1,1)],
            border_metatiles={str(i):p.mem[0xdc00+i] for i in (8,152,64,80,79,95)}))
    header=b'GAWDNG1\0'+struct.pack('<HHI',len(ROOMS),len(tiles),len(payload))
    data=header+b''.join(tiles)+payload
    data+=struct.pack('<H',binascii.crc_hqx(data,0xffff))
    (OUT/'LAB1.DAT').write_bytes(data)
    info=dict(format='GAWDNG1',namespace=2,entry=228,boss=117,rooms=records,tile_count=len(tiles),tile_bytes=len(tiles)*64,
        native_integrated=False,capture_method='Original room loader; offline retargeting for interior asset enumeration; puzzles not bypassed in production',
        required_enemy_kinds=sorted({a['kind'] for r in records for a in r['actors'] if a['kind']}),bytes=len(data),crc16=binascii.crc_hqx(data,0xffff))
    (OUT/'manifest.json').write_text(json.dumps(info,indent=2)+'\n')
    print('Labyrinth 1:',len(ROOMS),'rooms,',len(tiles),'tiles, enemies',info['required_enemy_kinds'])
    return info

if __name__=='__main__':capture()
