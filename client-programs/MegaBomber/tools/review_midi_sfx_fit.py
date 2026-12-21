#!/usr/bin/env python3
"""Make bounded, non-destructive MIDI SFX fitting experiments and A/B audio.

NumPy is an offline dependency only. Nothing under data/ is modified. Candidates
use the current five-voice ABI, stock pitches, existing waves and command sets.
The integer renderer models isolated FX; it does not qualify music contention,
scanline sample placement, analog output or subjective sound quality.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import wave

import numpy as np

ROOT = Path(__file__).resolve().parents[1]
# EngineInit and the Mode-1 title override the kernel's 0x6f default.
RATE, FRAME, MASTER = 15180, 253, 128


def reference(name):
    with wave.open(str(ROOT / 'tools/audio_reference' / (name + '.wav'))) as f:
        assert f.getframerate() == RATE and f.getsampwidth() == 2 and f.getnchannels() == 1
        audio = np.frombuffer(f.readframes(f.getnframes()), '<i2').astype(float) / 32768
    active = np.flatnonzero(np.abs(audio) > .005)
    return audio[active[0]:active[-1] + 1] if len(active) else audio


def write_wav(path, samples):
    with wave.open(str(path), 'wb') as f:
        f.setparams((1, 2, RATE, 0, 'NONE', 'not compressed'))
        f.writeframes(np.rint(np.clip(samples, -1, 1) * 32767).astype('<i2').tobytes())


def mixer_samples(wave_page, step, volume, count, phase=0, barrel=0x101,
                  divider=0, noise_param=None, legacy_noise_flash=None):
    """One active channel, including signed multiply truncation and DAC bias.

    A TriggerFx resets the noise barrel and params, but not its divider or a
    tonal oscillator's phase. Zero phase/divider are explicit audition fixtures.
    """
    if noise_param is None:
        positions = phase + np.arange(1, count + 1) * step
        signed = np.asarray(wave_page, dtype=np.int64)[(positions >> 8) & 255]
        pcm = np.clip(128 + ((signed * volume) >> 8), 0, 255).astype(np.uint8)
        return pcm, int(positions[-1]) & 65535, barrel, divider
    pcm = np.empty(count, dtype=np.uint8)
    for i in range(count):
        pcm[i] = 128 + (-(volume >> 1) if barrel & 1 else volume >> 1)
        if divider < 2:
            feedback = (barrel ^ (barrel >> 1)) & 1
            barrel = (barrel >> 1) | (feedback << 14)
            if not noise_param & 1:
                barrel = (barrel & ~64) | (feedback << 6)
            divider = noise_param
        else:
            divider -= 2
            if legacy_noise_flash is not None:
                # Released mixer accidentally used LPM ZL,Z for three delay
                # slots. Its old flash contents therefore become timer state.
                high = (-(volume >> 1) if barrel & 1 else volume >> 1) & 255
                for _ in range(3):
                    divider = legacy_noise_flash[(high << 8) | divider]
    return pcm, phase, barrel, divider


def render(fit, patch, phase=0, divider=0, envelopes=None, legacy_noise_flash=None):
    typ, events, end = fit['patches'][str(patch)]
    slot=fit['patch_waves'][str(patch)]
    hurry=fit.get('hurry_voice_wave')
    page=hurry['samples'] if hurry and slot==hurry['slot'] and patch==7 else fit['waves'][slot]
    steps = fit['steps']
    env, speed, note, param, barrel = 255, 0, 80, 1, 0x101
    scheduled = {}
    for t, cmd, value in events:
        scheduled.setdefault(t, []).append((cmd, value))
    blocks = []
    for frame in range(end):
        env = min(255, max(0, env + speed))
        for cmd, value in scheduled.get(frame, []):
            if cmd == 'PC_ENV_VOL':
                env = value
            elif cmd == 'PC_ENV_SPEED':
                speed = value
            elif cmd == 'PC_PITCH':
                note = value
            elif cmd == 'PC_NOISE_PARAMS':
                param = value
            elif cmd == 'PC_WAVE':
                assert typ != 2, 'The fixed fifth voice ignores PC_WAVE'
                page = fit['waves'][value]
            else:
                raise ValueError(cmd)
        if envelopes is not None:
            env = int(envelopes[frame])
        volume = (((255 * env + 256) >> 8) * MASTER + 256) >> 8
        if not env:
            volume = 0
        block, phase, barrel, divider = mixer_samples(
            page, steps[note], volume, FRAME, phase, barrel, divider,
            param if typ == 1 else None, legacy_noise_flash)
        blocks.append((block.astype(float) - 128) / 128)
    return np.concatenate(blocks)


def bank(nfft):
    # Log-spaced integrated power bands retain low-frequency body and HF tails.
    freq = np.fft.rfftfreq(nfft, 1 / RATE)
    edges = np.r_[0, np.geomspace(45, RATE / 2, 34)]
    matrix = np.array([(freq >= a) & (freq < b) for a, b in zip(edges, edges[1:])], float)
    matrix[-1, -1] = 1
    return matrix[matrix.any(axis=1)]


def features(audio, count, nfft=1024):
    padded = np.pad(audio, (nfft // 2, max(nfft, count * FRAME + nfft - len(audio))))
    blocks = np.array([padded[t * FRAME:t * FRAME + nfft] for t in range(count)])
    power = abs(np.fft.rfft(blocks * np.hanning(nfft), axis=1)) ** 2
    bands = power @ bank(nfft).T
    return np.sqrt(bands / np.maximum(bands.sum(axis=1, keepdims=True), 1e-15))


def rms_frames(audio, count):
    padded = np.pad(audio, (0, max(0, count * FRAME - len(audio))))[:count * FRAME]
    return np.sqrt(np.mean(padded.reshape(count, FRAME) ** 2, axis=1))


def budget_path(costs, max_runs, coordinates=None):
    """Viterbi smoothing with a change penalty and an explicit event budget."""
    count, states = costs.shape
    max_runs = min(count, max_runs)
    assert max_runs >= 1
    jump = np.zeros((states, states))
    if coordinates is not None:
        jump = .0015 * np.minimum(abs(coordinates[:, None] - coordinates[None, :]), 24)

    def solve(penalty):
        previous = costs[0].copy()
        back = np.empty((count, states), dtype=np.int16)
        for t in range(1, count):
            transition = previous[:, None] + jump + penalty
            np.fill_diagonal(transition, previous)
            parent = transition.argmin(axis=0)
            back[t] = parent
            previous = costs[t] + transition[parent, np.arange(states)]
        path = np.empty(count, dtype=int)
        path[-1] = previous.argmin()
        for t in range(count - 1, 0, -1):
            path[t - 1] = back[t, path[t]]
        runs = 1 + np.count_nonzero(np.diff(path))
        return path, runs

    path, runs = solve(0)
    if runs <= max_runs:
        return path
    low, high = 0., 1.
    while solve(high)[1] > max_runs:
        high *= 2
    for _ in range(22):
        middle = (low + high) / 2
        candidate, runs = solve(middle)
        if runs <= max_runs:
            high, path = middle, candidate
        else:
            low = middle
    assert 1 + np.count_nonzero(np.diff(path)) <= max_runs
    return path


def events_from_path(values, command):
    return [[t, command, int(v)] for t, v in enumerate(values) if t == 0 or v != values[t - 1]]


def patch_bytes(events):
    return 3 * len(events) + 5  # NOTE_CUT triple and PATCH_END pair


def metrics(source, audio, count):
    source_rms = rms_frames(source, count)
    weights = source_rms ** 2
    weights /= max(weights.sum(), 1e-15)
    distances = []
    for nfft in (512, 2048):  # Independent resolutions from the 1024-point fitter.
        distances.append(float(weights @ np.sum((features(source, count, nfft) - features(audio, count, nfft)) ** 2, axis=1)))
    actual_rms = rms_frames(audio, count)
    gain = np.linalg.norm(actual_rms) / max(np.linalg.norm(source_rms), 1e-15)
    envelope_error = float(np.linalg.norm(actual_rms - gain * source_rms) / max(np.linalg.norm(gain * source_rms), 1e-15))
    return {'spectral_distance_512': distances[0], 'spectral_distance_2048': distances[1],
            'spectral_distance_mean': float(np.mean(distances)), 'envelope_relative_error': envelope_error,
            'rms': float(np.sqrt(np.mean(audio ** 2))), 'peak': float(max(abs(audio)))}


def fit_effect(fit, name, templates, noise_candidates=None, baseline_override=None, fixed_pitch_path=False):
    p = fit['effects'][name]['patch']
    typ, old_events, end = fit['patches'][str(p)]
    assert typ in (1, 2)
    source = reference(name)
    baseline = render(fit, p) if baseline_override is None else baseline_override
    reference_rms = rms_frames(source, end)
    weights = reference_rms ** 2 / max(reference_rms.max() ** 2, 1e-15)
    target = features(source, end)
    command = 'PC_NOISE_PARAMS' if typ == 1 else 'PC_PITCH'
    old_runs = sum(cmd == command for _, cmd, _ in old_events)
    # Fix an absent initial pitch without growing the patch: use the same
    # maximum number of pitch commands, now starting explicitly at frame zero.
    candidates = (np.arange(1, 256, 2) if noise_candidates is None else noise_candidates) if typ == 1 else np.arange(24, 109)
    if typ == 1:
        model = templates
    else:
        page = fit['waves'][fit['patch_waves'][str(p)]]
        model = []
        for note in candidates:
            audio = mixer_samples(page, fit['steps'][note], 111, 4096)[0].astype(float) - 128
            model.append(features(audio, 12)[3:11].mean(axis=0))
        model = np.array(model)
    costs = ((target[:, None, :] - model[None, :, :]) ** 2).sum(axis=2) * weights[:, None]
    if fixed_pitch_path:
        new_events = [[t, cmd, value] for t, cmd, value in old_events if cmd == command]
    else:
        path = budget_path(costs, max(1, old_runs), None if typ == 1 else candidates)
        new_events = events_from_path(candidates[path], command)
    # Fit envelopes against the actual integer oscillator/noise at full volume.
    temporary = json.loads(json.dumps(fit))
    temporary['patches'][str(p)][1] = new_events
    full = render(temporary, p, envelopes=np.full(end, 255))
    full_rms = rms_frames(full, end)
    baseline_rms = rms_frames(baseline, end)
    gain = np.linalg.norm(baseline_rms) / max(np.linalg.norm(reference_rms), 1e-15)
    levels = np.r_[np.arange(0, 256, 8), 255]
    volumes = ((((255 * levels + 256) >> 8) * MASTER + 256) >> 8).astype(float)
    volumes[0] = 0
    predicted = full_rms[:, None] * volumes[None, :] / MASTER
    env_costs = (predicted - gain * reference_rms[:, None]) ** 2
    env_budget = sum(cmd == 'PC_ENV_VOL' for _, cmd, _ in old_events)
    env_path = budget_path(env_costs, max(1, env_budget))
    new_events += events_from_path(levels[env_path], 'PC_ENV_VOL')
    new_events.sort(key=lambda event: event[0])
    temporary['patches'][str(p)][1] = new_events
    candidate = render(temporary, p)
    before, after = metrics(source, baseline, end), metrics(source, candidate, end)
    # A mathematical candidate is not a listening approval. Require both
    # independent spectral resolutions to improve and envelope error to hold.
    promising = (all(after[k] < before[k] * .97 for k in ('spectral_distance_512', 'spectral_distance_2048'))
                 and after['envelope_relative_error'] <= before['envelope_relative_error'] + .03)
    assert patch_bytes(new_events) <= patch_bytes(old_events)
    result = {'patch': p, 'noise': typ == 1, 'before': before, 'candidate': after,
              'patch_bytes_before': patch_bytes(old_events), 'patch_bytes_candidate': patch_bytes(new_events),
              'spectral_reduction_percent': 100 * (1 - after['spectral_distance_mean'] / before['spectral_distance_mean']),
              'passes_objective_gate': promising, 'listening_approved': False,
              'initial_pitch_before': next((v for t, cmd, v in old_events if t == 0 and cmd == 'PC_PITCH'), None)}
    return result, new_events, source, baseline, candidate


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT / 'build/midi-sfx-review')
    parser.add_argument('--published-map', type=int, default=2, choices=range(29))
    args = parser.parse_args()
    out = args.output.resolve()
    out.mkdir(parents=True, exist_ok=True)
    fit = json.loads((ROOT / 'tools/audio_review/fit.json').read_text())
    # The accepted release stays immutable while source fixes are reviewed.
    released = (ROOT / 'build/publish-midi-network-20261215/MGABMBER.UZE').read_bytes()
    release_report = json.loads((ROOT / 'build/publish-midi-network-20261215/build-report.json').read_text())
    offset = release_report['arena0_sector'] * 512 if args.published_map == 0 else (args.published_map + 1) * 61952
    old_flash = bytearray(released[offset + 512:offset + 61952] + b'\xff' * 4096)
    assert len(old_flash) == 65536
    boot_path = ROOT / 'default/Bootloader.hex'
    base = 0
    for line in boot_path.read_text().splitlines():
        record = bytes.fromhex(line[1:])
        assert line.startswith(':') and sum(record) & 255 == 0
        size, high, low, kind = record[:4]
        address = base + (high << 8) + low
        if kind == 0:
            assert 0xF000 <= address and address + size <= 65536
            old_flash[address:address + size] = record[4:4 + size]
        elif kind == 2:
            base = int.from_bytes(record[4:6], 'big') << 4
        elif kind == 4:
            base = int.from_bytes(record[4:6], 'big') << 16
    text = (ROOT / 'data/patches.inc').read_text()
    # Refuse stale fitting metadata, including hand edits to committed patches.
    from midi_audio_review import parse_patches
    parsed = parse_patches(text)
    for p, (_, events, end) in fit['patches'].items():
        expected = [tuple(e) for e in events] + [(end, 'PC_NOTE_CUT', 0)]
        assert parsed[int(p)][1] == expected, ('stale patch metadata', p)
    raw = [int(v, 16) for v in re.findall(r'0x([0-9a-fA-F]{2})', (ROOT / 'data/midi_waves.inc').read_text())]
    expected = [v & 255 for page in fit['waves'] for v in page]
    assert raw == expected, 'stale wave metadata'
    # Stationary spectra of the actual 15-bit LFSR, not a centroid heuristic.
    templates = []
    for param in range(1, 256, 2):
        audio = mixer_samples(None, 0, 110, 16384, noise_param=param)[0].astype(float) - 128
        templates.append(features(audio, 60)[4:56].mean(axis=0))
    templates = np.array(templates)
    proposed = json.loads(json.dumps(fit))
    report = {'reference_rate': RATE, 'samples_per_control_frame': FRAME, 'master_volume': MASTER,
              'fixture': 'isolated FX, phase/divider zero; no music or analog output',
              'production_assets_modified': False, 'extra_waves': 0, 'extra_runtime_channels': 0,
              'published_comparison_map': args.published_map,
              'published_package_sha256': hashlib.sha256(released).hexdigest(),
              'published_preview_bootloader_sha256': hashlib.sha256(boot_path.read_bytes()).hexdigest(),
              'patch_bank_sha256': hashlib.sha256((ROOT / 'data/patches.inc').read_bytes()).hexdigest(),
              'wave_bank_sha256': hashlib.sha256((ROOT / 'data/midi_waves.inc').read_bytes()).hexdigest(), 'effects': {}}
    montage, listening_montage = [], []
    names = ['plant', 'explode1', 'explode2', 'explode3', 'bounce', 'cartmove', 'cartstop', 'applause',
             'kick', 'cursor', 'pickup', 'throw', 'jump', 'select', 'back', 'teleport', 'bell']
    for name in names:
        result, events, source, baseline, candidate = fit_effect(fit, name, templates)
        released_audio = render(fit, result['patch'], legacy_noise_flash=old_flash)
        report['effects'][name] = result
        p = result['patch']
        if result['passes_objective_gate']:
            proposed['patches'][str(p)][1] = events
            body = '\n   '.join(patch_tokens(events, fit['patches'][str(p)][2]))
            text, n = re.subn(rf'(const char patch{p:02d}\[\] PROGMEM = \{{).*?(\n\}};)', lambda m: m[1] + '\n   ' + body + m[2], text, flags=re.S)
            assert n == 1
        # Audition at fixed, effect-wide gain, shared by source/before/after.
        gain = .6 / max(max(abs(source)), max(abs(baseline)), max(abs(candidate)), max(abs(released_audio)), .001)
        parts = [source * gain, baseline * gain, candidate * gain]
        comparison = np.concatenate([part for block in parts for part in (block, np.zeros(RATE // 4))])
        write_wav(out / (name + '-source-before-candidate.wav'), comparison)
        published_comparison = np.concatenate([part for block in (source * gain, released_audio * gain, candidate * gain)
                                               for part in (block, np.zeros(RATE // 4))])
        write_wav(out / (name + '-source-release-candidate.wav'), published_comparison)
        # A separate listening comparison removes overall level as a cue;
        # one gain per whole clip preserves its attack and decay dynamics.
        normalized = [block / max(float(np.sqrt(np.mean(block ** 2))), 1e-12)
                      for block in (source, released_audio, candidate)]
        match_gain = .6 / max(max(abs(block)) for block in normalized)
        matched = np.concatenate([part for block in normalized
                                  for part in (block * match_gain, np.zeros(RATE // 4))])
        write_wav(out / (name + '-listening.wav'), matched)
        if name in ('explode1', 'kick', 'pickup'):
            listening_montage.extend((matched, np.zeros(RATE // 2)))
        for suffix, block in zip(('source', 'before', 'candidate'), parts):
            write_wav(out / (name + '-' + suffix + '.wav'), block)
        if name in ('plant', 'explode1', 'bounce', 'kick', 'cursor', 'pickup'):
            montage.extend((published_comparison, np.zeros(RATE // 2)))
        print(name, 'gate=' + str(result['passes_objective_gate']),
              'spectral delta %.1f%%' % result['spectral_reduction_percent'],
              'bytes', result['patch_bytes_before'], '->', result['patch_bytes_candidate'], flush=True)
    report['proposed_changes'] = [n for n, r in report['effects'].items() if r['passes_objective_gate']]
    report['proposed_patch_bytes_saved'] = sum(r['patch_bytes_before'] - r['patch_bytes_candidate'] for r in report['effects'].values() if r['passes_objective_gate'])
    (out / 'candidate-patches.inc').write_text(text)
    (out / 'candidate-fit.json').write_text(json.dumps(proposed, indent=2) + '\n')
    (out / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
    write_wav(out / 'six-effects-source-before-candidate.wav', np.concatenate(montage))
    write_wav(out / 'three-effects-listening.wav', np.concatenate(listening_montage))
    (out / 'README.md').write_text(
        '# MIDI sound-effect fitting experiment\n\n'
        f'*-source-release-candidate plays SOURCE, RELEASED MIDI MAP{args.published_map}, then CANDIDATE, separated by silence.\n'
        '*-source-before-candidate isolates patch fitting: SOURCE, CURRENT PATCH + FIXED MIXER, then CANDIDATE.\n'
        '*-listening has SOURCE, RELEASED MIDI, CANDIDATE at equal whole-clip RMS for timbre comparison.\n'
        'Montage order: plant, explode1, bounce, kick, cursor, pickup.\n'
        'Three-effects listening montage order: explosion 1, kick, pickup.\n'
        'A fixed gain is applied to all three clips in each group; the source is not loudness matched.\n'
        'These are isolated integer-mixer software previews at the legacy fitting rate, not hardware captures.\n'
        'Oscillator phase and noise divider start at zero; actual retriggers retain them.\n'
        'Released-noise previews reproduce the defective timer using that map\'s exact flash bytes and bundled bootloader.\n'
        'Do not install candidate-patches.inc without listening, real-game capture and complete ROM validation.\n'
        'Only candidates passing both held-out spectral resolutions and the envelope guard enter that include.\n'
        'A passed numerical gate does not establish subjective improvement. All game and release assets are unchanged.\n')


def patch_tokens(events, end, cut_at_end=True):
    previous = 0
    for t, cmd, value in events:
        assert 0 <= t - previous <= 255
        yield f'{t - previous},{cmd},{value},'
        previous = t
    if cut_at_end:
        yield f'{end - previous},PC_NOTE_CUT,0,'
        yield '0,PATCH_END'
    else:
        yield f'{end - previous},PATCH_END'


if __name__ == '__main__':
    main()
