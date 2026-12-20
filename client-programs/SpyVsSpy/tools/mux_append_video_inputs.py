"""Original source corpus plus one ROM-derived captured-room sprite tile edit."""
from hashlib import sha256
import json
from mux_native_inputs import corpus as original_corpus
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse,MASKS
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def corpus(reference):
    frames,bindings,digest=original_corpus(reference)
    base=next(r for r in frames if r['name']=='captured-after-a')
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    ppu=bytearray(16384);ppu[0x2000:0x2800]=base['video'][:2048];ppu[0x3f00:0x3f20]=base['video'][2048:2080]
    for i in range(64):
        if base['cpu'][0x200+i*4]>=239 or base['cpu'][0x203+i*4]>=248:continue
        cpu=bytearray(base['cpu']);cpu[0x201+i*4]^=1
        field=from_sparse(expected_frame(tiles,cpu,ppu))
        if field[MASKS:]!=base['field'][MASKS:]:break
    else:raise AssertionError('No visible original-ROM tile edit')
    directory=ROOT/'data/tests/mux-append-video/inputs'
    path=directory/'captured-room-sprite-tile.sdir';write_if_changed(path,field)
    metadata=directory/'captured-room-sprite-tile.json'
    write_if_changed(metadata,json.dumps(dict(original_source=base['source'],original_sha256=base['source_sha256'],
        cpu_offset=0x201+i*4,original_value=base['cpu'][0x201+i*4],new_value=cpu[0x201+i*4],
        kind='Verification input: another tile from the unmodified original ROM'),indent=2)+'\n')
    bindings.update({p:sha256(p.read_bytes()).hexdigest() for p in (path,metadata)})
    frames.append(dict(base,name='captured-room-sprite-tile',cpu=bytes(cpu),field=field,
        source=str(path.relative_to(ROOT)),source_sha256=sha256(field).hexdigest()))
    dense=next(r for r in frames if r['name']=='original-chr-oam-challenge')
    cpu=bytearray(dense['cpu']);cpu[0x201]^=1
    ppu=bytearray(16384);ppu[0x2000:0x2800]=dense['video'][:2048];ppu[0x3f00:0x3f20]=dense['video'][2048:2080]
    field=from_sparse(expected_frame(tiles,cpu,ppu))
    path=directory/'dense-original-chr-sprite-tile.sdir';write_if_changed(path,field)
    metadata=directory/'dense-original-chr-sprite-tile.json'
    write_if_changed(metadata,json.dumps(dict(original_source=dense['source'],original_sha256=dense['source_sha256'],
        cpu_offset=0x201,original_value=dense['cpu'][0x201],new_value=cpu[0x201],
        kind='Verification input: original-ROM tile bank edit exposes shared streaming lifetimes'),indent=2)+'\n')
    bindings.update({p:sha256(p.read_bytes()).hexdigest() for p in (path,metadata)})
    frames.append(dict(dense,name='dense-original-chr-sprite-tile',cpu=bytes(cpu),field=field,
        source=str(path.relative_to(ROOT)),source_sha256=sha256(field).hexdigest()))
    return frames,bindings,digest
