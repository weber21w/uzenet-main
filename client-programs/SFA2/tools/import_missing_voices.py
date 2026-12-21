"""Recover verified Birdie, Dhalsim and Sakura calls from executed SPC captures.

Every component must match BRR bytes in the supplied original ROM. Phrase
spacing (and teleport channel replacement) comes from DSP key-on fields, not
filenames or invented effects. Re-running requires capture_missing_voice_banks.
"""
import csv, hashlib, io, json, subprocess, wave
from pathlib import Path
import numpy as np

R = Path(__file__).resolve().parents[1]
RATE = 15180

def generate():
    rom = (R/'assets/Street Fighter Alpha 2 (USA).sfc').read_bytes()
    scope = {'__file__': str(R/'tools/audit_voice_samples.py')}
    exec((R/'tools/audit_voice_samples.py').read_text().split('catalog=json.loads', 1)[0], scope)
    catalog_path = R/'assets/sfx/voice_catalog.json'
    catalog = json.loads(catalog_path.read_text())
    proof = dict(source_rom_sha256=hashlib.sha256(rom).hexdigest(), sample_rate=RATE,
                 source='Executed controller inputs, CPU sound commands and DSP key-ons', clips=[])
    # These slots are semantic per fighter. For example, slot 1 means Yoga
    # Flame for Dhalsim and Shououken for Sakura. Existing IDs stay stable.
    calls = {
      'Birdie': [
        (0, 'bullhead', 'fireball', [(557854, 0)]),
        (1, 'bullhorn', 'uppercut', [(559573, 0)]),
        (2, 'grab', 'throw', [(1119679, 0)]),
        (3, 'murderer-first', 'atomic', [(561454, 0)]),
        (4, 'murderer-second', 'buster', [(562408, 0)]),
        (5, 'chain-impact', 'atomic_finish', [(563956, 0)]),
        (6, 'victory', 'victory', [(888126, 0), (890277, 40)]),
      ],
      'Dhalsim': [
        (0, 'yoga-fire', 'fireball', [(596246, 0), (597020, 17)]),
        (1, 'yoga-flame', 'uppercut', [(596246, 0), (598433, 16)]),
        (2, 'yoga-blast', 'tatsu', [(596246, 0), (600350, 17)]),
        (3, 'super-start', 'super', [(602375, 0)]),
        (4, 'inferno', 'crusher', [(604076, 0)]),
        (5, 'teleport', 'teleport', [(607253, 0), (596246, 3), (607253, 40)]),
        (6, 'intro', 'intro', [(607253, 0)]),
      ],
      'Sakura': [
        (23, 'hadouken', 'fireball', [(693795, 0)]),
        (24, 'shououken', 'uppercut', [(696180, 0)]),
        (25, 'shunpuu', 'tatsu', [(697593, 0)]),
        (26, 'shinkuu', 'super', [(698934, 0)]),
        (27, 'super-start', 'super_alt', [(701706, 0)]),
        (28, 'super-finish', 'super_finish', [(702849, 0)]),
        (29, 'taunt', 'taunt', [(1017506, 0)]),
      ],
      'Adon': [
        (17, 'jaguar-kick', 'fireball', [(549097, 0)]),
        (18, 'rising-jaguar', 'uppercut', [(547630, 0)]),
        (19, 'jaguar-tooth', 'tatsu', [(551779, 0)]),
        (20, 'super-start', 'super', [(554875, 0)]),
        (21, 'super-finish', 'super_finish', [(553813, 0)]),
        (22, 'taunt', 'taunt', [(876570, 0)]),
      ],
    }
    for fighter, entries in calls.items():
        folder = R/'build/voice-restoration'/fighter.lower()
        wanted = {offset for _, _, _, parts in entries for offset, _ in parts}
        samples = {}
        for log in sorted(folder.glob('*/events.csv')):
            for row in csv.reader(log.open()):
                if row[2] != '7': continue
                spc = (log.parent/row[11]).read_bytes()
                ram, dsp = spc[256:65792], spc[65792:65920]
                at = dsp[93]*256 + int(row[3])*4
                pcm, brr = scope['decode'](ram, int.from_bytes(ram[at:at+2], 'little'))
                offset = rom.find(brr)
                if offset not in wanted or offset in samples: continue
                source = io.BytesIO()
                with wave.open(source, 'wb') as w:
                    w.setparams((1, 2, round(32000*int(row[4])/4096), len(pcm), 'NONE', 'not compressed'))
                    w.writeframes(np.clip(pcm*32768, -32768, 32767).astype('<i2').tobytes())
                raw = subprocess.check_output(['ffmpeg', '-v', 'error', '-i', 'pipe:0',
                    '-ac', '1', '-ar', str(RATE), '-f', 's16le', '-'], input=source.getvalue())
                samples[offset] = (raw, dict(rom_offset=offset, brr_bytes=len(brr),
                    brr_sha256=hashlib.sha256(brr).hexdigest(), pitch=int(row[4]),
                    capture=str(log.parent.relative_to(R)), stage=row[0], field=int(row[1]),
                    channel=7, srcn=int(row[3]), snapshot=row[11]))
        assert wanted == samples.keys(), (fighter, wanted-samples.keys())
        for number, name, event, parts in entries:
            pcm = bytearray(); components = []
            for offset, frame in parts:
                raw, evidence = samples[offset]; start = round(frame*RATE/60)*2
                # The original teleport replaces the first effect on the same
                # DSP channel after three fields. Reproduce that measured cut.
                if start < len(pcm):
                    assert fighter == 'Dhalsim' and name == 'teleport' and frame == 3
                    del pcm[start:]
                pcm.extend(bytes(start-len(pcm))); pcm.extend(raw)
                components.append(dict(evidence, frame=frame, start_sample=start//2))
            target = R/f'assets/sfx/{fighter}/snes-{name}.wav'; target.parent.mkdir(exist_ok=True)
            with wave.open(str(target), 'wb') as w:
                w.setparams((1, 2, RATE, len(pcm)//2, 'NONE', 'not compressed')); w.writeframes(pcm)
            digest = hashlib.sha256(target.read_bytes()).hexdigest()
            record = dict(fighter=fighter, number=number, source_sha256=digest, event=event,
                resident_extension=True, assignment_evidence='Exact original BRR/pitch and DSP timing; assets/resources/audio/missing-voices.json')
            catalog['clips'] = [c for c in catalog['clips'] if (c['fighter'], c['number']) != (fighter, number)] + [record]
            proof['clips'].append(dict(record, name=name, components=components))
    catalog_path.write_text(json.dumps(catalog, indent=2)+'\n')
    (R/'assets/resources/audio/missing-voices.json').write_text(json.dumps(proof, indent=2)+'\n')
    return proof

if __name__ == '__main__':
    print(json.dumps(dict(clips=len(generate()['clips']))))
