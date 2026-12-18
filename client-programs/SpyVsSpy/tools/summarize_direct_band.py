#!/usr/bin/env python3
"""Bind compact native foreground bands, complete original row pixels and ABI.

The native fixture pauses between rows; active refill and continuous fields are
not qualified. The two 512-byte banks remove a distinct-tile quota, but this
summary does not claim game/raster integration or a complete resident fit.
"""
from hashlib import sha256
import json
from pathlib import Path
import struct
import zlib
from check_sparse_pixel_kernel import expected
from direct_frame_format import BASE,OFFSETS,FOREGROUND,to_sparse
from rom import ROOT,write_if_changed
from summarize_repeat_video import binary,symbols


def h(path):
    return sha256(Path(path).read_bytes()).hexdigest()


def main():
    root = ROOT/'data/tests'
    path = root/'direct-band/report.json'
    report = json.loads(path.read_text())
    assert report['passed'] and all(h(ROOT/p) == v for p,v in report['sources'].items())
    parent_path = root/'direct-frame/report.json'
    parent = json.loads(parent_path.read_text())
    assert parent['passed'] and h(parent_path) == report['native_field_report_sha256']
    assert all(h(ROOT/p) == v for p,v in parent['sources'].items())
    assert parent['frames'] == report['fields'] == 23 and report['original_bands'] == 690
    assert report['valid_loads'] == len(report['loader_results']) == 1388
    assert report['error_calls'] == len(report['error_results']) == 242
    assert report['pixel_checks'] == len(report['pixel_rows'])*256 == 1351680
    original = {}
    for frame in parent['results']:
        assert h(ROOT/frame['native_field']) == frame['native_field_sha256']
        data = (ROOT/frame['native_field']).read_bytes()
        raw = to_sparse(data)
        assert sha256(raw).hexdigest() == frame['source_sha256'] == h(ROOT/frame['source'])
        original[frame['name']] = data,raw
    elf = root/'direct-band/direct-band.elf'
    assert h(elf) == report['fixture_elf_sha256']
    syms = symbols(elf)
    base = syms['band_cache'] & 65535
    assert syms['band_meta']-syms['band_cache'] == 1024
    assert syms['band_audio']-syms['band_meta'] == 96
    represented = set()
    for row in report['loader_results']:
        if row['name'] not in original:
            continue
        data,raw = original[row['name']]
        starts = struct.unpack_from('<9H',data,OFFSETS+row['band']*16)
        assert row['bytes'] == starts[-1]-starts[0] <= 512
        assert row['bank'] in (0,1)
        key = row['name'],row['band'],row['bank']
        assert key not in represented
        represented.add(key)
    assert represented == {(name,band,bank) for name in original for band in range(30) for bank in (0,1)}
    profiled = set()
    pictures = set()
    for row in report['pixel_rows']:
        data,raw = original[row['name']]
        assert not raw[6] & 224
        y = row['y']
        offsets = struct.unpack_from('<241H',raw,64)
        packet = raw[606+offsets[y]:606+offsets[y+1]]
        mask = int.from_bytes(packet[:4],'little')
        assert row['foreground_cells'] == mask.bit_count() <= 16
        assert row['bank'] == y//8 % 2
        assert row['timings']['spy_band_draw_line'] == 1479
        key = mask,row['bank']
        if row['spi_profiled']:
            assert key not in profiled
            profiled.add(key)
            assert row['timings'] == dict(spy_band_hsync=159,spy_band_prefix=75,spy_band_draw_line=1479)
        else:
            assert key in profiled
        rgb = expected(packet,raw[546+y//16*4:550+y//16*4],raw[16:48],raw[6])
        assert sha256(rgb).hexdigest() == row['rgb_sha256']
        assert (row['name'],y) not in pictures
        pictures.add((row['name'],y))
    assert pictures == {(name,y) for name,(data,raw) in original.items() if not raw[6] & 224 for y in range(240)}
    assert len(profiled) == report['profiled_cell_masks']
    invalid = [r for r in report['error_results'] if r['status'] == 1]
    assert len(invalid) == 226 and {r['band'] for r in invalid} == set(range(30,256))
    malformed = [r for r in report['error_results'] if r['status'] == 2]
    assert len(malformed) == 16 and len({r['name'] for r in malformed}) == 8
    full = [r for r in report['loader_results'] if r['name'].startswith('full-band-')]
    assert len(full) == 6 and all(r['bytes'] == 512 for r in full)
    edge = [r for r in report['loader_results'] if r['name'] == 'empty-at-upper-bound']
    assert len(edge) == 2 and all(r['bytes'] == 0 for r in edge)
    raw,code = elf.with_suffix('.uze').read_bytes(),binary(elf)
    assert len(code) == struct.unpack_from('<I',raw,8)[0] <= 61440
    assert raw[512:512+len(code)] == code
    assert raw[512+len(code):0xf200] == b'\xff'*(0xf200-512-len(code))
    assert raw[0xf200:] == (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert zlib.crc32(code) == struct.unpack_from('<I',raw,334)[0]
    assert struct.unpack_from('<I',raw,405)[0] == len(raw)-0xf200
    assert h(elf.with_suffix('.uze')) == h(root/'direct-band/run/fixture.uze') == report['fixture_uze_sha256']
    preceding_path = root/'direct-frame-summary.json'
    preceding = json.loads(preceding_path.read_text())
    assert preceding['passed'] and preceding['reports']['direct-frame'] == h(parent_path)
    assert preceding['qualification_makefile_sha256'] == h(ROOT/'default/Makefile.packed')
    current_path = root/'stream-runtime/current-binding.json'
    current = json.loads(current_path.read_text())
    assert current['passed'] and h(ROOT/'default/SpyVsSpy.uze') == current['uze_sha256']
    result = dict(passed=True,scope=__doc__,tool_sha256=h(Path(__file__)),native_report_sha256=h(path),
        native_field_report_sha256=h(parent_path),preceding_summary_sha256=h(preceding_path),
        qualification_makefile_sha256=h(ROOT/'default/Makefile.packed'),
        original_fields=23,original_bands=690,original_bank_loads=1380,full_512_byte_loads=6,
        empty_upper_bound_loads=2,invalid_band_calls=226,invalid_metadata_calls=16,
        original_rows_checked=5280,original_pixel_checks=1351680,emphasis_rows_not_rendered=240,
        distinct_profiled_cell_masks=len(profiled),fg_bank_bytes=512,fg_banks=2,metadata_bytes=96,
        foreground_cache_bytes_with_metadata=1120,
        native_load_clocks=[min(r['clocks'] for r in report['loader_results']),max(r['clocks'] for r in report['loader_results'])],
        row_hsync_clocks=159,row_prefix_clocks=75,row_draw_clocks=1479,
        current_build_binding_sha256=h(current_path),normal_uze_sha256=current['uze_sha256'],
        native_compact_band_loading_implemented=True,native_row_scanout_from_bands_implemented=True,
        distinct_field_tile_quota=False,active_refill_implemented=False,continuous_field_scanout_qualified=False,
        production_deadline_qualified=False,physical_geometry_qualified=False,
        full_game_fit_qualified=False,gameplay_integrated=False,uzenet_implemented=False)
    write_if_changed(root/'direct-band-summary.json',json.dumps(result,indent=2)+'\n')
    print('PASS: all 690 original FG bands in both banks, 5280 original rows and compact-cache bounds; active refill/gameplay remain open')


if __name__ == '__main__':
    main()
