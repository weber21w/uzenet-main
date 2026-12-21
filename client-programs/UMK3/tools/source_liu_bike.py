"""Liu's native bicycle kick: MKPROP bike_call and supplied SCUS_94201.

The owner-driven 48-sleep pair reuses the controlled-flight and paired-picture
record formats. Roots stay independent after the one-time capture adjustment.
"""
import struct
from source_combat import check_executable

KEEP=0xfff

def verify(exe):
    base=check_executable(exe)
    def word(a):return struct.unpack_from('<I',exe,a-base+2048)[0]
    checks={0x80096e80:0x80068694,0x800686ac:0x3402020d,
        0x800686c0:0x34040004,0x800686d8:0x34c6cccd,
        0x80068704:0x34c60667,0x80068718:0x34020006,
        0x80068728:0x340728cc,0x8006872c:0x0c00b750,
        0x80068734:0x0c00aab9,0x800687e8:0x3405cccc,
        0x800687f8:0x34c6c000,0x80068800:0x34073666,
        0x800688d0:0x28420027,0x800688f4:0x2404ffe7,
        0x800689c4:0x34020008,0x800689cc:0x34020030,
        0x80068ab4:0x28420027,0x80068ad0:0x0c009f35,
        0x80068b1c:0x34073666,0x80068b38:0x0c00aab9}
    for a,w in checks.items():assert word(a)==w,(hex(a),hex(word(a)),hex(w))
    command=struct.unpack_from('<HHIII14H',exe,0x8009d6d8-base+2048)
    assert command==(64,64,0,0x8002f518,0x8002d234,*([0]*14)),command
    box=struct.unpack_from('<hhhhHHH',exe,0x8009ac28-base+2048)
    assert box==(66,16,65,42,0x5600,0x1402,1),box
    return dict(entry='0x80068694',callback='0x80068750',command='0x8009d6d8',
        charge_native_ticks=128,charge_comparison='>=',legal_native_buttons=64,
        animation=67,strike=list(box),capture_sleeps=49,smack_wakes=list(range(8,49,8)),
        instructions={hex(a):hex(v) for a,v in checks.items()},
        source='MKPROP prop_do_lk_bike/bike_call/biked_suspend; MKREACT r_bike_kicked_done; MKUTIL flight_call')


def flight(fighter,vx,vy,gravity,rate=4,cursor=0,active=False):
    """Long relative stream; shared live integer-floor test ends the flight.

    Collision uses the preceding picture, before next_anirate. On the final
    grounded wake the callback still runs before flight_call returns.
    """
    cycle=fighter.animation(67);assert len(cycle)==5
    rows=[];y=0;pose=KEEP
    for n in range(120):
        collision=pose
        if n and (n-1)%rate==0:pose=cycle[cursor%len(cycle)];cursor+=1
        moving=bool(vy);vy+=gravity;post=y+vy
        rows.append(dict(pose=pose,collision=collision,y=y,post_y=post,vx=vx,
            active=active and n>=7,fall=n>0,vertical=moving))
        y=post
    return rows


def programs(sources):
    f=sources[3];verify(f.executable);cycle=f.animation(67)
    miss=flight(f,0x73333,-0x2f999,0x28cc,active=True)
    block=flight(f,-0xcccc,-0x44000,0x3666)
    jump=f.animation(22)
    for p in (jump[1],)*3+(jump[0],)*3:
        block.append(dict(pose=p,collision=p,y=0,post_y=0,vx=0))
    hold=[]
    for n in range(49):
        p=KEEP if n==0 else cycle[((n-1)//3)%5]
        hold.append(dict(pose=p,collision=p,y=0,post_y=0,vx=0x40000,no_repell=n>=2))
    recovery=flight(f,0,0,0x3666,cursor=1)
    # flight(-1) retains the cycle cursor after its 16th advance at wake46.
    recovery[0]['pose']=recovery[0]['collision']=cycle[0]
    recovery[0]['no_repell']=True
    recovery[0]['ground_origin']=True
    hold+=recovery
    targets=[]
    for v in sources:
        cycle_v=v.animation(32,part=1)
        assert 6<=len(cycle_v)<=9
        targets.append([dict(pose=0x7fff if n==0 else cycle_v[((n-1)//3)%len(cycle_v)],
            smack=n>0 and n%8==0,release=n==49) for n in range(50)])
    return dict(programs=[dict(name='miss',fields=miss,landing=120,flags=64),
        dict(name='block',fields=block,landing=120,flags=2|32),
        dict(name='capture',fields=hold,landing=0,flags=8|16|32|64)],targets=targets,
        poses=list(dict.fromkeys(p for rows in (miss,block,hold) for r in rows for p in (r['pose'],r['collision']) if p!=KEEP)))


def export(out,bike,sources,maps,allocate):
    import json
    from source_geometry import strike_geometry
    rules=[];owner=maps[3]
    for p in bike['programs']:
        data=[]
        for r in p['fields']:
            picture=KEEP if r['pose']==KEEP else owner[r['pose']]
            collision=KEEP if r['collision']==KEEP else owner[r['collision']]
            collision|=(0x8000 if r.get('vertical') else 0)|(0x1000 if r.get('no_repell') else 0)|(0x4000 if r.get('ground_origin') else 0)
            flags=(0x1000 if r.get('active') else 0)|(0x2000 if r.get('fall') else 0)
            y,post=r['y'],r['post_y']
            data.append(struct.pack('<HihHhHH',picture|flags,r['vx'],y//65536,y&65535,post//65536,post&65535,collision))
        data.append(struct.pack('<HihHhHH',0x8000,0,0,0,0,0,0))
        rules.append((allocate(b''.join(data)),len(data),p['landing'],p['flags'],67))
    directory=allocate(b''.join(struct.pack('<IBBBB',*r) for r in rules))
    targets=[]
    for j,rows in enumerate(bike['targets']):
        payload=b''.join(struct.pack('<HHihHB',0,0x7fff if r['pose']==0x7fff else maps[j][r['pose']],0,0,0,
            (1 if r['smack'] else 0)|(32 if r['release'] else 0)) for r in rows)
        targets.append((allocate(payload),0,255,0,255,0,255,0,49))
    target_dir=allocate(b''.join(struct.pack('<II7B',*r) for r in targets))
    strike=allocate(struct.pack('<hhb7B',*strike_geometry((66,16,65,42),1,128|57,0),20,2))
    (out/'psx_liu_bike_assets.h').write_text('#pragma once\n'+f'#define PSX_LIU_BIKE_RULES {directory}UL\n#define PSX_LIU_BIKE_TARGETS {target_dir}UL\n#define PSX_LIU_BIKE_STRIKE {strike}UL\n')
    (out/'liu-bike.json').write_text(json.dumps(dict(verify(sources[3].executable),rules=rules,targets=targets),indent=2)+'\n')
