"""MKCOMBO state graphs from SCUS_94201, interpreted with UMK3 MKCOMBO.C.

The published checkout omits the assembly table definitions. Preserve the disc
provenance instead of inventing branches or assuming another revision's graph.
"""
import struct
from source_combat import check_executable,CHARACTERS,script
from source_geometry import strike_geometry

ELBOW_TABLE=0x80097a6c
KNEE_TABLE=0x80097ab8
STRIKE_TABLE=0x8009bfb8


def recover(exe,fighters):
    base=check_executable(exe)
    def get(a,fmt):return struct.unpack_from(fmt,exe,a-base+2048)
    checks={0x800761b4:0x24217ab8,0x800762cc:0x24217a6c,
            0x800763d0:0xa4430474,0x800763e8:0x2442fffd,
            0x800763f4:0x34040001,0x800764f0:0x2421bfb8,
            0x80076560:0x34040010,0x80076568:0x34040005,
            0x80076584:0x34040004}
    for a,v in checks.items():assert get(a,'<I')[0]==v,(hex(a),hex(get(a,'<I')[0]))
    actors=[];strike_indices=set()
    for char,f in zip(CHARACTERS,fighters):
        roots=[get(t+char*4,'<I')[0] for t in (ELBOW_TABLE,KNEE_TABLE)]
        nodes={};queue=list(roots)
        while queue:
            a=queue.pop(0)
            if a in nodes:continue
            assert 0x8009dd00<=a<0x8009e800
            t,attack,speed,retract,stk,pad,nxt=get(a,'<6HI')
            assert not pad and 4<=t&255<=24 and speed&255<=4 and 1<=speed>>8<=3
            assert attack!=0x1111 and stk&255 in (0,1,3,4,5,6,8)
            strike_indices.add(stk>>8)
            nodes[a]=dict(address=hex(a),time=t&255,last=bool(t&0x8000),attack=attack,
                speed=speed>>8,button=speed&15,retract=retract,strike_native=stk>>8,
                requirement=stk&255,next_address=nxt)
            if not t&0x8000:queue.append(a+16)
            if nxt&0x80000000:queue.append(nxt)
        ids={a:i for i,a in enumerate(nodes)}
        def expand(code,rate):
            ani,part=code>>8,(code&255)-1
            assert ani<0x80
            return script(f,ani,part,rate)
        def flatten(events):
            out=[];pending=0
            for pose,ticks,dx,flip in events:
                pending+=dx
                for n in range(ticks):out.append((pose,pending if n==0 else 0,flip));pending=0
            assert not pending
            return out
        result=[]
        for a,n in nodes.items():
            startup_events=expand(n['attack'],n['speed'])
            startup=flatten(startup_events);assert startup
            retract=flatten(expand(n['retract'],4));assert retract
            follow=n['next_address'];hold=startup_events[-1][0],0,startup_events[-1][3]
            miss=startup+[hold]*21+retract
            # COMB9 continues the attack cursor after its END; it does not
            # seek c_retr on a terminal hit. This distinction matters for Kano.
            hit=startup if follow&0x80000000 else startup+[hold]*follow+flatten(expand(n['attack']+1,4))
            assert all(0<len(s)<256 for s in (miss,hit,retract))
            n.update(id=ids[a],next=ids[follow] if follow&0x80000000 else 255,
                alternate=255 if n['last'] else ids[a+16],start=len(startup),
                streams=[miss,hit,retract],lengths=list(map(len,(miss,hit,retract))))
            result.append(n)
        actors.append(dict(character=char,roots=[ids[a] for a in roots],nodes=result))
    strikes=[];mapping={}
    for i in sorted(strike_indices):
        address=get(STRIKE_TABLE+i*4,'<I')[0];x,y,w,h,rx,dmg,flags=get(address,'<hhhhHHH')
        hit,block=rx>>8,rx&255
        assert hit in (16,17,18,19,20,21,22,23) and block in(15,18)
        mapping[i]=len(strikes)
        strikes.append(dict(native_index=i,address=hex(address),box=[x,y,w,h],flags=flags,
            reaction=hit,block_reaction=block,port_reaction=41 if hit==22 else 40+(hit-16 if hit<22 else 6),
            port_block=34 if block==18 else block,damage=dmg>>8,chip=dmg&255))
    for a in actors:
        for n in a['nodes']:n['strike']=mapping[n['strike_native']]
    return dict(authority='UMK3 MKCOMBO.C with supplied MK3 assembly tables',
        source=['MKCOMBO.C:do_elbow/do_knee/process_combo_table/combo_scan_a11/a9_combo_ani',
                'MKREACT.C:r_combo0..6/combo_airborn_hit/b_combo/b_combo_hard',
                'MKJOY.C:damage_to_him','MKSONY.C:button queue capture'],
        elbow_table=hex(ELBOW_TABLE),knee_table=hex(KNEE_TABLE),strike_table=hex(STRIKE_TABLE),
        fighters=actors,strikes=strikes,
        limitations='Assembly graph is recovered from the supplied MK3 executable; UMK3-only table edits cannot be verified from the incomplete checkout. Native CPU four-field choices and corner callbacks are implemented. Screen shake, combo HUD and full process-dispatch/timestamp-phase parity remain unfinished.')
