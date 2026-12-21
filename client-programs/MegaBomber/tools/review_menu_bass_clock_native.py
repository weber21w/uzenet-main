#!/usr/bin/env python3
"""Verify compiled bass timing against the diagnostic and capture full music."""
import json,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,MUSIC,ROOT,put_wav
from diagnose_menu_bass_clock import record

OUT=ROOT/'build/midi-bass-clock/native-build30';OUT.mkdir(parents=True,exist_ok=True)
def pcm(path):
    with wave.open(str(path))as wav:return np.frombuffer(wav.readframes(wav.getnframes()),'<i2')

with Capture(OUT,'bass-clock')as cap:
    cap.music(MUSIC[0])
    title=OUT/cap.rows[-1]['path']
    assert np.array_equal(pcm(title),pcm(ROOT/'build/midi-menu-melody/native-build29/music/current_midi/M01_title_bomberman_is_back.wav'))
    print('PASS complete title native audio unchanged',flush=True)
    cap.arena();hook=(cap.sy['MixSound']+4)//2
    assert cap.image[hook*2:hook*2+2]==b'\x08\x95'
    probes={}
    for kind,frames in [('held',120),('menu',240)]:
        cap.song('SETUP')
        if kind=='held':
            cap.emu.frames(1);cap.clear();cap.seed(28,volume=162,note=25,fx=False,channel=2);cap.emu.frames(1)
            base=cap.sy['tracks']+32
            for name,value in [('envelopeVol',218),('envelopeStep',0),('patchNextDeltaTime',255),('patchCurrDeltaTime',0)]:
                cap.write_at('SRAM',base+cap.fields[name],[value])
        cap.emu.cmd(f'RUN_TO {hook}');cap.emu.wait()
        samples,phases,stats=record(cap,hook,frames,False)
        put_wav(OUT/(kind+'_compiled.wav'),samples)
        reference=ROOT/'build/midi-menu-static/clock'/(kind+'_distributed.wav')
        assert np.array_equal(samples,pcm(reference)),(kind,'compiled audio differs from the timing audition')
        probes[kind]={'samples_bit_identical_to_diagnostic':len(samples),**stats}
        print('PASS compiled',kind,probes[kind],flush=True)
    cap.music(MUSIC[1])
    checks=[]
    for values in [(12345,53117,32001,1001),(65535,3,17321,49999),(0,16384,32768,49152)]:
        cap.song('SETUP')
        for ch,value in zip((0,1,2,4),values):cap.write_at('SRAM',cap.sy['mixer']+ch*6+3,[value&255,value>>8])
        cap.emu.cmd('AUDIO_DEBUG ENABLE');cap.emu.cmd('AUDIO_DEBUG CLEAR')
        for first in range(0,2907,240):cap.emu.frames(min(240,2907-first))
        status=cap.emu.cmd('AUDIO_DEBUG STATUS');cap.emu.cmd('AUDIO_DEBUG DISABLE')
        assert status['event_total']==2907*253
        assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
        row={'phases':values,'native_DAC_writes':status['event_total'],
             'rail_samples':status['rail_low_total']+status['rail_high_total'],'peak_distance_from_128':status['peak_distance']}
        checks.append(row);print(row,flush=True)
    report={'passed':all(row['rail_samples']==0 for row in checks+cap.rows+list(probes.values())),
            'rom_sha256':cap.rom_sha,'title_audio_identical':True,'compiled_audio_probes':probes,
            'retained_phase_checks':checks,'recordings':cap.rows,'capture':'Native AVR OCR2A output; compiled fix without debugger corrections',
            'no_normalization_or_EQ':True}
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    assert report['passed'],report
    print('PASS compiled bass clock, full tracks and retained-phase headroom',flush=True)
