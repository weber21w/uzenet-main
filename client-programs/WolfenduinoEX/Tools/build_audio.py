"""Render bundled Uzebox arrangements offline and encode MegaBomber ADPCM.

No MIDI or patch interpreter is linked into the game. Optional mono/stereo
PCM WAV replacements live in Assets/Audio/{music,sfx}/<name>.wav.
"""
from pathlib import Path
import hashlib
import json
import re
import struct
import wave
import numpy as np
from adpcm_codec import encode_adpcm4_fast16, encode_precedent
import make_wolfpak as pak

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'build/audio'
RATE = 15180
FRAME = 253


def patches():
    text = pak._read_text_with_local_includes(ROOT / 'DataHeaders/Data_Audio.h')
    # PATCH_END takes two bytes in the source, including nonzero final delays.
    result = {}
    for name, body in re.findall(r'const\s+char\s+(\w+)\s*\[\]\s+PROGMEM\s*=\s*\{(.*?)\};', text, re.S):
        body = re.sub(r'/\*.*?\*/|//[^\n]*', '', body, flags=re.S)
        tokens = re.findall(r'PC_\w+|PATCH_END|0x[\da-fA-F]+|-?\d+', body)
        values = [pak.PATCH_SYMBOLS[t] if t in pak.PATCH_SYMBOLS else int(t, 0) & 255 for t in tokens]
        if len(values) % 3 == 2 and values[-1] == 255:
            values.append(0)
        if len(values) % 3:
            raise ValueError(f'{name}: incomplete command')
        result[name] = list(zip(values[0::3], values[1::3], values[2::3]))
    return result


class Voice:
    def __init__(self, noise=False):
        self.noise = noise
        self.phase = 0.0
        self.active = False
        self.patch = []
        self.vol = 255
        self.expression = 255
        self.program = 0
        self.rng = np.random.default_rng(644)

    def start(self, patch, note, volume):
        if volume == 0:
            self.hold = False
            if self.env_step == 0:
                self.active = False
            return
        self.patch, self.note, self.note_vol = patch, note, volume
        self.active = True
        self.env, self.env_step, self.wave = 255, 0, 0
        self.pc, self.age = 0, 0
        self.wait = patch[0][0] if patch else 0
        self.hold = False
        self.tremolo, self.tremolo_rate, self.tremolo_pos = 0, 24, 0
        self.noise_param = 1

    def render(self, waves):
        if not self.active:
            return np.zeros(FRAME)
        if not self.hold:
            while self.pc < len(self.patch) and self.age == self.wait:
                _, cmd, value = self.patch[self.pc]
                self.pc += 1
                if cmd == 255:
                    break
                if cmd == 0: self.env_step = value if value < 128 else value-256
                elif cmd == 1: self.noise_param = value
                elif cmd == 2: self.wave = value
                elif cmd == 3: self.note += value
                elif cmd == 4: self.note -= value
                elif cmd == 5: self.active = False
                elif cmd == 6: self.hold = True
                elif cmd == 7: self.env = value
                elif cmd == 8: self.note = value
                elif cmd == 9: self.tremolo = value
                elif cmd == 10: self.tremolo_rate = value
                else: raise ValueError(f'Offline renderer needs command {cmd}')
                self.age = 0
                if self.pc < len(self.patch): self.wait = self.patch[self.pc][0]
            self.age += 1
        if not self.active:
            return np.zeros(FRAME)
        gain = self.note_vol * self.vol * self.expression * self.env / (255.0**4)
        gain *= 1.0 - self.tremolo / 255 * (0.5 + 0.5 * np.sin(self.tremolo_pos * np.pi / 128))
        self.tremolo_pos = (self.tremolo_pos + self.tremolo_rate) & 255
        if self.noise:
            divider = max(1, self.noise_param >> 1)
            samples = np.repeat(self.rng.choice([-100, 100], size=(FRAME+divider-1)//divider), divider)[:FRAME]
        else:
            step = 440 * 2**((self.note-69)/12) * 256 / RATE
            positions = (self.phase + np.arange(FRAME) * step).astype(np.int64) & 255
            samples = waves[self.wave][positions]
            self.phase = (self.phase + FRAME * step) % 256
        if not self.hold: self.env = max(0, min(255, self.env + self.env_step))
        return samples * gain


def render_music(data, patch_list, waves):
    voices = [Voice(i == 3) for i in range(5)]
    pos, delay, loop_sample = 0, 0, 0
    frames = []
    for frame in range(60 * 600):
        if delay: delay -= 1
        while delay == 0:
            if pos >= len(data): raise ValueError('Music ends without a marker')
            byte = data[pos]; pos += 1
            kind = byte >> 5
            if kind < 5:
                value = data[pos]; pos += 1
                note, volume = value & 127, ((byte & 31) | ((value & 128) >> 2)) * 4
                patch = note if kind == 3 else voices[kind].program
                voices[kind].start(patch_list[patch], note, volume)
            elif kind == 5:
                voices[byte & 7].program = data[pos]; pos += 1
            elif kind == 6:
                marker = byte & 3
                if marker in (0, 2):
                    pcm = np.clip(128 + np.concatenate(frames) * 0.85, 0, 255).astype(np.uint8).tobytes()
                    return pcm, loop_sample if marker == 0 else None
                if marker == 1: loop_sample = frame * FRAME
                else:
                    delay = ((byte >> 2) & 7) + 1
                    if delay == 8: delay = data[pos]; pos += 1
            elif byte == 255: raise ValueError('Unsupported compressed event')
            else:
                voice = voices[byte & 7]
                attr = ['vol', 'expression', 'tremolo', 'tremolo_rate'][(byte >> 3) & 3]
                setattr(voice, attr, data[pos] * (2 if attr in ('vol', 'expression') else 1)); pos += 1
        frames.append(sum(v.render(waves) for v in voices))
    raise ValueError('Song exceeds ten minutes')


def wav_override(kind, name, fallback):
    path = ROOT / 'Assets/Audio' / kind / (name + '.wav')
    if not path.exists(): return fallback, 'bundled Uzebox arrangement'
    with wave.open(str(path), 'rb') as f:
        rate, channels, width = f.getframerate(), f.getnchannels(), f.getsampwidth()
        raw = f.readframes(f.getnframes())
    if width == 1: values = np.frombuffer(raw, np.uint8).astype(float)-128
    elif width == 2: values = np.frombuffer(raw, '<i2').astype(float)/256
    else: raise ValueError(f'{path}: use 8/16-bit PCM WAV')
    values = values.reshape(-1, channels).mean(axis=1)
    values = np.interp(np.arange(round(len(values)*RATE/rate))*rate/RATE, np.arange(len(values)), values)
    return np.clip(values+128, 0, 255).astype(np.uint8).tobytes(), str(path.relative_to(ROOT))


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    source_paths = [ROOT/'DataHeaders'/n for n in ('Data_Audio.h', 'MusicPatches.inc', 'music-compressed.inc', 'sounds.inc')]
    source_paths += [Path(__file__), ROOT/'Tools/adpcm_codec.py']
    source_paths += sorted((ROOT/'Assets/Audio').rglob('*.wav'))
    source_paths += sorted((ROOT/'Assets/Audio').rglob('*.json'))
    digest = hashlib.sha256(b''.join(p.read_bytes() for p in source_paths)).hexdigest()
    record_path = OUT/'audio.json'
    if record_path.exists() and json.loads(record_path.read_text()).get('source_sha256') == digest and (ROOT/'DataHeaders/WolfAudioGenerated.h').exists():
        print('ADPCM assets are current'); return
    streams = patches()
    text = (ROOT/'DataHeaders/Data_Audio.h').read_text()
    names = pak._parse_patch_table_stream_names(text, 'Data_Audio.h')
    patch_list = [streams[n] for n in names]
    wave_values = []
    for line in (ROOT/'DataHeaders/sounds.inc').read_text().splitlines():
        if '.byte' in line: wave_values += [int(x.strip(), 0) for x in line.split('.byte')[1].split(';')[0].split(',') if x.strip()]
    waves = np.array(wave_values, np.uint8).view(np.int8).reshape(-1, 256)
    music_rows, records = [], []
    for index, (name, data) in enumerate(pak.parse_music_arrays(ROOT/'DataHeaders/music-compressed.inc')):
        stem = name.removesuffix('_mus')
        override = ROOT/'Assets/Audio/music'/f'{stem}.wav'
        if override.exists():
            pcm, source = wav_override('music', stem, b'')
            loop = 0
            sidecar = override.with_suffix('.json')
            if sidecar.exists():
                meta = json.loads(sidecar.read_text())
                loop = meta.get('loop_sample', 0)
                if loop is not None:
                    if meta.get('rate') != RATE or not isinstance(loop, int) or not 0 <= loop < len(pcm):
                        raise ValueError(f'{sidecar}: invalid loop point/rate')
        else:
            pcm, loop = render_music(data, patch_list, waves)
            source = 'bundled Uzebox arrangement'
        # Each independently encoded segment restarts the decoder at 128/state 0.
        split = 0 if loop is None else loop
        intro = encode_adpcm4_fast16(pcm[:split])
        body = encode_adpcm4_fast16(pcm[split:])
        encoded = intro + body
        (OUT/f'music{index:02}.ad4').write_bytes(encoded)
        music_rows.append((len(encoded), 0xffffffff if loop is None else len(intro)))
        records.append(dict(name=name, bytes=len(encoded), seconds=len(pcm)/RATE, source=source, loop_sample=loop, loop_byte=(None if loop is None else len(intro))))
        print(f'{name}: {len(pcm)/RATE:.1f}s, {len(encoded)} bytes', flush=True)
    blob, sfx_rows, by_name, sfx_records = bytearray(), [], {}, []
    for name in names[20:]:
        if name in by_name: sfx_rows.append(by_name[name]); continue
        v = Voice(); v.start(streams[name], 80, 255)
        samples = []
        for _ in range(600):
            samples.append(v.render(waves))
            if not v.active or v.pc == len(v.patch): break
        pcm = np.clip(128 + np.concatenate(samples)*0.8, 0, 255).astype(np.uint8).tobytes()
        pcm, source = wav_override('sfx', name.removeprefix('wolf_sfx_'), pcm)
        pcm_samples = len(pcm)
        pcm += bytes([128]) * ((-len(pcm)) % 8 + 16)
        encoded = encode_precedent(pcm, 2)
        if len(encoded) > 65535: raise ValueError(f'SFX too long: {name}')
        row = (len(blob), len(encoded))
        sfx_records.append(dict(name=name, source=source, samples=pcm_samples, offset=row[0], bytes=row[1]))
        by_name[name] = row; sfx_rows.append(row); blob.extend(encoded)
    (OUT/'sfx.ad2').write_bytes(blob)
    if len(blob) > 0x20000: raise ValueError('SFX exceed reserved 128 KiB')
    assert music_rows[20][0] <= 5*65536 and music_rows[22][0] <= 5*65536, 'Resident music exceeds its five-bank reservation'
    header = ['/* Generated by Tools/build_audio.py. */', '#ifndef WOLF_AUDIO_GENERATED_H', '#define WOLF_AUDIO_GENERATED_H',
              '#define WOLF_AUDIO_SFX_BASE 0x20000UL', '#define WOLF_AUDIO_MUSIC_BASE 0x40000UL',
              f'#define WOLF_AUDIO_SFX_BYTES {len(blob)}UL', f'#define WOLF_AUDIO_MUSIC_MAX_BYTES {max(r[0] for r in music_rows)}UL',
              '#define WOLF_AUDIO_REQUIRED_BANKS 50',
              '#define WOLF_AUDIO_VICTORY_SONG 20', '#define WOLF_AUDIO_ENDLEVEL_SONG 22',
              f'#define WOLF_AUDIO_VICTORY_BYTES {music_rows[20][0]}UL', f'#define WOLF_AUDIO_ENDLEVEL_BYTES {music_rows[22][0]}UL',
              'typedef struct { uint32_t bytes, loop; } WolfAudioSong;',
              'typedef struct { uint32_t offset; uint16_t bytes; } WolfAudioEffect;',
              'static const WolfAudioSong WolfAudio_songs[] PROGMEM = {']
    header += [f'{{{size}UL,{loop}UL}},' for size, loop in music_rows]
    header += ['};', 'static const WolfAudioEffect WolfAudio_effects[] PROGMEM = {']
    header += [f'{{{offset}UL,{size}}},' for offset, size in sfx_rows]
    header += ['};', '#endif']
    (ROOT/'DataHeaders/WolfAudioGenerated.h').write_text('\n'.join(header)+'\n')
    record_path.write_text(json.dumps(dict(source_sha256=digest, rate=RATE, music=records, effects=sfx_records, sfx_bytes=len(blob), sfx_slots=len(sfx_rows),
                                         required_spi_banks=50), indent=2)+'\n')


if __name__ == '__main__': main()
