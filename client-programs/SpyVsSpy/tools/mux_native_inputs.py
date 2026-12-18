"""Original ROM/state inputs and prior native archives for producer checks."""
from hashlib import sha256
import json
from check_sparse import scenes
from direct_frame_format import HEADER
from rom import ROOT,Rom,source_rom


def h(path):
    return sha256(path.read_bytes()).hexdigest()


def corpus(reference):
    path = ROOT/'data/tests/mux-foreground/report.json'
    report = json.loads(path.read_text())
    assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
    rom = Rom.read(source_rom())
    assert rom.digest == report['rom_sha256']
    scenes_,captures = scenes(rom,reference)
    inputs = {name:(cpu,ppu) for name,cpu,ppu in scenes_}
    audit_path = ROOT/'data/tests/mux-plan/report.json'
    audit = json.loads(audit_path.read_text())
    assert audit['passed'] and all(h(ROOT/p) == v for p,v in audit['sources'].items())
    challenge = audit['original_chr_challenge']
    assert h(ROOT/challenge['source']) == challenge['sha256']
    field = (ROOT/challenge['source']).read_bytes()
    cpu = bytearray(2048)
    cpu[:2] = bytes([0xa0,20])
    tile = challenge['rom_chr_tile_indexes'][0]
    for i in range(64):
        cpu[0x200+i*4:0x204+i*4] = bytes([i//8*16,tile%256 | tile//256,i%4,1+i%8*16])
    ppu = bytearray(16384)
    ppu[0x3f00:0x3f20] = field[HEADER+16:HEADER+48]
    inputs['original-chr-oam-challenge'] = bytes(cpu),bytes(ppu)
    frames = []
    for row in report['results']:
        assert h(ROOT/row['source']) == row['source_sha256']
        assert h(ROOT/row['snapshot']) == row['snapshot_sha256']
        cpu,ppu = inputs[row['name']]
        video = ppu[0x2000:0x2800]+ppu[0x3f00:0x3f20]+bytes([cpu[1],0,0,0])
        frames.append(dict(**row,cpu=cpu,video=video,field=(ROOT/row['source']).read_bytes()))
    bindings = {path:h(path),audit_path:h(audit_path),**{ROOT/p:v for p,v in captures.items()}}
    return frames,bindings,rom.digest
