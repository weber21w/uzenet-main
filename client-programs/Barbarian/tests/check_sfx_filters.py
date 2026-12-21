"""Fixed-reference scoring and byte/decoder invariants for filtered SFX."""
from pathlib import Path
import hashlib,json,re,sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]/'tools'))
import numpy as np
from optimize_sfx_filters import R,spectrum,compare,decode,encode_precedent,decode_precedent
t=np.arange(4096)/15180
def pcm(x):return np.clip(np.rint(128+x),0,255).astype(np.uint8).tobytes()
low=35*np.sin(2*np.pi*500*t);high=35*np.sin(2*np.pi*5500*t)
original=pcm(low+high);ref=spectrum(original)
assert compare(ref,original)['loss']==0 and compare(ref,original)['grade']==100
assert compare(ref,pcm(low))['loss']>.1,'Deleted treble must count as error'
assert compare(ref,bytes([128])*len(t))['loss']>compare(ref,pcm(low))['loss']
assert compare(spectrum(bytes([128])*len(t)),bytes([128])*len(t))['loss']==0
report=json.loads((R/'data/sfx-filter-search.json').read_text())
targets=json.loads((R/report.get('target_manifest','reference/audio/original-manifest.json')).read_text())
pack=(R/'data/BARB-SND.DAT').read_bytes();old=(R/'reference/audio/original-adpcm2.dat').read_bytes()
assert len(pack)==len(old)==report['bytes']
assert pack[50609:]==old[50609:]
assert hashlib.sha256(pack).hexdigest()==report['sha256']
rom=(R/'default/BARBARIN.UZE').read_bytes()
offset=512+61440+sum((R/'data'/name).stat().st_size for name in ('BARB-GFX.DAT','BARB-SPR.DAT'))
assert rom[offset:offset+len(pack)]==pack,'Packed ROM must contain the selected effects'
entries=[int(v) for line in (R/'reference/audio/original-sfx-dir.inc').read_text().splitlines() if ',' in line
         for v in line.split('//')[0].strip().strip(',').split(',')]
actual_entries=[int(v) for pair in re.findall(r'(?m)^\s*(\d+),(\d+),',(R/'data/sfx-dir.inc').read_text()) for v in pair]
assert actual_entries==entries,'Effect offsets/lengths changed from the original bank'
assert all(0<length<=end<=65535 for end,length in zip(entries[::2],entries[1::2]))
for row in report['results']:
    end,size=entries[row['index']*2:row['index']*2+2];data=pack[end-size:end]
    source=(R/row['selected_input_file']).read_bytes()
    assert encode_precedent(source,2)==data
    assert decode(data,size*4)==decode_precedent(data,2,size*4)
    target=(R/targets['clips'][row['index']]['file']).read_bytes()
    assert hashlib.sha256(target).hexdigest()==row['reference_sha256']
    score=compare(spectrum(target),decode(data,len(target)))
    assert abs(score['loss']-row['selected']['loss'])<1e-12
    if report.get('mastered_targets'):
        decoded=np.frombuffer(decode(data,size*4),dtype=np.uint8).astype(int)
        assert np.max(np.abs(np.diff(decoded)))<128,'ADPCM accumulator wrapped'
        assert decoded.min()>0 and decoded.max()<255,'ADPCM decoder reached a rail'
    assert row['selected']['loss']<=row['baseline']['loss']
    best=min(row['candidates'],key=lambda c:c['loss'])
    assert best==row['selected']
result=dict(passed=True,clips=24,candidates=sum(len(row['candidates']) for row in report['results']),
    untouched_tail=len(pack)-50609,decoder='actual AVR LUT versus independent codec',
    metric_guards=['identity','silence','deleted treble'],baseline_wins_ties=True,
    sha256=report['sha256'],rom_sha256=hashlib.sha256(rom).hexdigest())
(R/'build/sfx-filter-check.json').write_text(json.dumps(result,indent=2)+'\n')
print(result)
