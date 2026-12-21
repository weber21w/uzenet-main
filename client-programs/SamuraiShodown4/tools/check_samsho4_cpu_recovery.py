"""CPU recovery against raw ROM tables and executed SINGLE decision traces."""
import argparse,hashlib,json,subprocess,struct
from pathlib import Path
from samsho4_cpu_recovery import ROOT,ROSTER,Program

def source(rom,identity,seed,hp,opponent,clock,roll):
    selector=rom.read(0x2ab6d0+identity*32+seed*16,1)[0]
    if selector!=2:mood=selector&1
    else:
        thresholds=rom.read(0x2ab910+identity*8+seed*4,3)
        phase=sum(clock>=t for t in thresholds)
        gap=opponent-hp;entry=((hp-1)//32)*3+(1 if gap>10 else 2 if gap< -10 else 0)
        mood=rom.read(0x2ab9a0+identity*192+seed*96+phase*24+entry,1)[0]&1
    band=min(5,((max(0,clock-1))&0xf0)//16)
    rank=rom.read(0x2ac840+band*8+(hp-1)//32,1)[0]
    weights=rom.read(0x2acb40+rank*8,8)
    for bucket,weight in enumerate(weights):
        roll-=weight
        if roll<0:break
    fighters=rom.long(rom.long(0x321ec));row=rom.long(rom.long(fighters+identity*4)+mood*8)
    group=rom.read(row+32+bucket,1)[0]
    return mood,rom.read(0x2a0000+group*4,1)[0]-0xe0,bucket

def capture(path,rom,side):
    assert (path/'selector-rom.bin').read_bytes()==rom.read(0x48c1c,0x66),'Captured program differs from P ROM'
    data=(path/'fields.bin').read_bytes();assert len(data)==104*150*840,(path,len(data))
    cases=[]
    for case in range(1,105):
        rows=[]
        for field in range(150):
            pos=((case-1)*150+field)*840
            index,tick=struct.unpack_from('<HH',data,pos);assert (index,tick)==(case,field)
            actor=data[pos+4:pos+260];brain=data[pos+260:pos+324];control=data[pos+324:pos+836];inputs=data[pos+836:pos+840]
            rows.append((field,actor,brain,control,inputs))
        down=next(r[0] for r in rows if int.from_bytes(r[1][0x22:0x24],'big')==(0x67 if side else 0x65))
        row=rows[down+2];identity=(case-1)//8;bucket=(case-1)%8
        actor,brain,control=row[1:4];seed=int.from_bytes(brain[4:6],'big');mood=brain[0x13];command=brain[0xb]-0xe0
        # Re-read original pointers and opcode groups, independently of header.
        assert int.from_bytes(brain[16:18],'big')==0 and control[0x125]==control[0x3a]==(control[0xc]&1)==0,(case,'Non-default action/style/Rage/weapon context')
        fid=ROSTER[identity][1];fighters=rom.long(rom.long(0x321ec));table=rom.long(rom.long(fighters+fid*4)+mood*8)
        wanted=rom.read(0x2a0000+rom.read(table+32+bucket,1)[0]*4,1)[0]-0xe0
        assert command==wanted,(path,case,command,wanted)
        assert int.from_bytes(actor[0x22:0x24],'big')==(0x67 if side else 0x65),(case,'down side')
        predicted=source(rom,fid,seed,100,252,0x59,0)[0]
        assert mood==predicted,(path,case,'mood',mood,predicted,seed)
        state=lambda r:int.from_bytes(r[1][0x22:0x24],'big')
        rise=next(r for r in rows if state(r) in (0x69,0x6b,0x6d,0x6f,0x71,0x73,0x2e7,0x2e9))
        hp=lambda r:int.from_bytes(r[3][0x30:0x32],'big')
        heals=[(r[0]-down,hp(r)) for a,r in zip(rows,rows[1:]) if hp(a)!=hp(r) and r[0]<=rise[0]]
        assert heals==([(5+8*n,101+n) for n in range(4)] if command==4 else []),(path,case,'healing cadence',heals)
        cases.append(dict(case=case,fighter=ROSTER[identity][0],identity=identity,side=side,seed=seed,mood=mood,bucket=bucket,command=command,rise=rise[0]-down,down_start=down,rise_state=state(rise),heals=heals,interrupted=any(int.from_bytes(r[1][:4],'big') in (0x43b02,0x43b1c) for r in rows[down:rise[0]])))
    return dict(path=str(path),sha256=hashlib.sha256(data).hexdigest(),cases=cases)

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--captures',type=Path,default=ROOT/'build/parity-cpu-recovery');args=p.parse_args();out=args.output.resolve()
    exe=out/'test-cpu-recovery'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_cpu_recovery.c'),'-Wl,--gc-sections','-o',str(exe)+'.new'],check=True)
    Path(str(exe)+'.new').replace(exe)
    rom=Program();inputs=[];expected=[]
    clocks=range(100)
    # Every clock second and all HP/mood boundaries, including +/-10 HP ties.
    for identity,(_,fid) in enumerate(ROSTER):
        for seed in range(2):
            for hp in (1,32,33,64,65,96,97,128,129,160,192,224,252):
                for other in sorted({1,252,*[max(1,min(252,hp+d)) for d in (-11,-10,0,10,11)]}):
                    for seconds in clocks:
                        clock=seconds//10*16+seconds%10;roll=137
                        inputs.append((identity,seed,hp,other,clock,roll));expected.append(source(rom,fid,seed,hp,other,clock,roll)[:2])
    # Every byte of the weighted random draw for both live rank rows/moods.
    for identity,(_,fid) in enumerate(ROSTER):
        for seed in range(2):
            for hp,other,clock in ((100,252,0x59),(100,252,0x10),(33,33,0x09),(252,1,0x99)):
                for roll in range(256):
                    inputs.append((identity,seed,hp,other,clock,roll));expected.append(source(rom,fid,seed,hp,other,clock,roll)[:2])
    raw=subprocess.check_output([str(exe)],input=''.join(' '.join(map(str,r))+'\n' for r in inputs),text=True)
    result=[tuple(map(int,line.split())) for line in raw.splitlines()];assert result==expected,'ROM selector comparison failed'
    print('Verified',len(inputs),'clock/HP/personality/weighted-random vectors',flush=True)
    evidence=[capture(args.captures/'matrix-timed',rom,0),capture(args.captures/'matrix-alternate',rom,1)]
    simulations=[]
    for identity,(_,fid) in enumerate(ROSTER):
        for seed in range(2):
            # Cover every reachable action in each mood, both down sides/faces.
            draws={}
            for roll in range(256):draws.setdefault(source(rom,fid,seed,100,252,0x59,roll)[1],roll)
            for action,roll in draws.items():
                for side in range(2):
                    for face in range(2):
                        rows=json.loads(subprocess.check_output([str(exe),*map(str,(identity,side,face,seed,100,59,roll,0))],text=True))
                        rise=next(r for r in rows if r[1]==16)
                        assert rows[-1][1]==0 and rows[-1][2]==100+(4 if action==4 else 0),(identity,seed,action,side,face,rows[-1])
                        actual=[(b[0],b[2]) for a,b in zip(rows,rows[1:]) if a[2]!=b[2]]
                        assert actual==([(5+8*n,101+n) for n in range(4)] if action==4 else []),(identity,seed,action,actual)
                        source_case=next((r for proof in evidence for r in proof['cases'] if r['identity']==identity and r['side']==side and r['seed']==seed and r['command']==action and not r['interrupted']),None)
                        if source_case:assert rise[0]==source_case['rise'],(identity,action,side,'ROM timing',rise[0],source_case['rise'])
                        simulations.append(dict(fighter=ROSTER[identity][0],identity=identity,seed=seed,side=side,face=face,action=action,draw=roll,rise=rise[0],hp=rows[-1][2],source_timing=source_case is not None))
    for abort in (1,2):
        rows=json.loads(subprocess.check_output([str(exe),'1','0','1','0','100','59','40',str(abort)],text=True));assert rows[0][5]==0
    evidence_report=dict(passed=True,rom_sha256=rom.hashes,captures=evidence,method="Seed a flat downed state and each weighted bucket, then execute the original SINGLE CPU selector, input generator and recovery scripts. Preserve inherited hitstop markers; compare exact timing only on uninterrupted samples. Raw P-ROM weights are checked separately.")
    (out/'cpu-recovery-arcade-evidence.json').write_text(json.dumps(evidence_report,indent=2)+'\n')
    report=dict(passed=True,table_vectors=len(inputs),cases=simulations,arcade_cases=208,abort_checks=2,exact_arcade_timing_cases=sum(c['source_timing'] for c in simulations),rom_sha256=hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/'cpu-recovery-native-checks.json').write_text(json.dumps(report,indent=2)+'\n');print('Verified',len(simulations),'CPU recovery sequences and 208 executed arcade decisions',flush=True)
if __name__=='__main__':main()
