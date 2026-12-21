#!/usr/bin/env python3
"""Reduce captured SPC notes to three protected tones, shared tone 5, and noise.

Offline NumPy is needed only to rebuild instruments. Normal release builds
consume the generated sequences/instrument JSON, with no SPC emulator needed.
"""
from pathlib import Path
import argparse,bisect
from collections import Counter,defaultdict
import json,math
from analyze_spc import R,trace
from spc_samples import fit
from build_music import encode_events,pc,cc,note,marker
from build_midi_audio import RATE,STOCK_STEPS
from statistics import median

# Loop periods are measured from the BRR spectra, including strong harmonics.
# Names identify the bank, not a General MIDI instrument approximation.
INSTRUMENTS={
 'sine':('06a Bombing Melee',0,32),
 'bass':('04 Pre-Battle Preparations',2,160),
 'bomb':('06a Bombing Melee',1,168),
 'guitar':('07a Extreme Chaos',0,896/21),
 'bell':('09 Trophy',0,24),
 'extreme':('07a Extreme Chaos',1,16),
 'extremebass':('07a Extreme Chaos',2,96),
 'winner':('10b The Winner!',0,800/18),
 'setup':('04 Pre-Battle Preparations',9,288),
 'titlebass':('03 Bomberman is Back!',2,240),
 'titlelead':('03 Bomberman is Back!',3,480/18),
 'titlechord':('03 Bomberman is Back!',4,32),
}
TRACKS={
 'TITLE':('03 Bomberman is Back!',{0:'bell',1:'sine',2:'titlebass',3:'titlelead',4:'titlechord'},22,False),
 'SETUP':('04 Pre-Battle Preparations',{0:'setup_pluck',1:'sine',2:'bass',9:'setup'},47.952,True),
 'STAGE':('06a Bombing Melee',{0:'sine',1:'bomb',2:'melee_bass',10:'guitar',11:'melee_bell'},None,True),
 'STAGE_CRITICAL':('06b Bombing Melee (Critical)',{0:'sine',1:'bomb',2:'melee_bass',10:'guitar',11:'melee_bell'},62.916,True),
 'STAGE_ALT':('07a Extreme Chaos',{0:'guitar',1:'extreme',2:'extremebass'},62.416,True),
 'STAGE_ALT_CRITICAL':('07b Extreme Chaos (Critical)',{0:'guitar',1:'extreme',2:'extremebass'},None,True),
 'DRAW':('08 Bad Luck',{0:'sine',1:'bass'},4.5,False),
 'TROPHY':('09 Trophy',{0:'bell'},4.5,False),
 'MATCHWIN':('10b The Winner!',{0:'winner',1:'sine',2:'bass'},11.076,True),
}
LEAD_INSTRUMENTS={
 'TITLE':('titlelead','bell','sine'), 'SETUP':('setup_pluck','sine'),
 'STAGE':('sine','guitar','melee_bell','bomb','melee_bass'), 'STAGE_CRITICAL':('sine','guitar','melee_bell','bomb','melee_bass'),
 'STAGE_ALT':('extreme','guitar'), 'STAGE_ALT_CRITICAL':('extreme','guitar'),
 'DRAW':('sine',), 'TROPHY':('bell',), 'MATCHWIN':('winner',),
}
TONE_CHANNELS=(0,1,2,4)
ROLE_GAIN=(1.05,.62,.85,.46)
ALT_DRUMS={3:47,4:48,5:49,6:50} # kick, snare, closed hat, cymbal
MELEE_DRUMS={3:47,4:48,5:49,6:50,7:18,8:22,9:18}

def alternate_slides(song,notes,offs,duration):
    """Identify the melody's captured intra-note bends, not its accompaniment."""
    regs=list((R/'data/music/spc'/f'{song}.spc').read_bytes()[0x10100:0x10180])
    times=[];pitches=[]
    for line in(R/'tools/spc_traces'/f'{song}.csv').open():
        tick,reg,value=map(int,line.split(','))
        if reg>=128:continue
        regs[reg]=value
        if reg in(0x42,0x43):
            times.append(tick/1024000)
            pitches.append(regs[0x42]+((regs[0x43]&63)<<8))
    result={}
    for i,(t,ch,src,pitch,vol)in enumerate(notes):
        if src!=1 or ch!=4 or t>=duration:continue
        stop=min([n[0]for n in notes[i+1:]if n[1]==ch]+[at for at,c in offs if c==ch and at>t+.01]+[duration])
        if stop-t<.22:continue
        curve=[]
        for frame in range(max(0,int((stop-t-.02)*60))):
            at=t+.008+frame/60
            # Low/high DSP writes occur separately; median samples avoid an
            # instantaneous hybrid word between those writes.
            values=[pitches[max(0,bisect.bisect_right(times,at+delta)-1)]for delta in(-.001,0,.001)]
            curve.append(median(values))
        if len(curve)<5:continue
        semitones=round(12*math.log2(median(curve[-3:])/pitch))
        if abs(semitones)!=2:continue
        result[i]={'source_frame':round(t*60),'semitones':semitones,
                   'frames':17 if 'Critical'not in song else 15}
    return result

def balance_mix(events,settings):
    """Apply song-local note velocities without changing timing or FX patches."""
    result=[];programs={}
    for frame,payload in events:
        if payload[0]&0xf0==0xc0:programs[payload[0]&15]=payload[1]
        if payload[0]&0xf0==0x90 and payload[2]:
            channel=payload[0]&15
            role='lead' if channel==0 else 'drum' if channel==3 else 'backing'
            gain=settings.get(role+'_gain',1.)
            if channel==1:gain=settings.get('harmony_gain',gain)
            if channel==4:gain=settings.get('support_gain',gain)
            velocity=max(1,min(127,round(payload[2]*gain)))
            # A source instrument can move between tonal roles. Follow its
            # patch during a phrase instead of raising the whole bass voice.
            for passage in settings.get('passages',[]):
                if (passage['start_frame']<=frame<passage['end_frame']
                    and channel in passage['channels']
                    and programs.get(channel)in passage['patches']):
                    velocity=max(1,min(127,round(velocity*passage['gain'])))
            payload=note(channel,payload[1],velocity)
        result.append((frame,payload))
    return result

def let_patches_ring(events, patches):
    """Percussive tones finish their own envelope instead of hard key-offs.

    Keep initial track resets and every subsequent note-on. A new note can
    still retrigger the same oscillator, without changing the AVR player.
    """
    programs={};result=[];omitted=0
    for frame,payload in events:
        status=payload[0];channel=status&15
        if status&0xf0==0xc0:programs[channel]=payload[1]
        if (status&0xf0==0x90 and not payload[2]
            and frame and programs.get(channel)in patches):
            omitted+=1
            continue
        result.append((frame,payload))
    return result,omitted

def shorten_trophy_ending(events):
    """Bound each final chord tone to three fields; drop the silent song tail.

    Keep this local to the trophy sequence: its bell patch is shared by other
    arrangements. Explicit note-offs also stop a held note independently of
    the patch's envelope or its much later PATCH_END.
    """
    last_on={ch:max((frame for frame,p in events
                    if p[0]==(0x90|ch) and p[2]),default=None)
             for ch in TONE_CHANNELS}
    cut={ch:min([frame+3]+[at for at,p in events
                if p[0]==(0x90|ch) and not p[2] and at>=frame])
         for ch,frame in last_on.items()if frame is not None}
    result=[(frame,p)for frame,p in events
            if not(p[0]&0xf0==0x90 and not p[2]
                   and (p[0]&15)in cut and frame>=last_on[p[0]&15])]
    for ch,frame in cut.items():result.append((frame,note(ch,60,0)))
    end=max(cut.values())+4
    assert all(frame<end for frame,_ in result)
    return result,end

def repeat_period(notes,mapping):
    # Ignore voice rotation, detune and percussion when matching loop starts.
    seq=[]
    for t,ch,src,pitch,vol in notes:
        if src in mapping and pitch and vol>=12:
            key=round(12*math.log2(pitch))
            seq.append((t,(src,key)))
    pattern=[x[1] for x in seq[:40]]
    matches=[]
    for i in range(40,len(seq)-40):
        if seq[i][0]>20 and [x[1] for x in seq[i:i+40]]==pattern:
            matches.append(seq[i][0]-seq[0][0])
    if not matches: raise ValueError('No original loop found')
    return matches[0]

def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--tracks',nargs='+',choices=TRACKS,default=list(TRACKS))
    args=parser.parse_args()
    instruments={}
    for name,(song,src,period) in INSTRUMENTS.items():
        spc=(R/'data/music/spc'/f'{song}.spc').read_bytes()
        instruments[name]=fit(spc,src,period,wrap_single_cycle=name=='sine')
    (R/'data/music/spc_instruments.json').write_text(json.dumps(instruments,indent=2))
    patch={name:27+i for i,name in enumerate(INSTRUMENTS)}
    melee=json.loads((R/'data/music/bombing_melee_instruments.json').read_text())
    instruments['melee_bass']={'period':melee['bass_period']}
    patch['melee_bass']=52
    instruments['melee_bell']={'period':24}
    patch['melee_bell']=54
    # SETUP sample 0 is a pitched, non-looping pluck, not a drum. Its
    # fundamental is 32 kHz / 42; upper harmonics dominate its early attack.
    instruments['setup_pluck']={'period':42}
    patch['setup_pluck']=61
    dest=R/'data/music/sequences'; dest.mkdir(exist_ok=True)
    report=json.loads((dest/'manifest.json').read_text())if set(args.tracks)!=set(TRACKS)else{}
    mix_path=R/'data/music/midi_mix_levels.json'
    mix=json.loads(mix_path.read_text())['tracks']if mix_path.exists()else{}
    tuning_path=R/'data/music/menu_title_tuning.json'
    tuning=json.loads(tuning_path.read_text())if tuning_path.exists()else{}
    for label,(song,mapping,duration,loop) in TRACKS.items():
        if label not in args.tracks:continue
        standard=label in('STAGE','STAGE_CRITICAL')
        drum_map=MELEE_DRUMS if standard else ALT_DRUMS if label.startswith('STAGE_ALT')else{}
        spc,notes,offs=trace(R/'tools/spc_traces'/f'{song}.csv')
        if duration is None: duration=repeat_period(notes,mapping)
        slides=alternate_slides(song,notes,offs,duration)if label.startswith('STAGE_ALT')else{}
        end=round(duration*60); changes=defaultdict(list);pitch_errors={'previous':[],'current':[]}
        drum_sources=Counter();drum_selected=Counter();drum_collisions=0
        # Each SPC channel can rotate between instruments. Keep the original
        # lifetime until KOFF or its next key-on, then reduce simultaneous tones.
        for i,(t,ch,src,pitch,vol) in enumerate(notes):
            if t>=duration: break
            frame=round(t*60)
            if src in mapping and pitch and vol:
                period=instruments[mapping[src]]['period']
                freq=32000*pitch/(4096*period)
                tuned=label in tuning.get('tracks',{})
                source_key=max(0 if tuned else 24,min(126 if tuned else 108,round(69+12*math.log2(freq/440))))
                if tuned:
                    scale=tuning['tracks'][label][mapping[src]]
                    def native_hz(n):return (STOCK_STEPS[n]*scale//256)*tuning['cpu_hz']/(tuning['scanline_cycles']*65536)
                    key=min(range(127),key=lambda n:abs(math.log2(native_hz(n)/freq)))
                    current_hz=native_hz(key)
                else:
                    key=min(range(24,109),key=lambda n:abs(math.log2(STOCK_STEPS[n]*RATE/65536/freq)))
                    current_hz=STOCK_STEPS[key]*RATE/65536
                pitch_errors['previous'].append(abs(1200*math.log2(STOCK_STEPS[source_key]*RATE/65536/freq)))
                pitch_errors['current'].append(abs(1200*math.log2(current_hz/freq)))
                # Keep source accents until the final role gain. The old
                # 1.8x pre-gain clipped most source notes to the same velocity.
                # Keep source-note grouping separate from playback quantization:
                # detuned unisons must not consume two hardware voices merely
                # because they straddle the corrected tuning boundary.
                playback_patch=patch[mapping[src]]
                if standard:
                    playback_patch=melee.get('playback_patches',{}).get(mapping[src],playback_patch)
                if label.startswith('STAGE_ALT'):
                    if playback_patch==30:playback_patch=42
                    if i in slides:
                        playback_patch=(43 if slides[i]['semitones']>0 else 44)+(2 if label.endswith('CRITICAL')else 0)
                changes[frame].append((t,'on',ch,(i,key,patch[mapping[src]],vol,source_key,playback_patch,ch)))
                if label=='SETUP' and src==0:
                    # A one-shot sample ends without a DSP KOFF. Do not keep
                    # its silent tail in the allocator until the next key-on.
                    stop=t+4928*4096/(pitch*32000)
                    if stop<duration:changes[round(stop*60)].append((stop,'sample_end',ch,i))
            else:
                changes[frame].append((t,'off',ch,None))
                if pitch and (vol>=12 or (src in drum_map and vol)):
                    # Kick/snare/hat retain the SPC hit timing and accent.
                    length=0
                    from analyze_spc import samples
                    if src<32: length=samples(spc,src)[2]
                    if standard and src not in drum_map:continue # Invalid/unused sample-directory entries are not instruments.
                    drum=drum_map[src]if src in drum_map else 12 if length>=4500 else 14 if length>=2200 else 18
                    drum_sources[src]+=1
                    scale=mix.get(label,{}).get('drum_source_gain',{}).get(str(src),1.)
                    changes[frame].append((t,'drum',drum,min(100,round(vol*1.5*scale))))
        for t,ch in offs:
            if t<duration: changes[round(t*60)].append((t,'off',ch,None))
        active={}; output=[None]*4;programs=[None]*5
        events=[(0,cc(ch,100,0)) for ch in range(5)]
        events.extend((0,note(ch,60,0)) for ch in range(5))
        source_notes=0
        previous_selection=[None]*3
        early_replacements={'previous':[0,0,0],'held':[0,0,0,0]}
        lead_promotions=0; support_notes=0
        lead_patches=[patch[name] for name in LEAD_INSTRUMENTS[label]]
        reference_leads=[patch['sine']]if label=='SETUP'else lead_patches
        lead_peak=max((n[3] for items in changes.values() for _,op,_,n in items
                       if op=='on' and n[2] in reference_leads),default=96)
        song_gain=100/max(1,lead_peak*ROLE_GAIN[0])
        mix_gain=mix.get(label,{}).get('gain',1.)
        def lead_rank(n):
            if label=='SETUP' and n:
                # Voice 4 is the pluck's first statement; voices 1/0/2 are
                # progressively delayed copies. The sine's first voice is 0.
                if n[2]==61:return {4:0,1:2,0:3,2:4}[n[6]]
                if n[2]==27:return 0 if n[6]==0 else 1
            if standard and n and n[6]==2:return 0 # The SPC melody stays on voice 2 as its instrument changes.
            return (lead_patches.index(n[2])+(1 if standard else 0)) if n and n[2] in lead_patches else 99
        for frame,items in sorted(changes.items()):
            drums=[]
            for _,op,ch,data in sorted(items):
                if op=='on': active[ch]=data; source_notes+=1
                elif op=='off': active.pop(ch,None)
                elif op=='sample_end':
                    if ch in active and active[ch][0]==data:active.pop(ch)
                else: drums.append((ch,data))
            # Remove detuned unison doubling before spending a hardware voice.
            unique={}
            for n in active.values():
                k=(n[4],n[2])
                if k not in unique or (lead_rank(n)<lead_rank(unique[k])if label=='SETUP'else n[3]>unique[k][3]):unique[k]=n
            baseline_candidates=list(unique.values())
            # A detuned doubling may become louder mid-note. Keep the already
            # sounding member of that unison rather than retrigger its copy.
            for held in reversed(output[:2]):
                if held and held in active.values():
                    k=(held[4],held[2])
                    if label!='SETUP' or lead_rank(held)<=lead_rank(unique[k]):unique[k]=held
            candidates=list(unique.values())
            if standard:
                # The sampled bass is doubled one octave up in the source.
                # Keep its low voice and spend the fourth oscillator on details.
                basses=[n for n in candidates if n[2]==52]
                if basses:
                    low=min(basses,key=lambda n:n[4])
                    candidates=[n for n in candidates if n[2]!=52 or n==low]
            desired=[]
            if candidates:
                # Prioritize the original melody instrument, rather than a
                # higher accompaniment note. Preserve holds within that role.
                best=min(lead_rank(n) for n in candidates)
                eligible=[n for n in candidates if lead_rank(n)==best]
                lead=next((n for n in eligible if output[0] and n[0]==output[0][0]),None)
                lead=lead or max(eligible,key=lambda n:(n[4],n[3]))
                basses=[n for n in candidates if n!=lead]
                bass_patch=28 if label=='SETUP'else 52 if standard else None
                bass=min((n for n in basses if n[2]==bass_patch),key=lambda n:n[4],default=None)
                bass=bass or min(basses,key=lambda n:n[4],default=None)
                desired=[lead]
                available=[n for n in candidates if n!=lead and n!=bass]
                if label=='SETUP' and available:
                    # Preserve the keyboard rhythm alongside the two melody
                    # voices and bass. Delayed copies use any remaining slot.
                    keyboards=[n for n in available if n[2]==35]
                    rank=min(lead_rank(n) for n in available)
                    available_first=keyboards or [n for n in available if lead_rank(n)==rank]
                elif label=='TITLE' and available:
                    # The title has two independent melody instruments plus
                    # short sine fills. Protect these before chord doubling:
                    # loud, held chords otherwise discard almost every bell.
                    rank=min(lead_rank(n) for n in available)
                    available_first=[n for n in available if lead_rank(n)==rank]
                else: available_first=available
                harmony=next((n for n in available_first if output[1] and n[0]==output[1][0]),None)
                harmony=harmony or max(available_first,key=lambda n:(n[3],n[4]),default=None)
                remaining=[n for n in available if n!=harmony]
                if label in('TITLE','SETUP') and remaining:
                    rank=min(lead_rank(n) for n in remaining)
                    remaining=[n for n in remaining if lead_rank(n)==rank]
                supporting=next((n for n in remaining if output[3] and n[0]==output[3][0]),None)
                supporting=supporting or max(remaining,key=lambda n:(n[3],n[4]),default=None)
                desired.extend([harmony,bass,supporting])
            desired=(desired+[None]*4)[:4]
            # Compare premature voice changes with the former highest-note /
            # loudest-harmony selection using the same captured source notes.
            baseline=[None]*3
            if baseline_candidates:
                old_bass=min(baseline_candidates,key=lambda n:n[4])
                old_others=[n for n in baseline_candidates if n!=old_bass]
                old_lead=max(old_others or [old_bass],key=lambda n:(n[4],n[3]))
                old_harmony=max((n for n in baseline_candidates if n!=old_lead and n!=old_bass),
                                key=lambda n:(n[3],n[4]),default=None)
                baseline=[old_lead,old_harmony,old_bass if old_bass!=old_lead else None]
            for name,before,after in [('previous',previous_selection,baseline),('held',output,desired)]:
                for ch,(old,new) in enumerate(zip(before,after)):
                    if old and new!=old and old in active.values():
                        early_replacements[name][ch]+=1
                        if name=='held' and ch==0 and lead_rank(new)<lead_rank(old): lead_promotions+=1
            previous_selection=baseline
            for role,n in enumerate(desired):
                ch=TONE_CHANNELS[role]; old=output[role]
                if n==old: continue
                if n:
                    playback_patch=n[5]
                    if standard:
                        playback_patch=melee.get('channel_patches',{}).get(str(ch),{}).get(str(playback_patch),playback_patch)
                        if ch==1 and playback_patch==57:
                            playback_patch=melee.get('bell_glide_modes',{}).get(label,{}).get(str(n[0]),playback_patch)
                    old_patch=old[5]if old else None
                    if standard and old:
                        old_patch=melee.get('channel_patches',{}).get(str(ch),{}).get(str(old_patch),old_patch)
                        if ch==1 and old_patch==57:
                            old_patch=melee.get('bell_glide_modes',{}).get(label,{}).get(str(old[0]),old_patch)
                    if label=='SETUP':
                        # A rest does not reset the AVR program. Avoid sending
                        # an identical program again after every short gap.
                        if programs[ch]!=playback_patch:events.append((frame,pc(ch,playback_patch)))
                        programs[ch]=playback_patch
                    elif not old or playback_patch!=old_patch:events.append((frame,pc(ch,playback_patch)))
                    velocity=min(110 if role==0 else 96,max(24 if role==0 else 8,round(n[3]*ROLE_GAIN[role]*song_gain)))
                    velocity=max(1,round(velocity*mix_gain))
                    instrument=next(name for name in mapping.values()if patch[name]==n[2])
                    velocity=max(1,min(127,round(velocity*mix.get(label,{}).get('instrument_gain',{}).get(instrument,1.))))
                    events.append((frame,note(ch,n[1],velocity)))
                    if ch==4: support_notes+=1
                elif old: events.append((frame,note(ch,old[1],0)))
                output[role]=n
            if drums:
                drum_collisions+=len(drums)>1
                p,v=max(drums,key=lambda d:(d[1],-d[0]))
                levels={patch:max(v for drum,v in drums if drum==patch)for patch,_ in drums}
                if standard:
                    if 47 in levels and 48 in levels and min(levels[47],levels[48])>=.4*max(levels[47],levels[48]):
                        p=51
                    elif 48 in levels and 50 in levels:
                        p=53 # snare attack followed by open cymbal noise
                elif drum_map and {47,48}.issubset(levels):
                    p=51 # short kick transient followed by snare on the one noise voice
                drum_selected[p]+=1
                events.append((frame,note(3,p,v)))
        # encode_events bridges only genuine gaps exceeding a one-byte delta.
        if not loop:
            for ch in TONE_CHANNELS: events.append((end-1,note(ch,60,0)))
        source_end=end
        if label=='TROPHY':events,end=shorten_trophy_ending(events)
        balance={k:mix.get(label,{}).get(k,1.)for k in('lead_gain','backing_gain','drum_gain')}
        for key in('harmony_gain','support_gain','passages'):
            if key in mix.get(label,{}):balance[key]=mix[label][key]
        events=balance_mix(events,balance)
        events,ring_releases=let_patches_ring(events,melee.get('natural_decay_patches',[])if standard else[])
        data=encode_events(events,end,loop)
        (dest/f'{label}.DAT').write_bytes(data)
        report[label]={'source':song,'duration_frames':end,'loop':loop,'bytes':len(data),'source_tonal_notes':source_notes,
                       'early_voice_replacements':early_replacements,'lead_priority_promotions':lead_promotions,
                       'lead_instruments':LEAD_INSTRUMENTS[label],'channel5_notes':support_notes,
                       'source_accents_preserved':True,'role_gain':ROLE_GAIN,'song_gain':song_gain,'mix_gain':mix_gain,
                       'pitch_quantization_median_abs_cents':{k:median(v)for k,v in pitch_errors.items()},
                       'velocity_levels':sorted({payload[2] for _,payload in events if payload[0]&0xf0==0x90 and payload[2]})}
        if label=='TROPHY':
            report[label].update(source_duration_frames=source_end,final_note_max_frames=3)
        if label=='TITLE':
            report[label].update(protected_melody_samples=[0,1,3],chord_doubling_yields_to_melody=True)
        if label=='SETUP':
            report[label].update(primary_source_voices={'setup_pluck':4,'sine':0},
                                nonlooping_tonal_sample=0,nonlooping_sample_length=4928,
                                repeated_programs_omitted=True)
        if any(v!=1. for v in balance.values()):report[label]['balance']=balance
        if label.startswith('STAGE_ALT'):
            report[label]['pitch_slides']=list(slides.values())
        if drum_map:
            report[label]['percussion']={'source_samples':dict(drum_sources),'selected_patches':dict(drum_selected),'coincident_frames':drum_collisions,'source_mapping':drum_map,'combined_kick_snare':51,'voices':1}
        if standard:
            report[label]['melody_source_voice']=2
            report[label]['natural_decay_noteoffs_omitted']=ring_releases
        print(label,report[label])
    (dest/'manifest.json').write_text(json.dumps(report,indent=2))

if __name__=='__main__': main()
