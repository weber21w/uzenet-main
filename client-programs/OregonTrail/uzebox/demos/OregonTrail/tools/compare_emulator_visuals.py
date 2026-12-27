#!/usr/bin/env python3
"""Build an offline gallery from actual Virtu and CUzeBox video captures.

No generated/preview-rendered artwork substitutes for either emulator output.
Use --prepare-movies, replay visual-title/visual-laramie with
replay_reference_tas.py --prepared-runtime --no-publish --tail 0, then
--capture-native /path/to/cuzebox, then run without options for the gallery.
"""
import argparse
import ctypes
import hashlib
import html
import json
from pathlib import Path
import zipfile

from PIL import Image, ImageDraw

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'tests/results/visual_comparison'
BUILD = ROOT / 'tests/build/tas-replay'


def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def prepare_movies():
    source = ROOT / 'reference/adelikat-oregontrail.bk2'
    with zipfile.ZipFile(source) as z:
        lines = z.read('Input Log.txt').decode().splitlines()
        keys = lines[0].split('#')[1].strip('|').split('|')
        original = [s for s in lines if s.startswith('|')]
        for name, prefix, finish, changes in (
            ('title', 825, 1500, []),
            ('laramie', 13096, 14700, [(13096, 'Y', 1), (13098, 'Return', 6)]),
        ):
            frames = original[:prefix] + ['|' + '.' * len(keys) + '|'] * (finish-prefix)
            for frame, key, duration in changes:
                for i in range(frame, frame+duration):
                    a = list(frames[i]); a[1+keys.index(key)] = key[0]
                    frames[i] = ''.join(a)
            path = BUILD / ('visual-' + name + '.bk2')
            with zipfile.ZipFile(path, 'w', compression=zipfile.ZIP_DEFLATED) as dest:
                for entry in z.infolist():
                    dest.writestr(entry.filename,
                        '\n'.join([lines[0], '[Input]'] + frames + ['[/Input]']) + '\n'
                        if entry.filename == 'Input Log.txt' else z.read(entry.filename))
            path.with_suffix('.json').write_text(json.dumps(dict(
                original_movie_sha256=sha(source), movie_sha256=sha(path),
                unchanged_prefix_frames=prefix, keyboard_changes=changes,
                frames=finish, guest_ram_code_rng_or_core_patches=False), indent=2)+'\n')
    source = BUILD/'river89-wet-ford.bk2'
    path = BUILD/'visual-river.bk2'
    with zipfile.ZipFile(source) as z:
        lines=z.read('Input Log.txt').decode().splitlines()
        original=[s for s in lines if s.startswith('|')]
        frames=original[:7263]+['|' + '.'*(len(original[0])-2) + '|']*(7800-7263)
        with zipfile.ZipFile(path,'w',compression=zipfile.ZIP_DEFLATED) as dest:
            for entry in z.infolist():
                dest.writestr(entry.filename,
                    '\n'.join([lines[0],'[Input]']+frames+['[/Input]'])+'\n'
                    if entry.filename=='Input Log.txt' else z.read(entry.filename))
    path.with_suffix('.json').write_text(json.dumps(dict(source_movie_sha256=sha(source),
        movie_sha256=sha(path),unchanged_scenario_prefix_frames=7263,
        inputs='Hold wet-ford result by withholding all subsequent keyboard input',
        guest_ram_code_rng_or_core_patches=False),indent=2)+'\n')


def capture_native(executable):
    from emulator_session import Emulator, ReleasePrograms
    from compare_tas_gameplay import party_from_original, seed, summary
    from party_wire import Party

    rom = ROOT / 'default/OREGON85.UZE'
    programs = ReleasePrograms(ROOT)
    baseline = json.loads((ROOT/'tests/results/tas_accuracy/original_tas_baseline.json').read_text())
    report = dict(rom_sha256=sha(rom), emulator=str(Path(executable).resolve()),
                  emulator_sha256=sha(Path(executable)), sd_input_files=['OREGON85.UZE'], captures={})

    def shot(emu, name, **details):
        path = OUT / ('native_' + name + '.png')
        for attempt in range(60):
            emu.screenshot(path)
            if Image.open(path).convert('RGB').getbbox(): break
            emu.run(10)
        else: raise AssertionError(('black capture', name))
        details['blank_samples_before_visible_capture'] = attempt
        if name == 'trail':
            q = Party.from_buffer_copy(emu.read('SRAM', programs.party['journey'], ctypes.sizeof(Party)))
            details['state'] = summary(q)
        report['captures'][name] = dict(screenshot_sha256=sha(path), **details)
        print('Captured', name, flush=True)

    config = 'ResidentBootloaderVersion=5\n'
    report['emulator_config_extra'] = config
    with Emulator(executable, rom, config) as emu:
        emu.run(500)
        shot(emu, 'title', setup='Normal cold boot; no input or state injection')

    p = party_from_original(baseline['fixtures']['departure']['state'])
    p.route = 0; p.leg_prompt = 1
    with Emulator(executable, rom, config) as emu:
        seed(emu, p)
        emu.wait(lambda: programs.active(emu, 'journey', consumed=True))
        emu.run(140); emu.press(8); emu.run(8)
        shot(emu, 'trail', setup='One original departure checkpoint; acknowledge leg notice')
    assert report['captures']['trail']['state']['date'] == [1848, 4, 2]
    (OUT/'native_capture.json').write_text(json.dumps(report, indent=2)+'\n')


def native_view(path):
    im = Image.open(path).convert('RGB')
    meta = json.loads(Image.open(path).info['CUEX.Capture'])
    assert meta['source_cycle_begin'] == 299 and meta['requested_x_width'] == 1440
    assert meta['requested_y_scale'] == 5 and meta['source_fields'] == 1
    # Render line36, four CPU cycles per HGR pixel; retain all280x192 pixels.
    y = (36 - meta['source_row_first']) * 5
    bounds = (124, y, 124+280*4, y+192*5)
    assert bounds[3] <= im.height
    return im.crop(bounds).resize((560, 384), Image.Resampling.NEAREST), bounds


def gallery():
    native = json.loads((OUT/'native_capture.json').read_text())
    rom = ROOT/'default/OREGON85.UZE'
    assert native['rom_sha256'] == sha(rom)
    old = json.loads((ROOT/'tests/results/tas_accuracy/port_comparison.json').read_text())
    assert old['rom_sha256'] == sha(rom)
    rivers = json.loads((ROOT/'tests/results/rare_rivers_emulator.json').read_text())
    assert rivers['rom_sha256'] == sha(rom)
    scenes = [
        ('title', 'Title menu', 'visual-title', 1500, OUT/'native_title.png',
         'Same menu phase. The port replaces the sound choice with Options and adds controller instructions; artifact colors differ.'),
        ('trail', 'First travel day — April 2', 'full', 4500, OUT/'native_trail.png',
         'Same date, food1974,40 miles traveled and62 miles remaining. Wagon animation and river scroll phase are not synchronized. Green ground is visibly striped on Uzebox.'),
        ('river', 'Ford result — wet supplies', 'visual-river', 7800,
         ROOT/'tests/results/river89-wet-ford.png',
         'Same original wet-ford outcome: supplies get wet and lose one day. Native result page uses decorative flourishes in place of the original crossing scene/dialog.'),
        ('landmark', 'Fort Laramie — April 29', 'visual-laramie', 14400,
         ROOT/'tests/results/tas_accuracy/port_fort_laramie_landmark.png',
         'Same landmark and date. Original TAS prefix is unchanged through13096; only Y/Return then no input. Artwork is independently verified byte-exact above row160.'),
        ('arrival', 'Willamette Valley — drawing phase', 'full', 30000,
         ROOT/'tests/results/tas_accuracy/port_continuous_arrival.png',
         'Same landscape in the arrival sequence. The original frame precedes caption drawing; native caption glyphs are incomplete in this transient capture. Compare the artwork above row160 only; this pair does not establish completed caption appearance.'),
        ('score', 'Final score — 1798 points', 'full', 30458,
         ROOT/'tests/results/tas_accuracy/port_continuous_score.png',
         'Same final total and component point values. Port omits the source quantity/unit descriptions and shows occupation multiplier separately.'),
    ]
    records=[]; sections=[]
    for ident, title, folder, frame, path, note in scenes:
        archive = BUILD/folder/'snapshots.zip'
        manifest_path = BUILD/folder/'replay_manifest.json'
        manifest=json.loads(manifest_path.read_text())
        assert manifest['core_modified'] is False and manifest['game_hash_verified'] is True
        assert manifest['capture_files']['snapshots.zip'] == sha(archive)
        member=f'video/{frame:05d}.bgra'
        with zipfile.ZipFile(archive) as z: raw=z.read(member)
        original=Image.frombytes('RGBA', (560,384), raw, 'raw','BGRA').convert('RGB')
        port, crop=native_view(path)
        original.save(OUT/f'{ident}_apple.png');port.save(OUT/f'{ident}_uzebox.png')
        pair=Image.new('RGB',(1144,432),'#171d25');d=ImageDraw.Draw(pair)
        d.text((12,8), title.replace('—', '|'), fill='white')
        d.text((12,28),'Apple II / Virtu',fill='#c7d4e6')
        d.text((580,28),'Uzebox / CUzeBox',fill='#c7d4e6')
        pair.paste(original,(12,48));pair.paste(port,(580,48))
        pair.save(OUT/f'{ident}_comparison.png')
        evidence = OUT/'native_capture.json' if ident in ('title','trail') else ROOT/'tests/results'/('rare_rivers_emulator.json' if ident=='river' else 'tas_accuracy/port_comparison.json')
        records.append(dict(id=ident, title=title, note=note, source_capture=folder,
            original_frame=frame, original_video_sha256=hashlib.sha256(raw).hexdigest(),
            source_manifest_sha256=sha(manifest_path), native_screenshot=str(path.relative_to(ROOT)),
            native_screenshot_sha256=sha(path), native_crop=crop,
            native_evidence_report=str(evidence.relative_to(ROOT)),native_evidence_report_sha256=sha(evidence)))
        sections.append(f'''<section><h2>{html.escape(title)}</h2><p>{html.escape(note)}</p>
<div class="pair"><figure><img src="{ident}_apple.png"><figcaption>Apple II / Virtu — frame{frame}</figcaption></figure>
<figure><img src="{ident}_uzebox.png"><figcaption>Uzebox / CUzeBox</figcaption></figure></div>
<details><summary>Overlay comparison</summary><div class="overlay"><img src="{ident}_apple.png"><img class="top" src="{ident}_uzebox.png"></div>
<label>Uzebox opacity <input type="range" min="0" max="100" value="50" oninput="this.closest('details').querySelector('.top').style.opacity=this.value/100"></label></details></section>''')
    (OUT/'manifest.json').write_text(json.dumps(dict(rom_sha256=sha(rom),
        normalization='Active280x192 logical area normalized to560x384; nearest neighbor; no color correction. CUzeBox four cycles/pixel and five screenshot rows/line. Crop from render line36 and capture metadata; x124. Original560x384 video unchanged.',
        scope='Visual scene audit only; does not establish rule, timing, audio, all-frame or physical composite-video equivalence.', scenes=records),indent=2)+'\n')
    (OUT/'index.html').write_text('''<!doctype html><html lang="en"><meta charset="utf-8"><title>Oregon Trail emulator comparison</title>
<meta name="viewport" content="width=device-width, initial-scale=1"><style>
body{background:#101720;color:#edf3ff;font:16px system-ui;margin:28px auto;padding:0 20px;max-width:1200px}p{line-height:1.6;color:#bdcbdd}h1{font-size:30px}h2{font-size:22px}section{border-top:1px solid #344357;margin-top:35px;padding-top:15px}.pair{display:flex;gap:16px}figure{margin:0;flex:1;min-width:0}img{display:block;width:100%;image-rendering:pixelated}figcaption{margin:8px 0 16px;color:#bed0e9}.overlay{position:relative;width:min(100%,560px);margin:12px 0}.overlay .top{position:absolute;inset:0;opacity:.5}input{vertical-align:middle;width:200px}summary{cursor:pointer}@media(max-width:700px){.pair{display:block}}
</style><h1>Oregon Trail: Apple II and Uzebox</h1>
<p>Actual Virtu 1.10 and CUzeBox output. Active screens share a 560×384 comparison grid; emulator borders removed, nearest-neighbor scaling, no color adjustment. The Apple II core is unmodified and runs the supplied local disks/keyboard movie. Native captures use the published single-file ROM.</p>
<p>Match scene and state, not elapsed frames. Animation phase, hunting seed and partially drawn pages are called out per scene. These images do not establish gameplay or physical composite-video parity. Full provenance is in <a href="manifest.json">manifest.json</a>.</p>'''+''.join(sections)+'</html>\n')
    print('Wrote', OUT/'index.html')


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--prepare-movies',action='store_true')
    p.add_argument('--capture-native',metavar='EMULATOR')
    args=p.parse_args(); OUT.mkdir(parents=True, exist_ok=True)
    if args.prepare_movies: prepare_movies()
    elif args.capture_native: capture_native(args.capture_native)
    else: gallery()


if __name__ == '__main__': main()
