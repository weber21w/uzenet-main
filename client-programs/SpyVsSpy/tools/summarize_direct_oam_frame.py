#!/usr/bin/env python3
"""Bind native OAM-window preparation and unchanged compositor/producer bodies.

The reference ELF copy only renames symbols and names its original $0300 OAM
address for relocation comparison; executed reference files are never changed.
This is not a complete game link, continuous scanout or a deadline claim.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import subprocess
import zlib
from rom import ROOT,write_if_changed
from summarize_queue_video import raster_instructions
from summarize_repeat_video import binary,symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    path = root/'direct-oam-frame/report.json'
    report = json.loads(path.read_text())
    assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
    parent_path = root/'direct-frame/report.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and report['native_field_report_sha256'] == h(parent_path)
    assert all(h(ROOT/p) == v for p,v in parent['sources'].items())
    assert report['fields'] == len(report['results']) == parent['frames'] == 23
    assert report['native_calls'] == 46
    fields = {r['name']:r for r in parent['results']}
    assert {r['name'] for r in report['results']} == set(fields)
    for row in report['results']:
        original = fields[row['name']]
        assert h(ROOT/original['native_field']) == row['field_sha256'] == original['native_field_sha256']
        assert row['full_resident_cycles'] == original['native_function_cycles']
        assert row['native_function_cycles']-row['full_resident_cycles'] == 4721
    elf = root/'direct-oam-frame/direct-oam-frame.elf'
    assert h(elf) == report['fixture_elf_sha256']
    syms = symbols(elf)
    ranges = ((syms['oam_hot_guard'],416),(syms['spy_sparse_oam'],256),
        (syms['oam_cache_guard'],1024),(syms['oam_meta_guard'],96),
        (syms['oam_palette_guard'],256),(syms['oam_audio_guard'],24),
        (syms['sparse_lut_guard'],1025),(syms['sparse_workspace'],278))
    assert all(a+n <= b for (a,n),(b,m) in zip(ranges,ranges[1:]))
    assert syms['sparse_lut_guard'] & 255 == 0
    assert report['internal_source_oam_bytes'] == 256 and report['full_resident_source_ram_bytes'] == 0
    assert syms['__bss_end'] & 65535 == report['fixture_bss_end'] == 0x1000
    assert report['fixture_stack_headroom'] == 256
    raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
    assert len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
    assert raw[512:512+len(code)] == code and zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(root/'direct-oam-frame/run/fixture.uze') == report['fixture_uze_sha256']
    reference = root/'direct-frame/direct-frame.elf'
    assert h(reference) == parent['fixture_elf_sha256']
    proof_dir = root/'direct-oam-frame/proof'
    proof_dir.mkdir(exist_ok=True)
    alias = proof_dir/'reference-symbol-aliases.elf'
    subprocess.run(['avr-objcopy','--redefine-sym','spy_sparse_line=spy_sparse_oam_line',
        '--redefine-sym','spy_direct_frame=spy_direct_oam_compose',
        '--add-symbol','spy_sparse_oam=0x800300',str(reference),str(alias)],check=True)
    assert binary(alias,'.text') == binary(reference,'.text')
    assert symbols(alias)['spy_sparse_oam'] == 0x800300
    proofs = {}
    for source,function in (('src/sparse_oam_line.S','spy_sparse_oam_line'),
                            ('src/direct_oam_frame.S','spy_direct_oam_compose')):
        obj = proof_dir/(function+'.o')
        subprocess.run(['avr-gcc','-mmcu=atmega644','-Os','-g','-x','assembler-with-cpp','-c',
            str(ROOT/source),'-o',str(obj)],cwd=ROOT/'default',check=True)
        proofs.update(raster_instructions(alias,elf,obj,(function,),False))
    assert h(reference) == parent['fixture_elf_sha256']
    preceding_path = root/'direct-frame-summary.json'
    preceding = json.loads(preceding_path.read_text())
    assert preceding['passed'] and preceding['reports']['direct-frame'] == h(parent_path)
    assert preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),native_report_sha256=h(path),
        original_native_report_sha256=h(parent_path),preceding_summary_sha256=h(preceding_path),
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),original_fields=23,native_calls=46,
        internal_source_oam_bytes=256,full_internal_source_image_required=False,
        preserved_separate_allocations={name:size for name,size in (
            ('hot_source_state',416),('foreground_banks',1024),('metadata',96),('palette_selectors',256),
            ('inline_audio',24),('lookup',1025))},workspace_bytes=278,
        fixture_bss_end=0x1000,fixture_stack_headroom=256,
        preparation_overhead_clocks=4721,
        native_preparation_clocks=[min(r['native_function_cycles'] for r in report['results']),max(r['native_function_cycles'] for r in report['results'])],
        verified_compositor_and_producer_instructions=proofs,
        reference_alias_text_unchanged=True,reference_alias_elf_sha256=h(alias),
        proof_objects={str(p.relative_to(ROOT)):h(p) for p in proof_dir.glob('*.o')},
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        native_oam_snapshot_loading_implemented=True,other_sram_allocations_preserved=True,
        full_game_fit_qualified=False,active_refill_implemented=False,production_deadline_qualified=False,
        gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'direct-oam-frame-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: native SPI OAM window, all 23 original fields and unchanged compositor/producer instructions; full game/cache integration remains open')


if __name__ == '__main__':
    main()
