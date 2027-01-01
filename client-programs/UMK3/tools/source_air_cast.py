"""Liu air fireball: native air_init_special, shared MKZAP prechecks and drop.

The rare integer-floor entry is decided again after the forming projectile:
with velocity stopped, integer Y at p_ganiy takes the grounded post-zap path.
"""
import struct
from source_combat import check_executable
from source_casts import actor_events


def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x8006b9cc:0x27bdffe8,0x8006bae0:0x0c01ae73,0x8006b9e8:0x0c01b65c,0x8006ba00:0x0c01c85e,
        0x8006ba14:0x0c014618,0x8006ba18:0x34040002,
        0x8006bc28:0x34040002,0x8006bc2c:0x0c01caf5,
        0x80072bdc:0x34c64666,0x80072be0:0x34030fff,
        0x80072c08:0x0c00b750,0x80072c0c:0x34076ccc,
        0x80072c10:0x0c00bb2b}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    command=struct.unpack_from('<HHIII',exe,0x8009d6a8-base+2048)
    assert command==(80,80,1,0,0x8002d5f4),command
    return dict(entry='0x8006b9cc',animation=66,transfer=1,
        startup_rate=2,precheck_fields=[8,12,16,20],release=20,air_retract_fields=6,
        slave_offset=[32,-34],drop_vy=0x14666,drop_gravity=0x6ccc,
        source='MOVES special_xfer; MKZAP lk_zap_air/lk_zap_entry; MKUTIL air_dragon; MKSLAM drop_down_land',
        instructions={hex(a):hex(w) for a,w in checks.items()})


def programs(fighter):
    verify(fighter.executable)
    def expand(a,part,rate):return [p for p,t, in actor_events(fighter,part,rate,a) for _ in range(t)]
    startup=expand(66,0,2)+expand(66,1,4);assert len(startup)==20
    def row(p,y=0,post=None,vertical=False,fall=False):
        return dict(pose=p,y=y,post_y=y if post is None else post,vertical=vertical,fall=fall)
    air=[row(p) for p in startup+expand(66,2,2)];drop=len(air);assert drop==26
    last=air[-1]['pose'];y=0;vy=0x14666
    for n in range(120):
        before=y;vy+=0x6ccc;y+=vy
        air.append(row(last,before,y,True,n>0))
    landing=len(air);jump=fighter.animation(22)
    air += [row(p) for p in (jump[1],)*3+(jump[0],)*3]
    # At integer floor, the fixed native air picture is tall (height145),
    # so lkzap5 sleeps16 and retracts the normal high-fireball part3.
    ground=[row(p) for p in startup+[startup[-1]]*16+expand(36,2,4)]
    assert len(ground)==44
    return dict(programs=[dict(name='air-drop',fields=air,landing=landing,flags=2|1),
        dict(name='integer-floor',fields=ground,landing=0,flags=1)],drop=drop,
        poses=list(dict.fromkeys(r['pose'] for p in (air,ground) for r in p)))


def export(out,data,source,mapping,allocate):
    import json
    rules=[]
    for p in data['programs']:
        rows=[]
        for r in p['fields']:
            pose=mapping[r['pose']];y,post=r['y'],r['post_y']
            rows.append(struct.pack('<HihHhHH',pose|(0x2000 if r['fall'] else 0),0,y//65536,y&65535,post//65536,post&65535,pose|(0x8000 if r['vertical'] else 0)))
        rows.append(struct.pack('<HihHhHH',0x8000|mapping[p['fields'][-1]['pose']],0,0,0,0,0,0))
        rules.append((allocate(b''.join(rows)),len(rows),p['landing'],p['flags'],66))
    directory=allocate(b''.join(struct.pack('<IBBBB',*r) for r in rules))
    body=[mapping[r['pose']] for r in data['programs'][0]['fields']]
    assert len(body)<=255
    body+=[body[-1]]*(255-len(body))
    frames=allocate(struct.pack('<255H',*body))
    (out/'psx_air_cast_assets.h').write_text('#pragma once\n'+f'#define PSX_AIR_CAST_RULES {directory}UL\n')
    out_frames=frames
    (out/'air-cast.json').write_text(json.dumps(dict(verify(source.executable),rules=rules,drop=data['drop'],pose_count=len(data['poses'])),indent=2)+'\n')
    return out_frames
