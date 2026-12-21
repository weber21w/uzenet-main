#!/usr/bin/env python3
"""Compare original and gap-echo streams using the same native AVR engine."""
import hashlib,json,re,shutil,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT

WORK=ROOT/'build/midi-menu-gap-echo';OUT=WORK/'native';OUT.mkdir(parents=True,exist_ok=True)
def bounds(header):
    return {name:(int(a),int(n))for name,a,n in re.findall(r'#define (\w+)_SONG_OFFSET (\d+)U\n#define \w+_SONG_LENGTH (\d+)U',header)}
def read(path):
    with wave.open(str(path))as wav:return np.frombuffer(wav.readframes(wav.getnframes()),'<i2')

with Capture(OUT,'gap-echo-comparison')as cap:
    cap.arena();current_bank=cap.bank;current_bounds=dict(cap.bounds)
    old_bank=(WORK/'before/data/MUSIC.DAT').read_bytes()
    old_bounds=bounds((WORK/'before/data/music_stream.inc').read_text())
    assert old_bounds['SETUP'][0]==current_bounds['SETUP'][0]
    for name,bank,song_bounds in [('Before',old_bank,old_bounds),('Gap_echo',current_bank,current_bounds)]:
        cap.clear();cap.write_at('SPIRAM',0,bank);cap.put('music_cache_base',[255,255])
        cap.bank=bank;cap.bounds=song_bounds;cap.song('SETUP')
        cap.record('listening',name,'Menu',2907,label='SETUP',private_bank_fixture=name=='Before')
    before=read(OUT/cap.rows[0]['path']);after=read(OUT/cap.rows[1]['path'])
    delivered=read(ROOT/'build/midi-menu-softer-drums/listening/Menu_softer_drums_full.wav')
    baseline_matches=np.array_equal(before,delivered)
    first_new=701*262*1820/28636360
    # The original arrangement remains untouched until the first added note.
    unchanged_until=round((first_new-.03)*44100)
    assert np.array_equal(before[:unchanged_until],after[:unchanged_until])
    assert np.any(before!=after),'Echo additions did not reach the native player'
    assert cap.emu.block('SPIRAM',0,len(current_bank))==current_bank
    assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
    report={'passed':all(r['rail_samples']==0 for r in cap.rows),'rom_sha256':cap.rom_sha,
            'recordings':cap.rows,'before_matches_previously_delivered_full_track':bool(baseline_matches),
            'audio_identical_before_first_extra_repeat':True,
            'capture':'Native AVR OCR2A output. Baseline stream is loaded into private SPI RAM; candidate is restored byte-for-byte to the packaged game data.',
            'no_normalization_or_EQ':True}
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    assert report['passed'],report
    print('PASS native before/after gap-echo comparison',report,flush=True)
