#!/usr/bin/env python3
"""Export complete current MIDI streams with the integer mixer preview model.

Looping songs play one complete cycle. No normalization, fade or music edits
are applied. The album adds a half-second gap between tracks, outside the
individual files. These are software synth previews, not hardware recordings.
"""
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess
import zipfile

import numpy as np

from midi_audio_review import Synth, stage, synth_for_song
from review_midi_sfx_fit import ROOT, RATE, FRAME, write_wav
from music_format import events as music_events

ORDER = ['TITLE', 'SETUP', 'PREGAME', 'STAGE', 'STAGE_CRITICAL', 'STAGE_ALT',
         'STAGE_ALT_CRITICAL', 'DRAW', 'TROPHY', 'MATCHWIN', 'PAUSE']
NAMES = {'TITLE': 'Bomberman Is Back', 'SETUP': 'Pre-Battle Preparations',
         'PREGAME': 'Ready', 'STAGE': 'Bombing Melee',
         'STAGE_CRITICAL': 'Bombing Melee (Critical)', 'STAGE_ALT': 'Extreme Chaos',
         'STAGE_ALT_CRITICAL': 'Extreme Chaos (Critical)', 'DRAW': 'Bad Luck',
         'TROPHY': 'Trophy', 'MATCHWIN': 'The Winner', 'PAUSE': 'Pause'}


def stream_end(raw):
    """Decode actual end/loop boundary instead of guessing listening duration."""
    rows=list(music_events(raw))
    ending=rows[-1]
    if ending.payload==b'\xff\x2f':return ending.frame,False
    assert ending.payload==b'\xff\x06\x01E'
    assert rows[0].frame==0 and rows[0].payload==b'\xff\x06\x01S'
    return ending.frame,True


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, default=ROOT/'build/midi-full-tracks')
    args = parser.parse_args(); out = args.output.resolve(); out.mkdir(parents=True, exist_ok=True)
    fit = json.loads((ROOT/'tools/audio_review/fit.json').read_text())
    patches = {int(k): (v[0], [tuple(e) for e in v[1]] + [(v[2], 'PC_NOTE_CUT', 0)], v[2])
               for k, v in fit['patches'].items()}
    bank = (ROOT/'data/MUSIC.DAT').read_bytes()
    header = (ROOT/'data/music_stream.inc').read_text()
    source = json.loads((ROOT/'data/music/sequences/manifest.json').read_text())
    album, tracks, cursor = [], [], 0
    files = []
    for number, label in enumerate(ORDER, 1):
        offset = int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U', header)[1])
        length = int(re.search(rf'#define {label}_SONG_LENGTH (\d+)U', header)[1])
        raw = bank[offset:offset+length]; frames, loop = stream_end(raw)
        if label in source:
            assert frames == source[label]['duration_frames'] and loop == source[label]['loop']
        else:
            assert frames == {'PREGAME':270, 'PAUSE':74}[label] and not loop
        synth = synth_for_song(fit,label)
        pcm = stage(synth, frames/60, raw)
        assert len(pcm) == frames*FRAME
        stem = f'{number:02d}-' + label.lower().replace('_', '-')
        wav, mp3 = out/(stem+'.wav'), out/(stem+'.mp3')
        write_wav(wav, pcm)
        subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', str(wav),
                        '-c:a', 'libmp3lame', '-b:a', '96k', '-metadata', 'title='+NAMES[label],
                        '-metadata', 'album=MegaBomber MIDI', '-metadata', f'track={number}', str(mp3)], check=True)
        tracks.append(dict(track=number, label=label, title=NAMES[label], frames=frames,
                           seconds=frames/60, samples=len(pcm), loop=loop,
                           album_start_seconds=cursor/RATE, wav=wav.name, mp3=mp3.name,
                           stream_sha256=hashlib.sha256(raw).hexdigest()))
        album.append(pcm); cursor += len(pcm)
        if number < len(ORDER):
            album.append(np.zeros(RATE//2)); cursor += RATE//2
        files += [wav, mp3]
        print(label, f'{frames/60:.3f}s', 'complete loop' if loop else 'complete one-shot', flush=True)
    write_wav(out/'complete-soundtrack.wav', np.concatenate(album))
    subprocess.run(['ffmpeg', '-v', 'error', '-y', '-i', str(out/'complete-soundtrack.wav'),
                    '-c:a', 'libmp3lame', '-b:a', '96k', str(out/'complete-soundtrack.mp3')], check=True)
    report = dict(music_sha256=hashlib.sha256(bank).hexdigest(), sample_rate=RATE,
                  master_volume=128, samples_per_frame=FRAME, tracks=tracks,
                  album_seconds=cursor/RATE, software_preview=True)
    (out/'tracks.json').write_text(json.dumps(report, indent=2)+'\n')
    text = 'MegaBomber MIDI: complete music tracks\n\n'
    text += 'Each looping track plays one complete cycle; one-shot cues play in full.\n'
    text += 'The album adds 0.5 seconds between tracks. No normalization or fades.\n'
    text += 'Software synth previews at master volume 128; not hardware recordings.\n\n'
    for t in tracks:
        at = t['album_start_seconds']
        text += f"{int(at//60):02d}:{at%60:06.3f}  {t['title']} ({t['seconds']:.3f}s)\n"
    (out/'README.txt').write_text(text)
    files += [out/'README.txt', out/'tracks.json']
    with zipfile.ZipFile(out/'megabomber-midi-full-tracks.zip', 'w', zipfile.ZIP_DEFLATED) as archive:
        for file in files: archive.write(file, file.name)
    print(out/'complete-soundtrack.mp3', flush=True)


if __name__ == '__main__': main()
