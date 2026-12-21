#!/usr/bin/env python3
"""Fit compact bell-only AVR pitch curves to completed SNES DSP pitch writes.

Run before build_spc_sequences.py. The four programs share one envelope and
wave; their byte ratios use the existing patch age, with no extra SRAM.
"""
from pathlib import Path
import bisect, copy, json, math
from collections import defaultdict
from analyze_spc import trace
from build_spc_sequences import TRACKS
from build_midi_audio import STOCK_STEPS, RATE
from music_format import events
ROOT=Path(__file__).resolve().parents[1]
CPU=28636360
ACTIVE_RATE=CPU/1820
FIELD_SECONDS=262/ACTIVE_RATE
PROGRAMS={'normal_long':57,'normal_short':58,'fast_long':59,'fast_short':60}


def source_curves(label):
    song=TRACKS[label][0]
    path=ROOT/'tools/spc_traces'/f'{song}.csv'
    spc,notes,_=trace(path)
    programs={}; selected=[]
    for event in events((ROOT/'data/music/sequences'/f'{label}.DAT').read_bytes()):
        p=event.payload;ch=p[0]&15
        if p[0]&240==192:programs[ch]=p[1]
        if p[0]==145 and p[2] and programs.get(ch)in PROGRAMS.values():selected.append((event.frame,p[1]))
    regs=list(spc[0x10100:0x10180]); writes=defaultdict(list)
    for line in path.open():
        tick,reg,value=map(int,line.split(','))
        if reg>=128:continue
        regs[reg]=value
        # This driver writes high then low. Ignore transient hybrid words.
        if reg%16==2:writes[reg//16].append((tick/1024000,regs[reg]+((regs[reg+1]&63)<<8)))
    result=[]
    for frame,key in selected:
        matches=[]
        for i,(t,ch,src,pitch,vol)in enumerate(notes):
            if src!=0 or not pitch or round(t*60)!=frame:continue
            hz=32000*pitch/(4096*32)
            nearest=min(range(24,109),key=lambda n:abs(math.log2(STOCK_STEPS[n]*RATE/65536/hz)))
            if nearest==key:matches.append((i,t,ch,pitch))
        assert len(matches)==1,(label,frame,key,matches)
        i,t,ch,pitch=matches[0]
        stop=next((n[0]-.002 for n in notes[i+1:]if n[1]==ch),t+.6)
        curve=[(0.,pitch)]
        for at,value in writes[ch]:
            if at<=t:continue
            if at>=stop:break
            assert value<=pitch*1.1,(label,frame,at-t,value)
            curve.append((at-t,max(value,pitch/2)))
            if value<=pitch/2:break
        assert curve[-1][1]==pitch/2,(label,frame,curve[-1])
        mode=('fast'if label.endswith('CRITICAL')else'normal')+('_short'if curve[-1][0]<.24 else'_long')
        result.append({'label':label,'source_index':i,'source_frame':frame,'key':key,'mode':mode,'pitch':pitch,'curve':curve})
    return result


def field_mean(curve,frame):
    start=frame*FIELD_SECONDS;end=start+FIELD_SECONDS
    cuts=[start]+[t for t,_ in curve if start<t<end]+[end]
    times=[t for t,_ in curve]
    return sum((b-a)*curve[bisect.bisect_right(times,a)-1][1]for a,b in zip(cuts,cuts[1:]))/FIELD_SECONDS


def main():
    rows=source_curves('STAGE')+source_curves('STAGE_CRITICAL')
    fitted={};report={'active_DAC_rate':ACTIVE_RATE,'field_seconds':FIELD_SECONDS,'phase_gap_samples':9,'modes':{}}
    for mode,program in PROGRAMS.items():
        notes=[n for n in rows if n['mode']==mode];assert notes
        length=math.ceil(max(n['curve'][-1][0]for n in notes)/FIELD_SECONDS)+1
        steps=[STOCK_STEPS[n['key']]for n in notes];ratios=[];errors=[]
        for frame in range(length):
            targets=[field_mean(n['curve'],frame)*32000/(4096*32)*65536/ACTIVE_RATE for n in notes]
            def cents(r):return [1200*math.log2(max(1,s*r//256)/target)for s,target in zip(steps,targets)]
            ratio=min(range(1,256),key=lambda r:sum(e*e for e in cents(r)))
            errors.extend(cents(ratio));steps=[s*ratio//256 for s in steps];ratios.append(ratio)
        fitted[str(program)]=ratios
        report['modes'][mode]={'program':program,'notes':len(notes),'ratios':ratios,'maximum_abs_cents':max(map(abs,errors)),
            'rms_cents':math.sqrt(sum(e*e for e in errors)/len(errors)),
            'settled_cents':[1200*math.log2(s/(n['pitch']/2*32000/(4096*32)*65536/ACTIVE_RATE))for n,s in zip(notes,steps)]}
    profile_path=ROOT/'data/music/bombing_melee_instruments.json'
    profile=json.loads(profile_path.read_text())
    # Preserve the actual deployed bell wave; metadata is the runtime authority.
    import re
    text=(ROOT/'data/patches.inc').read_text()
    current_wave=int(re.search(r'\{0,patch57,(\d+)\}',text)[1])
    for p in PROGRAMS.values():
        profile['patches'][str(p)]=copy.deepcopy(profile['patches']['57'])
        profile['patch_waves'][str(p)]=current_wave
        if p not in profile['compact_ends']:profile['compact_ends'].append(p)
    profile['patch_aliases']={str(p):57 for p in (58,59,60)}
    profile['natural_decay_patches']=list(PROGRAMS.values())
    profile['bell_pitch_curves']=fitted
    profile['bell_glide_modes']={label:{str(n['source_index']):PROGRAMS[n['mode']]for n in rows if n['label']==label}for label in('STAGE','STAGE_CRITICAL')}
    profile['opening_pitch']='SNES DSP curves, field-integrated pitch, bell-only blanking phase compensation; waveform and 84-field natural envelope unchanged.'
    profile_path.write_text(json.dumps(profile,indent=2)+'\n')
    inc='/* Generated by tools/build_bell_pitch.py; lengths/offsets then Q0.8 ratios. */\n'
    inc+='MidiBellModes:\n';offset=0
    for p in PROGRAMS.values():
        curve=fitted[str(p)];inc+=f'    .byte {len(curve)},{offset}\n';offset+=len(curve)
    inc+='MidiBellRatios:\n'
    for p in PROGRAMS.values():inc+='    .byte '+','.join(map(str,fitted[str(p)]))+'\n'
    (ROOT/'data/music/bell_pitch_curves.inc').write_text(inc)
    report['ratio_bytes']=offset;report['notes']=rows
    out=ROOT/'build/midi-bell-glide';out.mkdir(parents=True,exist_ok=True)
    (out/'pitch-fit.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items()if k!='notes'},indent=2))
if __name__=='__main__':main()
