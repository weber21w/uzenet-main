"""Original-controller special probes, reusing the port's recovery schedules.

These are attempts, not assumed successful profiles: the importer must match
actual original actor state and report rejected/unsupported attempts.
"""
from capture_next_specials import schedule,cases as next_cases,P,K,F,B,D,U
from capture_final_specials import plan as final_plan
from pathlib import Path
import json

def motion(dirs,button,start=126,step=2):
    result={start+n*step+j:d for n,d in enumerate(dirs) for j in range(step)}
    end=start+(len(dirs)-1)*step
    result.update({t:dirs[-1]|button for t in range(end,end+4)})
    return result

def plans(name):
    if name in ('birdie','akuma','zangief'):return [v for v in next_cases(name) if not v['super']]
    if name in ('adon','sakura'):return [v for v in final_plan(name) if not v['super']]
    result=[]
    def add(base,label,make):
        for s in range(3):result.append(dict(profile=base+s,name=label,strength=s,super=False,inputs=make(s)))
    if name in ('ryu','ken','dan'):
        for base,label,cmd in ((30,'hadouken','hadou'),(36 if name!='dan' else 33,'uppercut','shoryu'),(39 if name!='dan' else 36,'tatsu','tatsu')):
            add(base,label,lambda s,cmd=cmd:schedule(cmd,s))
        if name=='ken':add(87,'roll',lambda s:schedule('roll',s))
    elif name=='sagat':
        for base,label,dirs,buttons in ((30,'high-shot',[D,D|F,F],P),(33,'low-shot',[D,D|F,F],K),
            (36,'uppercut',[F,D,D|F],P),(39,'knee',[F,D,D|F],K)):
            add(base,label,lambda s,dirs=dirs,buttons=buttons:motion(dirs,buttons[s]))
    elif name in ('charlie','m-bison'):
        for base,label,charge,release,buttons in ((30,'horizontal-p',B,F,P),(36,'vertical-k',D,U,K)):
            add(base,label,lambda s,charge=charge,release=release,buttons=buttons:{**{t:charge for t in range(10,130)},**{t:release|(buttons[s] if t>=132 else 0) for t in range(130,136)}})
        if name=='m-bison':
            add(33,'scissors',lambda s:{**{t:B for t in range(10,130)},**{t:F|(K[s] if t>=132 else 0) for t in range(130,136)}})
            add(39,'reverse',lambda s:{**{t:D for t in range(10,130)},**{t:U|(P[s] if t>=132 else 0) for t in range(130,136)}})
            for move,label in enumerate(('teleport-forward-p','teleport-back-p','teleport-forward-k','teleport-back-k'),78):
                result.append(dict(profile=move,name=label,strength=2,super=False,inputs=schedule(label,2)))
    elif name=='chun-li':
        add(30,'hcf-p',lambda s:motion([B,D|B,D,D|F,F],P[s],step=2))
        add(39,'hcb-k',lambda s:motion([F,D|F,D,D|B,B],K[s],step=2))
        add(33,'lightning-legs',lambda s:{t:K[s] for t in range(80,102,2)})
        add(36,'up-k',lambda s:{**{t:D for t in range(10,130)},**{t:U|(K[s] if t>=132 else 0) for t in range(130,136)}})
    elif name=='guy':
        for base,label,dirs,buttons in ((30,'qcf-p',[D,D|F,F],P),(33,'qcf-k',[D,D|F,F],K),
                (36,'qcb-p',[D,D|B,B],P),(39,'qcb-k',[D,D|B,B],K)):
            add(base,label,lambda s,dirs=dirs,buttons=buttons:motion(dirs,buttons[s]))
    elif name=='dhalsim':
        add(30,'fire',lambda s:schedule('hadou',s))
        add(33,'flame',lambda s:schedule('red-hadou',s))
        add(36,'blast',lambda s:motion([F,D|F,D,D|B,B],K[s]))
        for move,label in enumerate(('teleport-forward-p','teleport-back-p','teleport-forward-k','teleport-back-k'),78):
            result.append(dict(profile=move,name=label,strength=2,super=False,inputs=schedule(label,2)))
    else:raise ValueError(name)
    return result

def custom_plans(name):
    result=[]
    for original in plans(name):
        inputs={int(t)+60:int(v) for t,v in original['inputs'].items()}
        if original['name']=='lightning-legs':
            inputs={t:K[original['strength']] for t in range(186,208,2)}
        if original['name']=='bullhorn':
            chord=(P[0]|P[1],P[0]|P[2],P[1]|P[2])[original['strength']]
            inputs={t:chord for t in range(186,226)}
        if original['name'].startswith('air-'):
            # Activate while already jumping; UP during grounded CC is ignored.
            prior=Path(__file__).resolve().parents[1]/'build/missing-mechanics/reference'/('custom-air-'+name)/'frames.bin'
            raw=prior.read_bytes();active=next(t for t in range(320) if raw[t*576+4+92])
            inputs={108+j:U for j in range(4)}
            inputs.update({int(t)+active+6-130:int(v) for t,v in original['inputs'].items() if int(t)>=126})
        for t in range(126,130):inputs[t]=inputs.get(t,0)|515
        result.append(dict(original,custom=True,inputs=inputs))
    # Probe tap-based followups using the same original controller patterns
    # used to recover the existing ordinary Sakura/Guy paths.
    if name=='sakura':
        for taps in (1,2,4,6):
            for strength in range(3):
                inputs=motion([D,D|F,F],P[strength],start=186,step=4)
                for tap in range(taps):
                    for t in range(202+tap*6,205+tap*6):inputs[t]=P[strength]
                inputs.update({t:515 for t in range(126,130)})
                result.append(dict(profile=30+strength,name='charge-'+str(taps),strength=strength,custom=True,inputs=inputs))
    if name=='guy':
        for start,buttons,base in (('qcf-k',K,33),('qcf-p',P,30)):
            for strength in range(3):
                inputs=motion([D,D|F,F],buttons[strength],start=186)
                inputs.update({t:buttons[strength] for t in range(214,218)})
                inputs.update({t:515 for t in range(126,130)})
                result.append(dict(profile=base+strength,name=start+'-followup',strength=strength,custom=True,inputs=inputs))
    if name in ('charlie','chun-li','m-bison'):
        probes=[(36,U,K)]
        if name!='chun-li':probes.append((30,F,P))
        if name=='m-bison':probes.extend(((33,F,K),(39,U,P)))
        for base,direction,buttons in probes:
            for short in (False,True):
                inputs={t:515 for t in range(126,130)}
                if short:inputs.update({t:B if direction==F else D for t in (184,185)})
                inputs.update({t:direction|buttons[0] for t in range(186,190)})
                result.append(dict(profile=base,name='short-charge-'+str(short),strength=0,custom=True,inputs=inputs))
    if name in ('ryu','ken'):
        prior=Path(__file__).resolve().parents[1]/'build/missing-mechanics/reference'/('custom-air-'+name)/'frames.bin'
        raw=prior.read_bytes();active=next(t for t in range(320) if raw[t*576+4+92])
        for strength in range(3):
            inputs={t:U for t in range(108,112)};inputs.update({t:515 for t in range(126,130)})
            inputs.update(motion([D,D|B,B],K[strength],start=active+2))
            result.append(dict(profile=72+strength,name='air-tatsu',strength=strength,custom=True,inputs=inputs))
    return result
