"""Executed SNES air-guard trajectories and meter calls, plus ROM disassembly."""
import csv, hashlib, json, sys
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]; OUT=ROOT/'build/recovered-combat'
rom=ROOT/'assets/Street Fighter Alpha 2 (USA).sfc'; raw=rom.read_bytes()
proof={}; vectors=[]; cases=[]; calls=[]
def source(p):
    proof[str(p.relative_to(ROOT))]=hashlib.sha256(p.read_bytes()).hexdigest()
    return list(csv.reader(p.open()))
for char,name in enumerate(('ryu','ken')):
    rows=source(ROOT/f'build/reference-timing/airguard-meter-{name}/impact-steps.csv')
    case=None
    for row in rows:
        tick=int(row[0]); b=bytes.fromhex(row[2]); vy=int.from_bytes(b[52:54],'little',signed=True)
        height=int.from_bytes(b[76:78],'little')*256-int.from_bytes(b[11:14],'little')
        if b[5:8]==bytes([2,2,2]) and b[67]==255 and vy==222:
            case=len(cases); step=0; cases.append(dict(fighter=name,tick=tick,height=height))
        elif case is not None:
            if b[46] or (b[5]==2 and b[6]==0):case=None;continue
            step+=1
        if case is not None:
            vectors.append([case,char,step,max(0,height),vy,int(b[5]==2),b[33]])
            if not height:case=None
assert len(cases)==5 and len(vectors)>80,(len(cases),len(vectors))
for folder in ('airguard-meter-ryu','airguard-meter-ken','meter-hits-ryu','meter-guards-ken'):
    rows=source(ROOT/f'build/reference-timing/{folder}/meter-events.csv')
    for a,b in zip(rows[::2],rows[1::2]):
        assert a[1]=='c11129' and b[1]=='c111b6' and a[2]==b[2]
        obj=bytes.fromhex(a[6]); delta=int(a[3]); before=int(a[4]); after=int(b[4])
        if delta>=128:delta-=256
        if delta>0 and (obj[0x59] or obj[0x71]):delta=0
        if delta>0 and obj[0xed]:delta=max(1,delta//4)
        expected=max(0,min(48 if obj[0xed] else 144,before+delta))
        assert expected==after,(folder,a,b,expected)
        calls.append(dict(folder=folder,tick=int(a[0]),object=int(a[2]),caller=a[5],delta=int(a[3]),before=before,after=after))
sys.path.insert(0,str(ROOT/'tools/vendor/sfa2-nochip/mos65xx-python'))
from mos65xx import opcodes65816 as cpu
listing=[]
for start,end in [(0xc11129,0xc111b7),(0xc0aaa2,0xc0ab00),(0xc1dc49,0xc1dc62),(0xc1e3e8,0xc1e482),(0xc118a6,0xc118ca)]:
    for i in cpu.disassemble(raw[start&0x3fffff:end&0x3fffff],0,start,m=True,x=False):listing.append(f'{i.address:06X} {i.text}')
(OUT/'airguard-meter-disassembly.txt').write_text('\n'.join(listing)+'\n')
(OUT/'airguard-timing-vectors.txt').write_text('\n'.join(' '.join(map(str,v)) for v in vectors)+'\n')
proof[str(rom.relative_to(ROOT))]=hashlib.sha256(raw).hexdigest()
report=dict(passed=True,cases=cases,physics_snapshots=len(vectors),meter_calls=calls,source_sha256=proof,
    rules=dict(cap=144,level=48,normal_start=[0,1,2],fireball_start=4,uppercut_start=9,tatsu_start=6,air_tatsu_start=6,
        hit_owner='attack byte 15',block_owner='attack byte 15 >> 1',hit_victim=3,block_victim=0,
        recoil_vx=875,recoil_vy=222,recoil_gravity=-90,guard_animation_updates=20,exit_handler_updates=1),
    limitations=['Global hitstop remains shared; air guard adds the original victim-only initialization tick after the shared pause.',
        'Existing three-update jump landing adapter retained; full original landing-input handler is not imported.',
        'Custom-combo/alternate-mode meter modifiers and super spending are recovered in disassembly but not enabled in gameplay.'])
(OUT/'airguard-meter-recovery.json').write_text(json.dumps(report,indent=2)+'\n')
print('Air guard:',len(cases),'arcs,',len(vectors),'snapshots; meter:',len(calls),'verified calls')
