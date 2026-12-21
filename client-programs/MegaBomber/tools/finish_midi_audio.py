#!/usr/bin/env python3
"""Fit remaining SFX and source music envelopes; write a review bank by default.

--apply installs the reviewed bank. Native builds consume the resulting checked
in assets and require neither NumPy nor the SPC probe at runtime.
"""
from collections import Counter
from pathlib import Path
import argparse
import copy
import json
import re
import subprocess

import numpy as np

from build_midi_audio import frames, periodic, pitch
from build_spc_sequences import INSTRUMENTS
from review_midi_sfx_fit import (ROOT, RATE, FRAME, reference, render, metrics,
                               mixer_samples, features, fit_effect, patch_tokens, write_wav)


def source_adsr(song, src):
    spc = (ROOT / 'data/music/spc' / (song + '.spc')).read_bytes()
    regs = list(spc[0x10100:0x10180])
    found = Counter()
    for line in (ROOT / 'tools/spc_traces' / (song + '.csv')).open():
        _, reg, value = map(int, line.split(','))
        if reg < 128:
            regs[reg] = value
        if reg == 0x4c:
            for ch in range(8):
                at = ch * 16
                if value >> ch & 1 and regs[at + 4] == src:
                    found[tuple(regs[at + 5:at + 8])] += 1
    return found.most_common(1)[0][0]


def envelope_events(curve, tolerance=7, max_segments=6):
    """Approximate the measured 60-Hz envelope with native linear ramps."""
    values = np.rint(curve).astype(int)
    events = []
    start = 0
    while start < len(values) and len(events) // 2 < max_segments:
        chosen = None
        # Prefer a long segment whose actual saturated integer ramp fits.
        for end in range(len(values), start, -1):
            span = end - start
            level = int(values[start])
            if span == 1:
                step = 0
            else:
                x = np.arange(span)
                step = int(np.clip(round(float(x @ (values[start:end] - level)) / max(float(x @ x), 1)), -128, 127))
            modeled = np.clip(level + np.arange(span) * step, 0, 255)
            if max(abs(modeled - values[start:end])) <= tolerance:
                chosen = end, level, step
                break
        end, level, step = chosen
        events.append([start, 'PC_ENV_VOL', level])
        if step or start:
            events.append([start, 'PC_ENV_SPEED', step])
        start = end
    if start < len(values):
        # Preserve the measured final sustain, rather than extend the last ramp.
        events += [[start, 'PC_ENV_VOL', int(values[start])], [start, 'PC_ENV_SPEED', 0]]
    return events


def render_envelope(events, count):
    level, speed = 255, 0
    by_frame = {}
    for t, cmd, value in events:
        by_frame.setdefault(t, []).append((cmd, value))
    result = []
    for t in range(count):
        level = min(255, max(0, level + speed))
        for cmd, value in by_frame.get(t, []):
            if cmd == 'PC_ENV_VOL': level = value
            elif cmd == 'PC_ENV_SPEED': speed = value
        result.append(level)
    return np.array(result)


def listening(path, blocks):
    normalized = [a / max(float(np.sqrt(np.mean(a * a))), 1e-12) for a in blocks]
    gain = .6 / max(max(abs(a)) for a in normalized)
    write_wav(path, np.concatenate([part for a in normalized for part in (a * gain, np.zeros(RATE // 4))]))


def write_assets(fit, text, out):
    for p, (_, events, end) in fit['patches'].items():
        if p in fit.get('patch_aliases',{}):continue
        body = '\n   '.join(patch_tokens(events, end,int(p)not in fit.get('compact_ends',[])))
        if int(p)==42:body=body.replace('PC_WAVE,16,','PC_WAVE,MB_ALT_RHYTHM_WAVE,')
        text,count=re.subn(rf'(const char patch{int(p):02d}\[\] PROGMEM = \{{).*?(\n\}};)',lambda m:m[1]+'\n   '+body+m[2],text,flags=re.S)
        if not count:
            assert 41<=int(p)<=61
            at=text.index('const struct PatchStruct patches[]')
            text=text[:at]+f'const char patch{int(p):02d}[] PROGMEM = {{\n   {body}\n}};\n'+text[at:]
    # The resident prefix has room for this data; keeping it there avoids
    # crossing the arena's next 256-byte wave-alignment boundary.
    if '61'in fit['patches']:
        if '#ifndef MB_RESIDENT_MIDI\nconst char patch61[]'not in text:
            text=re.sub(r'(const char patch61\[\] PROGMEM = \{.*?\n\};)',
                        '#ifndef MB_RESIDENT_MIDI\n'+r'\1'+'\n#else\nextern const char patch61[] PROGMEM;\n#endif',text,flags=re.S)
        _,events,end=fit['patches']['61']
        tokens=','.join(t.rstrip(',')for t in patch_tokens(events,end,True))
        (out/'menu_melody_patch.inc').write_text('/* Generated source-based menu pluck envelope. */\n   .byte '+tokens+'\n')
    table='const struct PatchStruct patches[] PROGMEM = {\n'
    intro_unused={7,8,16,20,39} if fit.get('hurry_voice_wave') else set()
    for p in sorted(map(int,fit['patches'])):
        typ=fit['patches'][str(p)][0];alias=fit.get('patch_aliases',{}).get(str(p),p)
        wave='MB_ALT_RHYTHM_WAVE' if p==42 else fit['patch_waves'][str(p)]
        row=f'   {{{typ},patch{int(alias):02d},{wave}}},\n'
        if p in (36,37,38):table+='#ifdef MEGABOMBER_INTRO\n'+row+'#else\n   {0,0,0},\n#endif\n'
        elif p in intro_unused:table+='#ifdef MEGABOMBER_INTRO\n   {0,0,0},\n#else\n'+row+'#endif\n'
        else:table+=row
    text=text[:text.index('const struct PatchStruct patches[]')]+table+'};\n'
    (out / 'patches.inc').write_text(text)
    wave_text='/* Generated source-derived MIDI wave bank; see tools/finish_midi_audio.py. */\n'
    def page(samples):
        return ''.join('   .byte '+','.join(f'0x{v & 255:02x}' for v in samples[i:i+16])+'\n' for i in range(0,256,16))
    for i,samples in enumerate(fit['waves']):
        wave_text+=f'/* wave {i}: signed, one cycle */\n'
        if i==20:wave_text+='#if MB_ALT_RHYTHM_WAVE == 20\n#include "music/alternate_rhythm_wave.inc"\n#else\n'+page(samples)+'#endif\n'
        elif i==22:wave_text+='#ifdef MEGABOMBER_INTRO\n'+page(samples)+'#elif MB_ALT_RHYTHM_WAVE == 22 || !defined(MB_ALT_RHYTHM_WAVE)\n#include "music/alternate_rhythm_wave.inc"\n#else\n'+page(samples)+'#endif\n'
        elif i==23 and fit.get('hurry_voice_wave'):wave_text+='#ifdef MEGABOMBER_INTRO\n'+page(samples)+'#else\n#include "music/hurry_voice_wave.inc"\n#endif\n'
        elif i>=23:wave_text+='#ifdef MEGABOMBER_INTRO\n'+page(samples)+'#endif\n'
        else:wave_text+=page(samples)
    (out/'midi_waves.inc').write_text(wave_text)
    if fit.get('hurry_voice_wave'):
        (out/'hurry_voice_wave.inc').write_text('/* Approved source-derived hurry vowel. */\n'+page(fit['hurry_voice_wave']['samples']))
    if fit.get('pause_pitch_steps'):
        data='/* Source pause steps, exclusive end field and 16-bit increment. */\n'
        for p,label in [('16','Lower'),('39','Upper')]:
            points=fit['pause_pitch_steps'][p];data+=f'MidiPause{label}:\n'
            for i,(field,step) in enumerate(points):
                end=points[i+1][0] if i+1<len(points) else 255
                data+=f'   .byte {end},{step&255},{step>>8}\n'
        (out/'pause_pitch_steps.inc').write_text(data)
    (out / 'fit.json').write_text(json.dumps(fit, indent=2) + '\n')
    drums='/* Generated music-only percussion; packed before the aligned wave bank. */\n'
    for p in range(47,55):
        if str(p)not in fit['patches']:continue
        _,events,end=fit['patches'][str(p)]
        tokens=','.join(t.rstrip(',')for t in patch_tokens(events,end,p not in fit.get('compact_ends',[])))
        drums+=f'.global patch{p}\npatch{p}:\n   .byte {tokens}\n'
    (out/'percussion_patches.inc').write_text(drums)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--apply', action='store_true')
    parser.add_argument('--baseline', type=Path, help='explicit fitting seed, e.g. the approved SFX snapshot')
    parser.add_argument('--output', type=Path, default=ROOT / 'build/midi-audio-complete')
    args = parser.parse_args()
    out = args.output.resolve(); out.mkdir(parents=True, exist_ok=True)
    base = json.loads((args.baseline or ROOT / 'tools/audio_review/fit.json').read_text())
    approved_path=ROOT/'data/music/approved_sfx_profile.json'
    if approved_path.exists():
        approved=json.loads(approved_path.read_text())
        base['patches'].update(approved['patches'])
        base['patch_waves'].update(approved['patch_waves'])
        for page,samples in approved['waves'].items():base['waves'][int(page)]=samples
    proposed = copy.deepcopy(base)
    report = {'remaining_effects': {}, 'music_instruments': {}, 'new_cues': {}}
    candidates = np.arange(256)
    templates = []
    for param in candidates:
        audio = mixer_samples(None, 0, 110, 16384, noise_param=int(param))[0].astype(float) - 128
        templates.append(features(audio, 60)[4:56].mean(axis=0))
    templates = np.array(templates)
    for name in ('cartmove', 'cartstop', 'throw', 'jump', 'deathvoice', 'stuckvoice'):
        p = base['effects'][name]['patch']; before = render(base, p)
        waves = [None]
        if base['patches'][str(p)][0] == 2:
            info = frames(reference(name))
            chosen = sorted(info, key=lambda f: f[0] * max(f[2], .1), reverse=True)[:5]
            for _, freq, confidence, block in chosen:
                if confidence < .3: continue
                for shift in (.5, 1., 2.):
                    if 65 < freq * shift < 3500:
                        waves.append(periodic(block, freq * shift))
        trials = []
        for page in waves:
            trial = copy.deepcopy(base)
            if page is not None:
                trial['waves'][base['patch_waves'][str(p)]] = page
            result, events, src, _, pcm = fit_effect(trial, name, templates, candidates,
                                                    baseline_override=before, fixed_pitch_path=p == 11)
            # Check generalization across retained phase/countdown states.
            trial['patches'][str(p)][1] = events
            deltas = []
            for retained in (0, 17, 254) if result['noise'] else (0, 12345, 53117):
                kw = {'divider': retained} if result['noise'] else {'phase': retained}
                old_score = metrics(src, render(base, p, **kw), base['patches'][str(p)][2])
                score = metrics(src, render(trial, p, **kw), base['patches'][str(p)][2])
                deltas.append(1 - score['spectral_distance_mean'] / old_score['spectral_distance_mean'])
            result['retained_state_min_reduction'] = min(deltas)
            result['passes_objective_gate'] &= min(deltas) > .01
            trials.append((result, trial, pcm))
        passing = [t for t in trials if t[0]['passes_objective_gate']]
        best = min(passing or trials, key=lambda t: t[0]['candidate']['spectral_distance_mean'])
        result, trial, pcm = best
        if passing:
            proposed['patches'][str(p)] = trial['patches'][str(p)]
            wi = base['patch_waves'][str(p)]
            if not result['noise']: proposed['waves'][wi] = trial['waves'][wi]
        report['remaining_effects'][name] = result
        listening(out / (name + '-listening.wav'), [reference(name), before, render(proposed, p)])
        print('SFX', name, 'accepted', bool(passing), 'spectral delta', round(result['spectral_reduction_percent'], 1), flush=True)
    probe = out / 'spc_instrument_probe'
    subprocess.run(['g++', '-O2', '-std=c++11', ROOT / 'tools/spc_instrument_probe.cpp',
                    ROOT / 'tools/vendor/snes_spc/snes_spc/SPC_DSP.cpp', '-o', probe], check=True)
    for index, (name, (song, src, period)) in enumerate(INSTRUMENTS.items()):
        adsr = source_adsr(song, src)
        rows = subprocess.check_output([probe, ROOT / 'data/music/spc' / (song + '.spc'),
                                       str(src), *map(str, adsr), '4096', '240'], text=True)
        target = np.array([int(line.split(',')[1]) for line in rows.splitlines()]) * 220 / 127
        p = str(27 + index)
        old = base['patches'][p]
        events = envelope_events(target)
        wi = base['patch_waves'][p]
        new_events = [[0, 'PC_WAVE', wi]] + events
        old_env = render_envelope(old[1], 240)
        new_env = render_envelope(new_events, 240)
        before_error = float(np.sqrt(np.mean((old_env - target) ** 2)))
        after_error = float(np.sqrt(np.mean((new_env - target) ** 2)))
        accepted = after_error < before_error
        if accepted: proposed['patches'][p] = [old[0], new_events, old[2]]
        report['music_instruments'][name] = {'patch': int(p), 'source_adsr': list(adsr),
            'envelope_RMSE_before': before_error, 'envelope_RMSE_after': after_error,
            'accepted': accepted, 'commands_before': len(old[1]), 'commands_after': len(new_events)}
        print('MUSIC', name, 'accepted', accepted, 'envelope RMSE', round(before_error, 2), '->', round(after_error, 2), flush=True)
    # A short falling cue makes the formerly silent draw-game voice event
    # audible without trying to render spoken words on a fixed wavetable.
    proposed['patches']['41'] = [2, [[0, 'PC_PITCH', 74], [0, 'PC_ENV_VOL', 208],
        [0, 'PC_ENV_SPEED', -5], [8, 'PC_PITCH', 69], [16, 'PC_PITCH', 65]], 36]
    proposed['patch_waves']['41'] = proposed['patch_waves']['40']
    alternate_profile=ROOT/'data/music/alternate_instruments.json'
    if alternate_profile.exists():
        profile=json.loads(alternate_profile.read_text())
        proposed['patches'].update(profile['patches'])
        proposed['patch_waves'].update(profile['patch_waves'])
    melee_profile=ROOT/'data/music/bombing_melee_instruments.json'
    if melee_profile.exists():
        profile=json.loads(melee_profile.read_text())
        proposed['patches'].update(profile['patches'])
        proposed['patch_waves'].update(profile['patch_waves'])
        for slot,samples in profile['waves'].items():proposed['waves'][int(slot)]=samples
        proposed['compact_ends']=profile.get('compact_ends',[])
        proposed['patch_aliases']=profile.get('patch_aliases',{})
        proposed['bell_pitch_curves']=profile.get('bell_pitch_curves',{})
    wave_profile=ROOT/'data/music/alternate_rhythm_wave.json'
    if wave_profile.exists():
        wave=json.loads(wave_profile.read_text())
        proposed['alternate_rhythm_wave']={'slot':wave['slot'],'samples':wave['samples'],'patch':42}
    approved_round2=ROOT/'data/music/approved_sfx_round2.json'
    if approved_round2.exists():
        profile=json.loads(approved_round2.read_text())
        proposed['patches'].update(profile['patches']);proposed['patch_waves'].update(profile['patch_waves'])
        proposed['effects'].update(profile['effects'])
        for key in ('hurry_voice_wave','pause_pitch_steps'):proposed[key]=profile[key]
    menu_profile=ROOT/'data/music/menu_title_tones.json'
    if menu_profile.exists():
        profile=json.loads(menu_profile.read_text())
        for slot,samples in profile['waves'].items():proposed['waves'][int(slot)]=samples
    menu_envelopes=ROOT/'data/music/menu_title_envelopes.json'
    if menu_envelopes.exists():
        proposed['patches'].update(json.loads(menu_envelopes.read_text())['patches'])
    menu_melody=ROOT/'data/music/menu_melody.json'
    if menu_melody.exists():
        profile=json.loads(menu_melody.read_text())
        proposed['patches'].update(profile['patches']);proposed['patch_waves'].update(profile['patch_waves'])
    report['new_cues']['draw'] = {'patch': 41, 'seconds': .6, 'speech': False}
    write_wav(out / 'draw-cue.wav', render(proposed, 41))
    text = (ROOT / 'data/patches.inc').read_text()
    write_assets(proposed, text, out)
    report['apply'] = args.apply
    (out / 'fit-report.json').write_text(json.dumps(report, indent=2) + '\n')
    if args.apply:
        import shutil
        for src, dst in [('patches.inc', 'data/patches.inc'), ('midi_waves.inc', 'data/midi_waves.inc'), ('fit.json', 'tools/audio_review/fit.json'),('percussion_patches.inc','data/music/percussion_patches.inc'),('hurry_voice_wave.inc','data/music/hurry_voice_wave.inc'),('pause_pitch_steps.inc','data/music/pause_pitch_steps.inc'),('menu_melody_patch.inc','data/music/menu_melody_patch.inc')]:
            if (out/src).exists():shutil.copy2(out / src, ROOT / dst)


if __name__ == '__main__':
    main()
