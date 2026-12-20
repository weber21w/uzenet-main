#!/usr/bin/env python3
"""Prepare the authorized development preview; never modify the source ROM."""
from hashlib import sha256
import html
import json
from pathlib import Path
import struct
import zipfile
import zlib

from rom import ROOT, write_if_changed

NAME = 'spy-vs-spy-preview-20261216'
WORK = ROOT/'data/publication'/NAME
RELEASE = ROOT/'data/releases'/NAME


def digest(path):
    return sha256(path.read_bytes()).hexdigest()


def main():
    WORK.mkdir(parents=True,exist_ok=True); RELEASE.mkdir(parents=True,exist_ok=True)
    summary_path = ROOT/'data/tests/ram13-summary.json'
    summary = json.loads(summary_path.read_text())
    assert summary['passed'] and not summary['full_speed_qualified']
    for filename,expected in summary['sources'].items():
        assert digest(ROOT/filename) == expected, ('stale release evidence',filename)
    source_uze = ROOT/'default/SpyRam13.uze'
    raw = source_uze.read_bytes()
    assert digest(source_uze) == summary['uze_sha256']
    program = struct.unpack_from('<I',raw,8)[0]
    assert raw[:6] == b'UZEBOX' and program == summary['program_bytes']
    payload = (ROOT/'data/SpyVsSpy.dat').read_bytes()
    assert len(raw) == 61952+len(payload) == summary['single_uze_bytes']
    assert raw[61952:] == payload and set(raw[512+program:61952]) <= {255}
    assert zlib.crc32(raw[512:512+program]) == struct.unpack_from('<I',raw,0x14e)[0]
    write_if_changed(RELEASE/'SpyVsSpy.uze',raw)
    reports = [summary_path, *(ROOT/p for p in summary['sources'])]
    reports += [ROOT/p for p in (
        'data/tests/rgb-blit/report.json','data/tests/rgb-background/report.json',
        'data/tests/rgb-pixel-pipeline/report.json','data/tests/rgb-peak/report.json',
        'data/analysis/rgb-tile-demand/report.json')]
    for path in reports[-5:]:
        data = json.loads(path.read_text()); assert data['passed'],path
        for filename,expected in data['sources'].items():
            p=Path(filename);p=p if p.is_absolute() else ROOT/p
            assert digest(p) == expected, ('stale prototype evidence',p)
    pixel = json.loads((ROOT/'data/tests/rgb-pixel-pipeline/report.json').read_text())
    validation = dict(title='Spy vs Spy',release=NAME,date='2026-12-16',preview_only=True,
        complete_game=False,filename='SpyVsSpy.uze',size=len(raw),sha256=digest(source_uze),
        program_bytes=program,padded_program_bytes=61440,appended_data_bytes=len(payload),
        appended_data_sha256=sha256(payload).hexdigest(),single_file_deployment=True,
        width=224,height=196,external_spi_ram_bytes=131072,
        executable_checks=dict(controller_publications=summary['live_publications'],
            original_rom_work_passes=summary['native_work_passes'],
            component_pixel_cases=summary['component_cases'],
            component_pixels=summary['component_pixels'],
            continuous_scanout=summary['continuous_publication_qualified'],
            source_palette_peak_rejected_with_status=3,
            movement_physical_fields=2,unchanged_picture_physical_fields=1),
        full_speed_qualified=False,full_game_tas_qualified=False,
        waveform_audio_qualified=False,uzenet_rollback_qualified=False,
        hardware_qualified=False,runtime_flash_rewriting=False,
        rgb_prototype=dict(included_in_executable=False,source_in_snapshot=True,
            peak_scene_pixels=pixel['pixels'],peak_scene_cells=pixel['sprite_cells'],
            component_clocks=pixel['native_component_subtotal'],
            complete_frame_timing_qualified=False),
        saved_report_sha256={str(p.relative_to(ROOT)):digest(p) for p in reports})
    write_if_changed(RELEASE/'validation.json',json.dumps(validation,indent=2)+'\n')
    notes=f'''Spy vs Spy for Uzebox - development preview, 2026-12-16

This is an unfinished native AVR port, not the completed game.

INSTALL
Copy only SpyVsSpy.uze to the SD-card root and keep its filename. The padded
UZE includes its complete appended data payload. No companion runtime files
or Bootlib flash overlays are required. Requires 128 KiB external SPI RAM.
File size: {len(raw)} bytes. SHA-256: {digest(source_uze)}

STATUS
224x196 presentation; original artwork is cropped at the sides, not scaled.
Both controller D-pads drive the tested spy movement and stop on release.
Moving pictures currently update every two physical fields (about 33 ms);
unchanged pictures update every field. Full gameplay and 60 fps are unfinished.
Some source palettes are not supported: captured movie frame 7877 returns
renderer status 3. Complete TAS matching, waveform audio, Uzenet rollback and
physical hardware testing are not qualified. Other actions/transitions are
not release-qualified.

The source snapshot also contains the newer alias-free RGB pixel prototype.
Its AVR-generated background, opacity, palettes, sprite fetches and blits match
the captured 57-cell scene. The 57,948-cycle component subtotal excludes game
logic, geometry, allocation, map handling and state/SPI transfers. That work
is NOT linked into this downloadable executable and does not establish 60 fps.

SOURCE AND EVIDENCE
source.zip contains the current source snapshot and saved verification reports.
It excludes the supplied original ROM/movie, SDK, emulator executables and
generated asset binaries. Rebuilding requires your own original ROM, Uzebox
SDK, AVR toolchain and the dependencies described in README.md and PORTING.md.
The original ROM is never modified. Source-ROM SHA-256:
7ca704e6f27087185b768240160c64fd56341335d154ce5104b46804330f8e0a
Place it under assets/ (one .nes), then use default/Makefile.
Saved reports include local paths; this is not a self-contained verification
environment. All runtime game assets are extracted by the build from the ROM.
'''
    write_if_changed(RELEASE/'README.txt',notes)
    entries={}
    allowed={'.S','.s','.h','.c','.cpp','.py','.lua','.sh','.md','.txt','.json','.cfg','.inc','.asm','.properties','.js'}
    folders=['src','tools','tests','analysis',*(p.name for p in ROOT.glob('videoMode*') if p.is_dir())]
    for folder in folders:
        for path in (ROOT/folder).rglob('*'):
            if path.is_file() and '__pycache__' not in path.parts and path.suffix in allowed:
                entries[str(path.relative_to(ROOT))]=path.read_bytes()
    for path in (ROOT/'default').iterdir():
        if path.is_file() and (path.name.startswith('Makefile') or path.suffix=='.properties'):
            entries[str(path.relative_to(ROOT))]=path.read_bytes()
    for name in ('README.md','PORTING.md','AGENTS.md','gameinfo.properties','mode13info.properties','LICENSE','COPYING'):
        if (ROOT/name).is_file(): entries[name]=(ROOT/name).read_bytes()
    for path in reports: entries[str(path.relative_to(ROOT))]=path.read_bytes()
    entries['PUBLICATION.txt']=notes.encode()
    listing=''.join(sha256(data).hexdigest()+'  '+name+'\n' for name,data in sorted(entries.items()))
    entries['SOURCE_SHA256SUMS.txt']=listing.encode()
    with zipfile.ZipFile(RELEASE/'source.zip','w',zipfile.ZIP_DEFLATED,compresslevel=9) as archive:
        for name,data in sorted(entries.items()):
            info=zipfile.ZipInfo('SpyVsSpy/'+name,date_time=(2026,12,16,0,0,0))
            info.compress_type=zipfile.ZIP_DEFLATED;info.external_attr=0o100644 << 16
            archive.writestr(info,data)
    with zipfile.ZipFile(RELEASE/'source.zip') as archive:
        assert archive.testzip() is None
        assert not any(Path(n).suffix.lower() in ('.nes','.fcm','.fm2','.dat') for n in archive.namelist())
    base='/downloads/'+NAME+'/'
    card=f'''  <section class="card pageCard" id="spy-vs-spy-preview">
   <h2>Spy vs Spy - development preview</h2>
   <p>Uzebox &middot; 2026-12-16 &middot; 122.5 KiB &middot; Requires 128 KiB SPI RAM</p>
   <p>Unfinished native AVR port with tested two-controller movement and original-ROM artwork at 224x196. Moving pictures currently update every two fields (about 33 ms). Full gameplay, audio and UzeNet rollback remain unfinished; some source palettes are unsupported.</p>
   <div class="downloadActions"><a class="btn primary" href="{base}SpyVsSpy.uze" download="SpyVsSpy.uze">Download SpyVsSpy.uze</a><a class="btn" href="{base}">Preview details</a></div>
   <p>Copy only <code>SpyVsSpy.uze</code> to the SD-card root. All required data is embedded. Physical hardware has not been tested.</p>
   <p>The source snapshot includes newer RGB pixel routines; they are not yet integrated into this executable. This is not a completed game or a 60fps release.</p>
   <p class="hint releaseHash">SHA-256: <code>{digest(source_uze)}</code></p>
   <div class="downloadLinks"><a class="textLink" href="{base}README.txt">Release notes</a><a class="textLink" href="{base}SHA256SUMS.txt">Checksums</a><a class="textLink" href="{base}source.zip">Source and saved verification</a><a class="textLink" href="{base}validation.json">Test summary</a></div>
  </section>
'''
    write_if_changed(WORK/'preview-card.html',card)
    index='''<!doctype html><html lang="en"><head><meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Spy vs Spy development preview - UzeNet</title>
<link rel="stylesheet" href="/app.css?v=20261025-presence">
<style>code{overflow-wrap:anywhere}.downloadActions,.downloadLinks{display:flex;flex-wrap:wrap;gap:16px;margin:20px 0}</style>
</head><body><header class="topbar"><a class="wordmark" href="/">UzeNet</a>
<nav class="nav"><a href="/roms.html">Downloads</a></nav></header><main class="narrow wide">
'''+card+'<section class="card pageCard"><h2>Release notes</h2><pre style="white-space:pre-wrap">'+html.escape(notes)+'</pre></section></main></body></html>\n'
    write_if_changed(RELEASE/'index.html',index)
    names=('SpyVsSpy.uze','README.txt','validation.json','source.zip','index.html')
    write_if_changed(RELEASE/'SHA256SUMS.txt',''.join(digest(RELEASE/n)+'  '+n+'\n' for n in names))
    expected={n:digest(RELEASE/n) for n in (*names,'SHA256SUMS.txt')}
    prepared=dict(prepared=True,preview_only=True,name=NAME,public_url='https://uzenet.us'+base,
        release_directory=str(RELEASE.relative_to(ROOT)),files=expected,source_snapshot_files=len(entries),
        card_sha256=digest(WORK/'preview-card.html'))
    write_if_changed(WORK/'prepared.json',json.dumps(prepared,indent=2)+'\n')
    print('Prepared',prepared['public_url'],len(raw),'UZE bytes;',len(entries),'source/evidence files')


if __name__=='__main__': main()
