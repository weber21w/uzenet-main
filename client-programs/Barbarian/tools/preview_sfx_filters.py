"""Build a local listening comparison from the saved filter search."""
from pathlib import Path
import argparse,html,json,wave,hashlib,math,struct
from adpcm_codec import decode_precedent
R=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--directory',type=Path,default=R/'build/audio-filter-search')
O=p.parse_args().directory
report=json.loads((O/'filter-search.json').read_text())
mastered=report.get('mastered_targets',False)
columns=[('reference','Original PCM'),('before','Original ADPCM2'),('best','Selected ADPCM2')]
if mastered:
    columns=[('original','Original PCM'),('published12','Published build 12'),('reference','Cleaned / leveled PCM'),('best','Selected ADPCM2')]
    baseline=(R/'reference/audio/build12-adpcm2.dat').read_bytes();end=0
    assert hashlib.sha256(baseline).hexdigest()==json.loads((R/'reference/audio/build12-filter-search.json').read_text())['sha256']
    for row in report['results']:
        size=row['packed_bytes'];end+=size
        old=decode_precedent(baseline[end-size:end],2,row['samples'])
        with wave.open(str(O/(row['name']+'-published12.wav')),'wb') as w:
            w.setparams((1,1,report['rate'],row['samples'],'NONE','uncompressed'))
            w.writeframes(old)
        with wave.open(str(O/(row['name']+'-best.wav')),'rb') as w:new=w.readframes(w.getnframes())
        pair=[[v-128 for v in data] for data in (old,new)]
        for x in pair:
            mean=sum(x)/len(x)
            for i in range(len(x)):x[i]-=mean
        rms=[math.sqrt(sum(v*v for v in x)/len(x)) for x in pair]
        for suffix,x,amplitude in zip(('published12-matched','best-matched'),pair,rms):
            scale=min(rms)/max(amplitude,1e-12)
            with wave.open(str(O/(row['name']+'-'+suffix+'.wav')),'wb') as w:
                w.setparams((1,2,report['rate'],len(x),'NONE','uncompressed'))
                w.writeframes(struct.pack('<'+'h'*len(x),*(round(v*scale*256) for v in x)))
rows=[];table=['| Effect | Before | Selected | Filter |','|---|---:|---:|---|']
for row in report['results']:
    name=row['name'];before=row['baseline']['grade'];after=row['selected']['grade'];choice=row['selected']['name']
    table.append(f'| {name} | {before:.2f} | {after:.2f} | {choice} |')
    players=''.join(f'<td><audio controls preload="none" src="{name}-{suffix}.wav"></audio></td>'
                    for suffix,label in columns)
    matched=(f'<details><summary>Compare at matched level</summary>Build 12'
        f'<audio controls preload="none" src="{name}-published12-matched.wav"></audio>Cleaned / encoded'
        f'<audio controls preload="none" src="{name}-best-matched.wav"></audio></details>') if mastered else ''
    rows.append(f'<tr><th>{html.escape(name)}<br>{before:.2f} → {after:.2f}<br><small>{choice}</small>{matched}</th>{players}</tr>')
(O/'grades.md').write_text('Joust-style fixed-reference ADPCM2 search: 432 candidates, 24 effects. '
    'Grades are engineering estimates; compare the audio to judge the sound.\n\n'+'\n'.join(table)+'\n')
(O/'index.html').write_text('<!doctype html><meta charset="utf-8"><title>Barbarian SFX comparison</title>'
    '<style>body{font:16px system-ui;background:#151922;color:#eef;margin:32px}td,th{padding:12px;text-align:left;'
    'border-bottom:1px solid #465}small{font-weight:normal}audio{width:260px}th{min-width:180px}</style>'
    '<h1>Barbarian: ADPCM2 filter comparison</h1><p>24 effects · 18 candidates each · 15,180 Hz · '
    'unchanged durations and runtime mixer gains.</p>'
    '<p>'+('Source cleanup: DC/rumble removal, gentle spectral noise reduction, per-effect leveling '
    'toward -18 dBFS RMS with at most 12 dB boost and a soft peak bound. '
    'Grades compare original/selected ADPCM2 against the cleaned target, not against a clean recording. '
    if mastered else 'Grades compare original/selected ADPCM2 against the untouched PCM. ')+
    'They are codec similarity estimates, not listening-quality scores or proof that source cleanup sounds better.</p>'
    '<table><thead><tr><th>Effect / grade</th>'+''.join('<th>'+label+'</th>' for suffix,label in columns)+'</tr></thead>'
    '<tbody>'+''.join(rows)+'</tbody></table>',encoding='utf-8')
print(O/'index.html')
