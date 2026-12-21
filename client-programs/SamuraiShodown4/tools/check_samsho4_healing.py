"""Check ROM healing cadence, release windows, costumes and life-up playback."""
import argparse,hashlib,json,pickle,subprocess
from pathlib import Path
from build_samsho4 import ROOT,ROSTER

def model(early,delay,hold,mode,hp):
    used=timer=0;locked=healed=False;pending_hp=pending_rise=False;fx=None;changes=[]
    for age in range(1,150):
        if pending_hp:
            hp=min(252,hp+1);changes.append((age,hp));pending_hp=False
        if pending_rise:return age,healed,locked,changes,fx
        if timer:
            timer-=1
            if timer==1:pending_rise=True
        active=delay<=age<delay+hold
        if not pending_rise and active and mode!=4 and (age==early or early+2<=age<early+62 or locked) and age!=early:
            if used<28:
                used+=1;locked=True;timer=3
                if mode==3 or mode==1 and age==delay or mode==2 and age%2==0:
                    pending_hp=True
                    if not healed:fx=age+1
                    healed=True
        if not locked and age==early+63:return age,False,False,changes,fx
    raise AssertionError('Healing did not end')

def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exe=out/'test-healing'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_healing.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    ref=json.loads((out/'healing-reference.json').read_text());recovery=json.loads((out/'recovery-reference.json').read_text());cases=[];vectors=0
    exp,_,_=pickle.load(open(out/'fighter-export.checkpoint.pkl','rb'))
    for identity,(name,_) in enumerate(ROSTER):
        for side in range(2):
            early=recovery[name][side][0]['early_check_age']
            inputs=[(d,h,m,219,0) for d in sorted({1,early,early+1,early+2,6,early+61,early+62}) for h in (1,10,80) for m in range(5)]
            inputs.extend((6,80,3,hp,b) for hp in (1,251,252) for b in (0,1))
            for port in range(2):
                for face in range(2):
                    for delay,hold,mode,hp,behind in inputs:
                        values=(identity,side,port,face,delay,hold,mode,hp,behind)
                        rows=json.loads(subprocess.check_output([str(exe),*map(str,values)],text=True))
                        onset,healed,locked,changes,fx=model(early,delay,hold,mode,hp)
                        actual_changes=[(b[0],b[2]) for a,b in zip(rows,rows[1:]) if a[2]!=b[2]]
                        expected_changes=[];last=hp
                        for t,h in changes:
                            if h!=last:expected_changes.append((t,h));last=h
                        rise=next(r for r in rows if r[1]==16)
                        wanted=ref[name][side]['clip'] if healed else recovery[name][side][0 if locked else 3]['clip']
                        assert rise[0]==onset and rise[3]==wanted,(values,'get-up',rise[:5],onset,wanted)
                        assert actual_changes==expected_changes,(values,'HP cadence',actual_changes,expected_changes)
                        assert rows[-1][1]==0,(values,'Did not finish')
                        if healed:
                            proof=ref[name][side];expected=[pose for d,pose in zip(proof['durations'],proof['poses']) for _ in range(d)]
                            actual=[r[4] for r in rows if r[1]==16 and r[3]==wanted]
                            assert actual==expected,(values,'Healed get-up animation');vectors+=len(actual)
                        for r in rows:
                            age=r[0];life=max(0,31-(age-fx)) if fx is not None and age>=fx else 0
                            assert r[8]==life,(values,age,'Effect lifetime',r[8],life)
                            if life:
                                a,b,x,y=exp.heal_fx[identity][31-life];pose=b if r[9] else a
                                dx=x+r[14]-(r[10]//2)
                                assert r[11:14]==[pose,-dx if r[9] else dx,y],(values,age,'Original life-up effect',r[11:14],[pose,dx,y])
                        cases.append(dict(fighter=name,side=side,port=port,face=face,delay=delay,hold=hold,mode=mode,hp=hp,behind=behind,rise=onset,healed=healed,healed_points=rows[-1][2]-hp))
        print('Verified healing',name,flush=True)
    result=dict(passed=True,cases=cases,exact_healed_getup_fields=vectors,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/('healing-native-preview.json' if args.preview else 'healing-native-checks.json')).write_text(json.dumps(result,indent=2)+'\n')
    print('Verified',len(cases),'healing input cases and',vectors,'original get-up fields')
if __name__=='__main__':main()
