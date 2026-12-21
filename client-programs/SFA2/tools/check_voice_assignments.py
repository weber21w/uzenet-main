"""Validate content-based voice assignments and their packed SPI lookups."""
import hashlib,json,os,wave
from pathlib import Path
R=Path(__file__).resolve().parents[1];O=Path(os.environ.get('SFA2_VOICE_ASSETS',R/'build/voice-fix'))
m=json.loads((O/'assets.json').read_text());pack=(O/'WALK.DAT').read_bytes()
roster=json.loads((R/'assets/fighters.json').read_text());e=json.loads((R/'assets/sfx/voice_evidence.json').read_text())
for row in e['matches']:row['matched_wav']=row['matched_wav'].replace('\\','/')
rom=(R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
assert hashlib.sha256(rom).hexdigest()==e['source_rom_sha256']
for row in e['matches']:
    assert row['rom_offset']>=0
    assert hashlib.sha256((R/row['matched_wav']).read_bytes()).hexdigest()==row['matched_sha256']
    a=row['rom_offset'];end=a
    while not rom[end]&1:end+=9
    assert hashlib.sha256(rom[a:end+9]).hexdigest()==row['brr_sha256']
checks=[('Gen','super','super.wav'),('M Bison','taunt','victory.wav'),
        ('M Bison','victory','super.wav'),('Rolento','fireball','PL0E.PAC_00007.wav'),
        ('Zangief','uppercut','PL10.PAC_00005.wav')]
checks.extend(tuple(v) for v in e.get('state_assignment_checks',[]))
verified=[]
for who,event,file in checks:
    i=next(i for i,f in enumerate(roster) if f['name']==who);j=m['audio_voice_events'].index(event)
    cid=m['audio_voice_ids'][i][j]
    if who in m.get('audio_omitted_fighters',[]):
        assert cid==255;continue
    assert cid!=255
    assert pack[m['audio_voice_offset']+i*len(m['audio_voice_events'])+j]==cid
    c=m['audio_sfx_clips'][cid];assert c['source'].endswith('/'+file)
    assert hashlib.sha256((R/c['source']).read_bytes()).hexdigest()==c['source_sha256']
    verified.append(dict(fighter=who,event=event,file=c['source'],runtime_id=cid))
for who,indices,voice in [('Rolento',range(30,33),0),('Zangief',range(72,75),1)]:
    i=next(i for i,f in enumerate(roster) if f['name']==who)
    # Registry field 1 is sequence bank, field 5 the action-directory offset.
    d=m['fighter_registry'][i];bank=d[1];attrs=d[5]
    for move in indices:assert pack[bank+attrs+move*6+2]==voice,(who,move,d)
assert m['asset_bytes']<m['audio_music_slot']
cue_checks=[]
for fighter,d in zip(roster,m['fighter_registry']):
    if not fighter.get('sequence'):continue
    actions=json.loads((R/f"assets/{fighter['sequence']}-actions.json").read_text())
    for move,action in enumerate(actions):
        actual=pack[d[1]+d[5]+move*6+3]
        assert bool(actual&16)==bool(action.get('voice_cues')),(fighter['name'],move)
        if not action.get('voice_cues'):continue
        assert pack[d[1]+d[5]+move*6+2]==255
        start=d[1]+d[5]+98*6+move*4
        expected=bytes(v for cue in action['voice_cues'] for v in (cue['age'],cue['event']))
        expected+=bytes([0,255])*(2-len(action['voice_cues']))
        assert pack[start:start+4]==expected
        cue_checks.append(dict(fighter=fighter['name'],move=move,cues=action['voice_cues']))
assert len(cue_checks)==9
assert not any(c['source']=='authored ascending chime' for c in m['audio_sfx_clips'])
assert sum(c['fighter']=='Misc' and c['source'].endswith('/super_level.wav') for c in m['audio_sfx_clips'])==1
voice_payloads={};voice_bytes=0
sequence_checks=[]
for c in m['audio_sfx_clips']:
    if c['fighter'] not in {f['name'] for f in roster}:continue
    assert c.get('event') is not None or c.get('events'),c['name']
    data=(R/'build/sfx'/(c.get('payload_name',c['name'])+'.ad2')).read_bytes()
    assert pack[c['offset']:c['offset']+c['bytes']]==data,c['name']
    assert len(data)==c['bytes'] and len(data)//2==c['pairs']
    assert data[:2]==bytes([c['first0'],c['first1']])
    if c['offset'] in voice_payloads:assert voice_payloads[c['offset']]==data
    voice_payloads[c['offset']]=data;voice_bytes+=len(data)
    if c.get('sequence_parts'):
        pcm=bytearray()
        catalog=json.loads((R/'build/sfx/manifest.json').read_text())
        for part in c['sequence_parts']:
            assert hashlib.sha256((R/part['source']).read_bytes()).hexdigest()==part['source_sha256']
            original=next(v for v in catalog['clips'] if v['fighter']==c['fighter'] and v['source_sha256']==part['source_sha256'])
            with wave.open(str(R/'build/sfx'/(original['name']+'-resampled.wav'))) as w:
                assert w.getframerate()==15180 and w.getnchannels()==w.getsampwidth()==1
                raw=w.readframes(w.getnframes())
            assert len(raw)==part['samples'] and part['start_sample']>=len(pcm)
            pcm.extend(bytes([128])*(part['start_sample']-len(pcm)));pcm.extend(raw)
        pcm.extend(bytes([128])*(-len(pcm)%8))
        assert hashlib.sha256(pcm).hexdigest()==c['sequence_pcm_sha256']
        from audio_codec import encode_precedent
        assert encode_precedent(pcm,2)==data
        sequence_checks.append(dict(fighter=c['fighter'],runtime_id=c['id'],parts=c['sequence_parts'],samples=len(pcm),bytes=len(data)))
z=next(v for v in sequence_checks if v['fighter']=='Zangief')
assert len(z['parts'])==2 and z['parts'][1]['start_sample']==11385
assert z['parts'][1]['source'].endswith('/PL10.PAC_00010.wav')
for fighter in m.get('audio_omitted_fighters',[]):
    assert not any(c['fighter']==fighter for c in m['audio_sfx_clips'])
for who,event in [('Chun-Li','hit1'),('M Bison','super')]:
    i=next(i for i,f in enumerate(roster) if f['name']==who)
    assert m['audio_voice_ids'][i][m['audio_voice_events'].index(event)]==255
report=dict(passed=True,assignments=verified,evidence_samples=len(e['matches']),
    animation_voice_cues=cue_checks,
    fixed_voice_sequences=sequence_checks,
    resident_asset_bytes=m['asset_bytes'],resident_margin=m['audio_music_slot']-m['asset_bytes'],
    shared_voice_payload_savings=voice_bytes-sum(len(v) for v in voice_payloads.values()),
    data_sha256=hashlib.sha256(pack).hexdigest(),remaining_work=e['pending'])
(O/'voice-assignment-checks.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report,indent=2))
