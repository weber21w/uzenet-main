#!/usr/bin/env python3
"""Capture the restored menu and verify headroom and unchanged title playback."""
import json
import wave
import zlib
import numpy as np
from capture_midi_soundbank import Capture, MUSIC, ROOT

OUT = ROOT / 'build/midi-menu-melody/native-build29'
OUT.mkdir(parents=True, exist_ok=True)

with Capture(OUT, 'menu-melody') as cap:
    cap.music(MUSIC[0])
    before = ROOT / 'build/midi-title-melody/listening/Title_build28_full.wav'
    after = OUT / cap.rows[-1]['path']
    def pcm(path):
        with wave.open(str(path)) as wav:
            return np.frombuffer(wav.readframes(wav.getnframes()), '<i2')
    assert np.array_equal(pcm(before), pcm(after)), 'Title audio changed during repacking'
    print('PASS complete title audio unchanged', flush=True)
    cap.arena()
    cap.music(MUSIC[1])
    checks = []
    for values in [(12345, 53117, 32001, 1001), (65535, 3, 17321, 49999),
                   (0, 16384, 32768, 49152)]:
        cap.song('SETUP')
        for channel, value in zip((0, 1, 2, 4), values):
            cap.write_at('SRAM', cap.sy['mixer'] + channel * 6 + 3, [value & 255, value >> 8])
        cap.emu.cmd('AUDIO_DEBUG ENABLE')
        cap.emu.cmd('AUDIO_DEBUG CLEAR')
        for first in range(0, 2907, 240):
            cap.emu.frames(min(240, 2907 - first))
        status = cap.emu.cmd('AUDIO_DEBUG STATUS')
        cap.emu.cmd('AUDIO_DEBUG DISABLE')
        assert status['event_total'] == 2907 * 253
        assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32'] == zlib.crc32(cap.image)
        row = {'phases': values, 'native_DAC_writes': status['event_total'],
               'rail_samples': status['rail_low_total'] + status['rail_high_total'],
               'peak_distance_from_128': status['peak_distance']}
        checks.append(row)
        print(row, flush=True)
    capture = {'passed': True, 'rom_sha256': cap.rom_sha, 'recordings': cap.rows,
               'capture': 'native AVR OCR2A writes', 'no_normalization_or_EQ': True}
    (cap.work / 'capture.json').write_text(json.dumps(capture, indent=2) + '\n')
    report = {'passed': all(row['rail_samples'] == 0 for row in checks + cap.rows),
              'rom_sha256': cap.rom_sha, 'title_native_audio_identical': True,
              'retained_phase_checks': checks, 'recordings': cap.rows}
    (OUT / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    assert report['passed'], report
    print('PASS full menu and three retained-phase headroom checks', flush=True)
