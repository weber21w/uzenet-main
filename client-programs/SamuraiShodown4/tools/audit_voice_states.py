"""Match voices from event-time SPC snapshots, including reused SRCN slots."""
import csv,hashlib,json,wave,sys
from pathlib import Path
import numpy as np
R=Path(__file__).resolve().parents[1];O=R/'build/voice-states'
scope={'__file__':str(R/'tools/audit_voice_samples.py')}
text=(R/'tools/audit_voice_samples.py').read_text();exec(compile(text.split('catalog=json.loads',1)[0],str(R/'tools/audit_voice_samples.py'),'exec'),scope)
decode=scope['decode'];readwav=scope['readwav'];resample=scope['resample'];features=scope['features'];correlate=scope['correlate']
names={f.get('key',f['name'].lower().replace(' ','-')):('MBison' if f['name']=='M Bison' else f['name']) for f in json.loads((R/'assets/fighters.json').read_text())}
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes();candidates={};cache={};rows=[]
logs=sorted(O.glob('*/*/events.csv'))
if len(sys.argv)>1:logs=[p for p in logs if any(v in p.parent.as_posix() for v in sys.argv[1:])]
for log in logs:
    who=log.parent.parent.name;mode=log.parent.name
    if who not in candidates:
        candidates[who]=[]
        for p in sorted((R/'assets/sfx'/names.get(who,who.capitalize())).glob('*.wav')):
            x,rate=readwav(p);v=resample(x,rate);candidates[who].append((p,v,features(v)))
    for record in csv.reader(log.open()):
        stage,tick,channel,src,pitch,hp0,hp1,state0,state1,pose0,pose1,file=record
        snap=(log.parent/file).read_bytes();ram=snap[256:65792];reg=snap[65792:65920];src=int(src);pitch=int(pitch)
        start=int.from_bytes(ram[reg[93]*256+src*4:reg[93]*256+src*4+2],'little')
        try:x,brr=decode(ram,start)
        except ValueError:continue
        rate=32000*pitch/4096
        if not rate or len(x)/rate<.06:continue
        digest=hashlib.sha256(brr).hexdigest();key=(who,digest,pitch)
        if key not in cache:
            sampled=resample(x,rate);feat=features(sampled)
            rank=sorted([(correlate(sampled,v),float(feat@f),str(p.relative_to(R))) for p,v,f in candidates[who]],reverse=True)
            cache[key]=dict(rom_offset=rom.find(brr),brr_sha256=digest,pitch=pitch,seconds=len(x)/rate,
                candidates=[dict(waveform_correlation=round(w,4),spectral_score=round(s,4),file=p) for w,s,p in rank[:4]])
            target=log.parent/(file+'.wav')
            with wave.open(str(target),'wb') as w:w.setparams((1,2,round(rate),len(x),'NONE','not compressed'));w.writeframes(np.clip(x*32768,-32768,32767).astype('<i2').tobytes())
        rows.append(dict(fighter=who,fixture=mode,stage=stage,tick=int(tick),channel=int(channel),srcn=src,hp=[int(hp0),int(hp1)],states=[int(state0),int(state1)],poses=[int(pose0),int(pose1)],snapshot=str((log.parent/file).relative_to(R)),**cache[key]))
(O/('rankings-targeted.json' if len(sys.argv)>1 else 'rankings.json')).write_text(json.dumps(rows,indent=2)+'\n')
for row in rows:
    c=row['candidates'][0] if row['candidates'] else {}
    print(row['fighter'],row['fixture'],row['stage'],row['tick'],row['hp'],row['states'],row['srcn'],row['rom_offset'],c,flush=True)
