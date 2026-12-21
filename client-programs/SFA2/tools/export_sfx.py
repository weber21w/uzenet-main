"""Convert PS1 WAVs, preserving original IDs across descriptive renames."""
import hashlib, html, json, math, subprocess, wave
from pathlib import Path
import numpy as np
from audio_codec import encode_precedent, decode_precedent

ROOT = Path(__file__).resolve().parents[1]
RATE = 15180

def export():
    out = ROOT / 'build/sfx'
    out.mkdir(parents=True, exist_ok=True)
    catalog=json.loads((ROOT/'assets/sfx/voice_catalog.json').read_text())
    identities={(c['fighter'],c['source_sha256']):c['number'] for c in catalog['clips']}
    assignments={(c['fighter'],c['source_sha256']):c for c in catalog['clips']}
    clips = []
    for fighter in [f['name'] for f in json.loads((ROOT/'assets/fighters.json').read_text())]:
        paths = sorted((ROOT / 'assets/sfx' / ('MBison' if fighter=='M Bison' else fighter)).glob('*.wav'))
        if not paths:
            definitions=json.loads((ROOT/'assets/fighters.json').read_text())
            if next(f for f in definitions if f['name']==fighter).get('voice_optional'):continue
            raise FileNotFoundError(f'No WAVs for {fighter}')
        identified=[];seen={}
        for path in paths:
            digest=hashlib.sha256(path.read_bytes()).hexdigest()
            key=(fighter,digest)
            if key not in identities:raise ValueError(f'Unregistered SFX content: {path}; add its stable ID to voice_catalog.json')
            number=identities[key]
            previous=seen.get(number)
            # Some labeled copies coexist with their numbered originals.
            if previous is None or (previous.stem.startswith('PL') and not path.stem.startswith('PL')):seen[number]=path
        identified=list(seen.items())
        assert len({n for n,_ in identified})==len(identified),f'Duplicate SFX identity for {fighter}'
        for number,path in sorted(identified):
            digest=hashlib.sha256(path.read_bytes()).hexdigest()
            assignment=assignments[(fighter,digest)]
            name = f'{fighter.lower()}-{number:02d}'
            with wave.open(str(path)) as source:
                source_rate = source.getframerate()
                seconds = source.getnframes() / source_rate
            raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', str(path),
                '-ac', '1', '-ar', str(RATE), '-f', 'u8', '-'])
            # A mixer pair is eight samples. Encode padding as silence rather
            # than appending zero compressed bytes (which would not be silence).
            raw += bytes([128]) * (-len(raw) % 8)
            packed = encode_precedent(raw, 2)
            assert 2 <= len(packed)//2 and len(packed) <= 65534
            decoded = decode_precedent(packed, 2, len(raw))
            (out / (name + '.ad2')).write_bytes(packed)
            for suffix, data in [('resampled', raw), ('uzebox', decoded)]:
                with wave.open(str(out / f'{name}-{suffix}.wav'), 'wb') as wav:
                    wav.setparams((1, 1, RATE, len(data), 'NONE', 'not compressed'))
                    wav.writeframes(data)
            target = np.frombuffer(raw, dtype=np.uint8).astype(float)-128
            actual = np.frombuffer(decoded, dtype=np.uint8).astype(float)-128
            noise = np.mean((actual-target)**2)
            snr = 10*math.log10(max(np.mean(target**2), 1e-12)/max(noise, 1e-12))
            clips.append(dict(id=len(clips), fighter=fighter, number=number, name=name,
                label=None if path.stem.startswith('PL') else path.stem,
                event=assignment.get('event',catalog['labels'].get(path.stem.casefold())), source=str(path.relative_to(ROOT)).replace('\\', '/'),
                events=assignment.get('events',[]),
                runtime_sequence=assignment.get('runtime_sequence'),
                resident_extension=assignment.get('resident_extension',False),
                assignment_evidence=assignment.get('assignment_evidence'),
                verified_uses=assignment.get('verified_uses',[]),
                source_sha256=digest,
                source_rate=source_rate, seconds=seconds, samples=len(raw),
                bytes=len(packed), pairs=len(packed)//2, snr_db=round(snr, 2),
                first0=packed[0], first1=packed[1]))
    # The audition catalog includes every supplied clip. Runtime IDs are
    # assigned separately after excluding unassigned voices.
    report = dict(sample_rate=RATE, codec='2-bit precedent ADPCM', clips=clips,
                  total_bytes=sum(c['bytes'] for c in clips),
                  total_seconds=sum(c['seconds'] for c in clips))
    from sfx_sequences import runtime_clip
    for c in clips:
        if c.get('runtime_sequence'):
            runtime,_=runtime_clip(c,report,out,RATE)
            c['runtime_preview']=runtime['payload_name']+'-uzebox.wav'
    (out/'manifest.json').write_text(json.dumps(report, indent=2))
    cards = []
    for c in clips:
        events=list(dict.fromkeys(([c['event']] if c['event'] else [])+c.get('events',[])))
        assignment=', '.join(events) if events else 'Unassigned'
        sequence=f'<label>Complete in-game phrase<audio controls preload="none" src="{c["runtime_preview"]}"></audio></label>' if c.get('runtime_preview') else ''
        evidence='<p>Audit: '+html.escape(c['assignment_evidence'])+'</p>' if c.get('assignment_evidence') else ''
        uses='<p>Confirmed original uses: '+html.escape(', '.join(c['verified_uses']))+'</p>' if c.get('verified_uses') else ''
        cards.append(f'''<article><h2>{c['fighter']} {c['number']:02d} - {html.escape(c['label'] or 'Numbered clip')}</h2>
        <p>{html.escape(Path(c['source']).name)} · {c['seconds']:.2f} s · {c['bytes']:,} bytes ADPCM</p>
        <p>Game assignment: {html.escape(assignment)}</p>
        {evidence}{uses}
        <label>Original PS1 WAV<audio controls preload="none" src="../../{c['source']}"></audio></label>
        <label>Uzebox conversion<audio controls preload="none" src="{c['name']}-uzebox.wav"></audio></label>
        {sequence}
        <label>Your label<input data-id="{c['name']}" value="{html.escape(c['label'] or '')}" placeholder="e.g. voice line or move"></label></article>''')
    (out/'audition.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8">
    <meta name="viewport" content="width=device-width,initial-scale=1"><title>SFA2 sound audition</title>
    <style>body{font:16px system-ui;background:#10151f;color:#edf2ff;max-width:1100px;margin:40px auto;padding:0 20px}
    h1{font-size:36px}main{display:grid;grid-template-columns:repeat(auto-fit,minmax(310px,1fr));gap:18px}
    article{background:#1b2433;padding:20px;border-radius:12px}h2{margin:0}p{color:#b5c4d9;line-height:1.6}
    label{display:block;margin:16px 0 0}audio,input{display:block;width:100%;margin-top:8px}
    input{box-sizing:border-box;padding:10px;background:#10151f;color:white;border:1px solid #55647a;border-radius:5px}
    button{padding:12px 18px;margin:8px 0 24px;cursor:pointer}</style>
    <h1>Fighter sound audition</h1><p>All supplied PS1 clips, identified by their original numbers.
    Game assignments use content-verified catalog overrides where available; other filename-based assignments remain provisional. Unassigned clips are kept here even when omitted from the game. Compare the source with our 15,180 Hz, 2-bit ADPCM conversion.
    Preview is the decoded sample alone; console playback also applies mixer volume and timing.</p>
    <p>Complete in-game phrases combine multiple source clips with their recovered spacing. Audition IDs remain stable; the game's compact runtime IDs are resolved separately.</p>
    <button id="save">Download labels</button><main>''' + ''.join(cards) + '''</main><script>
    const fields=[...document.querySelectorAll('input')];
    let labels={};try{labels=JSON.parse(localStorage.getItem('sfa2-sfx-labels')||'{}')}catch(e){}
    for(const f of fields){f.value=labels[f.dataset.id]||f.value;f.oninput=()=>{labels[f.dataset.id]=f.value;try{localStorage.setItem('sfa2-sfx-labels',JSON.stringify(labels))}catch(e){}}}
    document.getElementById('save').onclick=()=>{const url=URL.createObjectURL(new Blob([JSON.stringify(labels,null,2)],{type:'application/json'}));const a=document.createElement('a');a.href=url;a.download='sfa2-sfx-labels.json';a.click();setTimeout(()=>URL.revokeObjectURL(url),1000)};
    for(const a of document.querySelectorAll('audio'))a.onplay=()=>{for(const b of document.querySelectorAll('audio'))if(b!==a)b.pause()};
    </script></html>''', encoding='utf-8')
    return report

if __name__ == '__main__':
    result = export()
    print(json.dumps({k:v for k,v in result.items() if k!='clips'}, indent=2))
