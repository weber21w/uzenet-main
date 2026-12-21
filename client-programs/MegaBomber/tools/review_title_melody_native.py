#!/usr/bin/env python3
"""Record the restored title melody and check native DAC headroom."""
import json
import zlib
from capture_midi_soundbank import Capture, MUSIC, ROOT

OUT = ROOT / 'build/midi-title-melody/native-build28'
OUT.mkdir(parents=True, exist_ok=True)

with Capture(OUT, 'title-melody') as cap:
    cap.music(MUSIC[0])
    checks = []
    for values in [(12345, 53117, 32001, 1001), (65535, 3, 17321, 49999),
                   (0, 16384, 32768, 49152)]:
        cap.song('TITLE')
        for channel, value in zip((0, 1, 2, 4), values):
            cap.write_at('SRAM', cap.sy['mixer'] + channel * 6 + 3,
                         [value & 255, value >> 8])
        cap.emu.cmd('AUDIO_DEBUG ENABLE')
        cap.emu.cmd('AUDIO_DEBUG CLEAR')
        for first in range(0, 1410, 240):
            cap.emu.frames(min(240, 1410 - first))
        status = cap.emu.cmd('AUDIO_DEBUG STATUS')
        cap.emu.cmd('AUDIO_DEBUG DISABLE')
        assert status['event_total'] == 1410 * 253
        assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32'] == zlib.crc32(cap.image)
        row = {'phases': values, 'native_DAC_writes': status['event_total'],
               'rail_samples': status['rail_low_total'] + status['rail_high_total'],
               'peak_distance_from_128': status['peak_distance']}
        checks.append(row)
        print(row, flush=True)
    cap_report = {'passed': True, 'rom_sha256': cap.rom_sha, 'capture': 'native AVR OCR2A writes',
                  'no_normalization_or_EQ': True, 'recordings': cap.rows}
    (cap.work / 'capture.json').write_text(json.dumps(cap_report, indent=2) + '\n')
    report = {'passed': all(r['rail_samples'] == 0 for r in checks + cap.rows),
              'rom_sha256': cap.rom_sha, 'retained_phase_checks': checks,
              'full_recording': cap.rows[0]}
    (OUT / 'verification.json').write_text(json.dumps(report, indent=2) + '\n')
    assert report['passed'], report
    print('PASS full native title and three retained-phase headroom checks', flush=True)
