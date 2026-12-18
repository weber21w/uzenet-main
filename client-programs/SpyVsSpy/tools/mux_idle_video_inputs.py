"""Original inputs plus explicit idle/palette/DAC cases for all plan protocols."""
from hashlib import sha256
import json
from mux_append_video_inputs import corpus as original_corpus
from check_sparse_frame import expected_frame
from direct_frame_format import from_sparse
from rom import ROOT,Rom,source_rom,chr_pixels,write_if_changed


def corpus(reference):
    frames,bindings,digest=original_corpus(reference)
    bases={r['name']:r for r in frames}
    tiles=chr_pixels(Rom.read(source_rom()).chr)
    directory=ROOT/'data/tests/mux-idle-video/inputs'
    for name,initial,edit in (
        ('idle-room-palette','captured-after-a','palette'),
        ('idle-room-grayscale','captured-after-a','grayscale'),
        ('idle-room-control','captured-after-a','control'),
        ('idle-classic-noop','synthetic-80-1e','noop'),
        ('idle-classic-palette','synthetic-80-1e','palette'),
        ('idle-unique-noop','dense-original-chr-sprite-tile','noop'),
        ('idle-unique-palette','dense-original-chr-sprite-tile','palette')):
        base=bases[initial];cpu=bytearray(base['cpu']);video=bytearray(base['video'])
        if edit=='palette':video[2049]^=1
        elif edit=='grayscale':cpu[1]^=1
        elif edit=='control':cpu[0]^=128
        ppu=bytearray(16384);ppu[0x2000:0x2800]=video[:2048];ppu[0x3f00:0x3f20]=video[2048:2080]
        field=from_sparse(expected_frame(tiles,cpu,ppu))
        path=directory/(name+'.sdir');write_if_changed(path,field)
        metadata=directory/(name+'.json')
        write_if_changed(metadata,json.dumps(dict(initial_name=initial,edit=edit,source=base['source'],
            source_sha256=base['source_sha256'],kind='Verification-only original-ROM source-state edit'),indent=2)+'\n')
        bindings.update({p:sha256(p.read_bytes()).hexdigest() for p in (path,metadata)})
        frames.append(dict(base,name=name,initial_name=initial,cpu=bytes(cpu),video=bytes(video),field=field,
            expected_service_mode=0 if edit=='noop' else 1,
            source=str(path.relative_to(ROOT)),source_sha256=sha256(field).hexdigest()))
    return frames,bindings,digest
