"""Verify original recovery animations, intrinsic motion and queued input windows."""
import argparse,hashlib,json,subprocess,pickle,struct
from pathlib import Path
from build_samsho4 import ROSTER
ROOT=Path(__file__).resolve().parents[1]
def main():
    p=argparse.ArgumentParser(description=__doc__);p.add_argument('--output',type=Path,required=True);p.add_argument('--preview',action='store_true');args=p.parse_args();out=args.output.resolve()
    exe=out/'test-recovery'
    subprocess.run(['gcc','-O2','-std=gnu99','-fpack-struct=1','-ffunction-sections','-fdata-sections','-DSAMSHO4_BUILD=1','-I'+str(out),str(ROOT/'tools/test_samsho4_recovery.c'),'-Wl,--gc-sections','-o',str(exe)],check=True)
    exp,_,_=pickle.load(open(out/'fighter-export.checkpoint.pkl','rb'))
    def turn_fields(identity):
        first,count=exp.clips[exp.profiles[identity][0]+exp.turn_lookup[identity]]
        data=exp.frames[first*41:(first+count)*41]
        return [(struct.unpack_from('<H',data,n+1)[0],data[n+3],struct.unpack_from('<b',data,n+4)[0]) for n in range(0,len(data),41) for _ in range(data[n])]
    references=json.loads((out/'recovery-reference.json').read_text());cases=[];vectors=0;turns=0
    for identity,(name,_) in enumerate(ROSTER):
        for side,proofs in enumerate(references[name]):
            early=proofs[0]['early_check_age'];last=early+61
            for port in range(2):
                for face in range(2):
                    for kind,proof in enumerate(proofs):
                        expected=[(pose,height,dx) for duration,pose,height,dx in zip(proof['durations'],proof['poses'],proof['heights'],proof['dx']) for _ in range(duration)]
                        for mode in (1,2):
                            actual=json.loads(subprocess.check_output([str(exe),*map(str,(identity,side,port,face,kind,0,0,mode))],text=True))
                            final=320+sum((-dx if face else dx) for _,_,dx in expected[1:])
                            opponent=(280 if face else 360) if mode==2 else (180 if face else 460)
                            turn_age=len(expected)
                            if bool(final>opponent)!=bool(face):expected+=turn_fields(identity)
                            assert [tuple(row[:3]) for row in actual]==expected,(name,side,port,face,kind,'ROM animation')
                            position=320;facing=face;opponent=(280 if face else 360) if mode==2 else (180 if face else 460)
                            for tick,(pose,height,dx) in enumerate(expected):
                                if tick in proof['turn_events'] or tick==turn_age and len(expected)>turn_age:facing=position>opponent;turns+=facing!=face
                                if tick:position+=-dx if facing else dx
                                # The first exported field has no movement.
                                assert actual[tick][3:]==[facing,position],(name,side,kind,tick,actual[tick],[facing,position])
                            vectors+=len(actual)
                    for kind in range(9):
                        for age,hold in ((1,80),(1,1),(early,1),(early+1,1),(early+2,1),(12,1),(last,1),(last+1,1),(last+2,1)):
                            choice=kind if kind<3 else 0 if kind==3 else None
                            eligible=[t for t in range(age,age+hold) if (t==early or early+2<=t<=last) and (choice in (1,2) or t!=early)] if choice is not None else []
                            onset=eligible[0]+1 if eligible else early+63
                            clip=proofs[choice]['clip'] if eligible else proofs[3]['clip']
                            if kind==4:
                                from check_samsho4_healing import model
                                onset,_,locked,_,_=model(early,age,hold,0,252)
                                clip=proofs[0 if locked else 3]['clip']
                            for behind in range(2):
                                c=json.loads(subprocess.check_output([str(exe),*map(str,(identity,side,port,face,kind,age,hold,0,behind))],text=True))
                                assert c['rise_age']==onset and c['clip']==clip and c['final_state']==0 and not c['pending'],(c,onset,clip,behind)
                                c['hit_from_behind']=behind;cases.append(c)
    result=dict(passed=True,cases=cases,exact_rom_animation_fields=vectors,live_turn_checks=turns,rom_sha256=None if args.preview else hashlib.sha256((out/'SAMSHO4.uze').read_bytes()).hexdigest())
    (out/('recovery-native-preview.json' if args.preview else 'recovery-native-checks.json')).write_text(json.dumps(result,indent=2)+'\n')
    print('Verified',len(cases),'recovery inputs and',vectors,'ROM animation fields')
if __name__=='__main__':main()
