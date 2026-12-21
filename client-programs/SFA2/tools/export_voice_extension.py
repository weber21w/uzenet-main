"""Pack recovered voices in unused permanent SPI space, in the same archive.

No music, frame, rollback or dialogue buffer is borrowed. Stable runtime IDs
remain unchanged; new clips follow the existing descriptors. Boot and movie
preloads install identical bytes, including the expanded lookup directories.
"""
import argparse, hashlib, json, re, shutil, struct, subprocess
from pathlib import Path
from audio_codec import encode_precedent
from fmv_resident import refresh
from export_presentation import generate as presentation
from export_interactions import generate as interactions

R=Path(__file__).resolve().parents[1]
from voice_ids import EVENTS

def generate(out, meta):
    assert 'voice_extension' not in meta, 'Use the unextended asset checkpoint'
    payload=bytearray((out/'WALK.DAT').read_bytes())
    clips=list(meta['audio_sfx_clips']); rows=[list(r)+[255]*(len(EVENTS)-len(r)) for r in meta['audio_voice_ids']]
    roster=json.loads((R/'assets/fighters.json').read_text())
    catalog=json.loads((R/'assets/sfx/voice_catalog.json').read_text())
    # Explicitly unused ranges: after rollback, and between title-call music
    # and the VS background. They survive gameplay, menu and dialogue loads.
    presentation_bytes=len(presentation(out,meta['asset_bytes']+18*98*4))
    low_start=(meta['asset_bytes']+18*98*4+presentation_bytes+3)&~3
    # Lossless row-bound sharing leaves additional permanent space below the
    # music bank. Reserve the scene directory and map at its upper boundary.
    ranges=[(0x3f1000,0x400000),(3613160,0x380000),(low_start,2621440-1144)]
    banks=[bytearray()for _ in ranges]
    def allocate(raw):
        for i,(start,end) in enumerate(ranges):
            if start+len(banks[i])+len(raw)<=end:
                at=start+len(banks[i]);banks[i].extend(raw);return at
        raise ValueError('Recovered voices exceed permanent SPI capacity')
    new=[c for c in catalog['clips'] if c.get('resident_extension')]
    descriptor=allocate(bytes((len(clips)+len(new))*8))
    voice=allocate(bytes(18*len(EVENTS)))
    encoded=[]
    for c in new:
        paths=[R/c['source']]if c.get('source')else list((R/'assets/sfx'/c['fighter']).glob('*.wav'))
        source=next(p for p in paths if hashlib.sha256(p.read_bytes()).hexdigest()==c['source_sha256'])
        raw=subprocess.check_output(['ffmpeg','-v','error','-i',str(source),'-ac','1','-ar','15180','-f','u8','-'])
        raw+=bytes([128])*(-len(raw)%8);packed=encode_precedent(raw,2)
        assert 2<=len(packed)//2<=32767
        encoded.append((c,source,raw,packed))
    # Place whole clips across the three fixed permanent ranges. Stable IDs
    # remain in catalog order; only storage placement changes. Descending-size
    # backtracking avoids first-fit fragmentation without splitting samples.
    items=sorted(enumerate(encoded),key=lambda item:-len(item[1][3]))
    capacities=tuple(end-start-len(bank)for(start,end),bank in zip(ranges,banks))
    failed=set()
    def place(k,remaining):
        if k==len(items):return []
        key=(k,tuple(sorted(remaining)))
        if key in failed:return None
        size=len(items[k][1][3])
        for bank in sorted(range(len(ranges)),key=lambda i:remaining[i]):
            if remaining[bank]<size:continue
            rest=list(remaining);rest[bank]-=size
            found=place(k+1,tuple(rest))
            if found is not None:return [(items[k][0],bank)]+found
        failed.add(key);return None
    placement=place(0,capacities)
    if placement is None:raise ValueError('Recovered voices exceed permanent SPI capacity')
    addresses={}
    for index,bank in placement:
        addresses[index]=ranges[bank][0]+len(banks[bank]);banks[bank].extend(encoded[index][3])
    for index,(c,source,raw,packed)in enumerate(encoded):
        clip=dict(c,id=len(clips),name=c['fighter'].lower()+'-'+str(c['number']),
            source=str(source.relative_to(R)),offset=addresses[index],bytes=len(packed),
            pairs=len(packed)//2,first0=packed[0],first1=packed[1],samples=len(raw),seconds=len(raw)/15180)
        clips.append(clip)
        fighter=next(i for i,f in enumerate(roster) if f['name']==c['fighter'])
        for event in [v for v in [c['event'],*c.get('events',[])]if v is not None]:
            index=EVENTS.index(event);assert rows[fighter][index]==255,(c,event)
            rows[fighter][index]=clip['id']
        if c['event']=='victory' and rows[fighter][12]==255:rows[fighter][12]=clip['id']
    assert len(clips)<255
    banks[0][descriptor-ranges[0][0]:descriptor-ranges[0][0]+len(clips)*8]=b''.join(struct.pack('<IHBB',c['offset'],c['pairs'],c['first0'],c['first1']) for c in clips)
    banks[0][voice-ranges[0][0]:voice-ranges[0][0]+18*len(EVENTS)]=bytes(v for r in rows for v in r)
    # A single cue directory lets existing and recovered calls share the
    # original two-event format without relocating any packed fighter bank.
    cue=meta['asset_bytes']; low=bytearray(); patched=[]
    for i,fighter in enumerate(roster):
        key=fighter.get('key',fighter['name'].lower()); definition=meta['fighter_registry'][i]
        actions=json.loads((R/f'assets/{fighter["sequence"]}-actions.json').read_text()) if fighter['engine'] else []
        source=json.loads((R/f'assets/resources/combat/{fighter["sequence"]}.json').read_text()) if fighter['engine'] else None
        poses=json.loads((R/f'assets/resources/fighters/{key}/poses.json').read_text())
        for move in range(98):
            action=actions[move] if move<len(actions) else None
            entries=action.get('voice_cues',[]) if action else []
            assert len(entries)<=2
            record=bytearray()
            for entry in entries:
                first,count=source['profiles'][move];age=entry['age']
                assert 0<age<=count and entry['event']<len(EVENTS)
                pose=source['frames'][first+age-1][0]
                assert poses[pose]['source_original_pose']==entry['original_pose'],(key,move,entry)
                record.extend([age,entry['event']])
            low.extend(record+bytes([0,255])*(2-len(entries)))
            if action and definition[1]:
                at=definition[1]+definition[5]+move*6
                payload[at+2]=action['voice'];payload[at+3]=action['level']|(16 if entries else 0)
                if entries:patched.append(dict(fighter=key,move=move,cues=entries))
    (R/'fifo_display/voice_cue_data.h').write_text('/* Generated cue rows: 18 fighters, 98 actions, two {age,event} pairs.\n * AVR reads the resident SPI copy; native fixtures use these same bytes. */\n#ifndef __AVR__\nstatic const uint8_t sequence_voice_cues[]={'+','.join(map(str,low))+'};\n#endif\n')
    present=cue+len(low);low.extend(presentation(out,present,voice_clips=clips))
    assert cue+len(low)<=2621440, 'Low resident extension overlaps music'
    # Regenerate native fixtures from the same action resources. AVR bank
    # addresses remain unchanged; only their existing six-byte attrs changed.
    from export_fighter_registry import generate as registry
    registry(out,meta,meta['sagat_offset'],b'')
    interaction=int(re.search(r'#define INTERACTION_OFFSET (\d+)',(out/'interaction_assets.h').read_text())[1])
    raw=interactions(out,interaction)
    payload[interaction:interaction+len(raw)]=raw
    plan=[list(p) for p in meta['boot_plan']]
    new_banks=[]
    for start,raw in [(cue,low),*[(ranges[i][0],b) for i,b in enumerate(banks) if b]]:
        disk=len(payload);payload.extend(raw);plan.append([disk,start,len(raw)])
        new_banks.append(dict(disk=disk,slot=start,bytes=len(raw),sha256=hashlib.sha256(raw).hexdigest()))
    directory_bytes=meta['boot_plan_delta']+len(plan)*12
    old_slot=meta['dialogue_slot'];slot=0x3cf000+directory_bytes
    for p in plan:
        if p[1]==old_slot:p[1]=slot
    assert slot+684<=0x3cf800
    old=meta['archive_audio_directory'];prefix=payload[old:old+meta['boot_plan_delta']]
    directory=len(payload);payload.extend(prefix+b''.join(struct.pack('<III',*p) for p in plan))
    def defines(file, values):
        text=(out/file).read_text()
        for key,value in values.items():
            text,n=re.subn(r'(?m)^#define '+key+r' .*$',f'#define {key} {value}',text);assert n==1,key
        (out/file).write_text(text)
    defines('audio_assets.h',dict(AUDIO_DESCRIPTOR_OFFSET=f'{descriptor}UL',AUDIO_SFX_COUNT=len(clips),
        AUDIO_VOICE_OFFSET=f'{voice}UL',AUDIO_SFX_CLIPS='{'+','.join('{%dUL,%d,%d,%d}'%(c['offset'],c['pairs'],c['first0'],c['first1'])for c in clips)+'}',
        AUDIO_VOICE_CLIPS='{'+','.join('{'+','.join(map(str,r))+'}'for r in rows)+'}'))
    with (out/'audio_assets.h').open('a') as f:f.write(f'#define AUDIO_SEQUENCE_CUES_OFFSET {cue}UL\n')
    defines('archive_assets.h',dict(ARCHIVE_BYTES=f'{len(payload)}UL',ARCHIVE_AUDIO_DIRECTORY=f'{directory}UL',
        AUDIO_DIRECTORY_BYTES=directory_bytes,BOOT_PLAN_COUNT=len(plan),BOOT_BYTES=f'{sum(p[2]for p in plan)+directory_bytes}UL'))
    defines('dialogue_assets.h',dict(DIALOGUE_SLOT=f'{slot}UL',MENU_RANGE_SLOT=f'{slot+722}UL'))
    defines('fmv_assets.h',dict(BOOT_RESIDENT_BYTES=f'{sum(p[2]for p in plan[4:])}UL'))
    meta.update(audio_sfx_clips=clips,audio_sfx_bytes=sum(c['bytes'] for c in clips),audio_voice_ids=rows,audio_voice_events=EVENTS,audio_descriptor_offset=descriptor,audio_voice_offset=voice,
        archive_audio_directory=directory,boot_directory_bytes=directory_bytes,dialogue_slot=slot,
        audio_sequence_cues_offset=cue,presentation_offset=present,presentation_bytes=len(low)-18*98*4,
        boot_plan=plan,archive_bytes=len(payload),voice_extension=dict(banks=new_banks,clips=len(new),cues=patched))
    payload,report=refresh(payload,meta)
    (out/'WALK.DAT').unlink();(out/'WALK.DAT').write_bytes(payload)
    (out/'assets.json').write_text(json.dumps(meta,indent=2)+'\n')
    (out/'fmv-resident-checks.json').write_text(json.dumps(report,indent=2)+'\n')
    (out/'voice-extension-checks.json').write_text(json.dumps(dict(passed=True,clips=len(new),banks=new_banks,
        descriptors=len(clips),stable_existing_ids=True,global_cue_bytes=18*98*4,directory_bytes=directory_bytes,
        map_slot=slot,preload=report),indent=2)+'\n')
    return meta

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--base',type=Path,required=True);p.add_argument('--out',type=Path,required=True);a=p.parse_args()
    base=a.base.resolve();out=a.out.resolve();assert base!=out;out.mkdir(parents=True,exist_ok=True)
    for source in base.iterdir():
        if source.is_file() and (source.suffix in ('.h','.inc') or source.name in ('assets.json','roster-assets.json')):shutil.copyfile(source,out/source.name)
    target=out/'WALK.DAT'
    if target.exists() or target.is_symlink():target.unlink()
    target.symlink_to((base/'SFA2.DAT').resolve())
    m=generate(out,json.loads((out/'assets.json').read_text()))
    (out/'SFA2.DAT').unlink(missing_ok=True)
    (out/'SFA2.DAT').symlink_to('WALK.DAT')
    print(json.dumps(dict(archive_bytes=m['archive_bytes'],extension=m['voice_extension']['banks'])))
