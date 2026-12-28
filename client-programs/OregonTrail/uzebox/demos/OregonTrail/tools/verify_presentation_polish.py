#!/usr/bin/env python3
"""Verify captured-page compression and resident landmark metadata against source assets."""
from pathlib import Path
import hashlib,json,random,struct
from mecc_pck_encode import encode_pck
from mecc_pck_decode import decode_pck,colmajor_to_rowmajor
from build_runtime_cache import fnv1a32

ROOT=Path(__file__).resolve().parents[1]
def main():
    gen=random.Random(92)
    samples=[b'',bytes(range(256)),bytes(gen.randrange(256)for _ in range(1024))]
    samples += [bytes((v,))*n for v in (0,127,128,255)for n in (1,2,63,64,65,127,128,129)]
    samples += [bytes((0x55,0xaa))*n for n in (1,2,63,64,65,129)]
    for raw in samples:
        packed=encode_pck(raw);actual,consumed=decode_pck(packed)
        assert actual==raw and consumed==len(packed)
    manifest=json.loads((ROOT/'data/generated/runtime/runtime_blob_manifest.json').read_text())
    part=next(p for p in manifest['parts']if p['name']=='HUNT_INSTRUCTIONS_PCK')
    blob=(ROOT/'data/generated/runtime/UZEBLOB.BIN').read_bytes()
    original=(ROOT/'data/runtime/hunting_instructions.hgr').read_bytes()
    provenance=json.loads((ROOT/'data/runtime/hunting_instructions.json').read_text())
    assert hashlib.sha256(original).hexdigest()==provenance['linear_hgr_sha256']
    packed=blob[part['offset']:part['offset']+part['length']]
    assert colmajor_to_rowmajor(decode_pck(packed)[0])==original
    cache=json.loads((ROOT/'data/generated/sd/manifest.json').read_text())
    data=(ROOT/'data/generated/sd/OTDATA.BIN').read_bytes()
    resident={p['name']:p for p in cache['entries']}
    cold={p['name']:p for p in cache['cold_entries']}
    metadata=resident['LMMETA.BIN'];table=data[metadata['offset']:metadata['offset']+metadata['length']]
    assert len(table)==170 and hashlib.sha256(table).hexdigest()==metadata['sha256']
    for lm in range(1,18):
        off,length,mo,ml=struct.unpack_from('<IHHH',table,(lm-1)*10)
        pck=cold[f'L{lm}.PCK'];assert(off,length)==(pck['offset'],pck['length'])
        assert data[off:off+length]==(ROOT/pck['source']).read_bytes()
        music=ROOT/f'reference/extracted/side{1 if lm<5 else 2}/MS{lm}.BIN'
        assert data[mo:mo+ml]==music.read_bytes(),lm
    pages=json.loads((ROOT/'data/runtime/menu_pages/manifest.json').read_text())['pages']
    for page in pages:
        part=cold['UI_'+page['name'].upper()+'_PCK']
        raw=colmajor_to_rowmajor(decode_pck(data[part['offset']:part['offset']+part['length']])[0])
        assert raw==(ROOT/'data/runtime/menu_pages'/(page['name']+'.hgr')).read_bytes()
        assert hashlib.sha256(raw).hexdigest()==page['hgr_sha256']
    checked=bytearray(data[:cache['preload_bytes']]);checked[12:16]=bytes(4)
    assert fnv1a32(checked)==int(cache['fnv1a32_zeroed_hash_field'],16)
    assert cache['preload_bytes']<=65536 and all(p['offset']+p['length']<=65536 for p in resident.values())
    report=dict(status='PASS',compression_roundtrips=len(samples),original_hunting_hgr_sha256=hashlib.sha256(original).hexdigest(),original_hunting_hgr_bytes=7680,compressed_instruction_bytes=len(packed),landmark_picture_music_pairs=17,exact_static_menu_pages=len(pages),exact_static_menu_bytes=len(pages)*7680,metadata_bytes=len(table),preload_bytes=cache['preload_bytes'],preload_unpadded_bytes=max(p['offset']+p['length']for p in resident.values()),scope='Original static instruction-page bytes, MECC PCK roundtrips and all source picture/music lookup offsets. Rendering, input and gameplay state require separate actual-AVR checks.')
    (ROOT/'tests/results/presentation_polish_native.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
