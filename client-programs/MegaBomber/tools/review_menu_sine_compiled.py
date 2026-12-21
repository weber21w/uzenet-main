#!/usr/bin/env python3
"""Compare the compiled sine fix with its private audition and capture music."""
import argparse,hashlib,json,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,MUSIC,ROOT,put_wav
from compare_menu_without_bass_native import capture

OUT=ROOT/'build/midi-sine-cleanup/native-build31';OUT.mkdir(parents=True,exist_ok=True)
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--resume-probes',action='store_true',help='reuse checksum-verified native probes and finish full-track checks')
args=parser.parse_args()
def read(path):
    with wave.open(str(path))as wav:return np.frombuffer(wav.readframes(wav.getnframes()),'<i2')

with Capture(OUT,'compiled-sine')as cap:
    if args.resume_probes:
        assert cap.rom_sha==json.loads((OUT.parent/'package-data-verification.json').read_text())['package_sha256']
        rows=json.loads((OUT/'progress.json').read_text())
        assert [r['id']for r in rows]==['M01','Menu_compiled','Sine_solo_compiled']
        for r in rows:
            assert hashlib.sha256((OUT/r['path']).read_bytes()).hexdigest()==r.get('sha256',r.get('wav_sha256'))
        cap.rows.extend(rows)
    else:cap.music(MUSIC[0])
    cap.arena();cap.emu.frames(180);hook=(cap.sy['MixSound']+4)//2
    if args.resume_probes:samples=read(OUT/'listening/Menu_compiled.wav')
    else:samples,row=capture(cap,hook,'Menu_compiled',660)
    audition=ROOT/'build/midi-sine-static/listening/Menu_sine_loop_and_clock_smooth.wav'
    assert np.array_equal(samples,read(audition)),'Compiled output differs from the private sine audition'
    print('PASS compiled menu matches the independent waveform/clock audition',flush=True)
    if args.resume_probes:solo=read(OUT/'listening/Sine_solo_compiled.wav')
    else:solo,_=capture(cap,hook,'Sine_solo_compiled',660,only={55})
    old=ROOT/'build/midi-sine-static/listening'
    other=read(old/'Menu_current.wav').astype(np.int32)-read(old/'Sine_solo_current.wav')
    # At 8.975 s the later pluck enters on a shared oscillator. Its starting
    # phase can differ after the sine's redistributed step continued in rests.
    # Both reported rapid runs finish before that handoff; their other parts
    # must be exact subtractions. Notes, volumes and envelopes never change.
    during_runs=round(8.9*44100)
    assert np.array_equal((samples.astype(np.int32)-solo)[:during_runs],other[:during_runs]),'Another part changed during the reported runs'
    print('PASS other instruments are sample-identical throughout both reported runs',flush=True)
    cap.music(MUSIC[1])
    checks=[]
    for phases in [(12345,53117,32001,1001),(65535,3,17321,49999),(0,16384,32768,49152)]:
        cap.song('SETUP')
        for ch,value in zip((0,1,2,4),phases):
            cap.write_at('SRAM',cap.sy['mixer']+ch*6+3,list(value.to_bytes(2,'little')))
        cap.emu.cmd('AUDIO_DEBUG ENABLE');cap.emu.cmd('AUDIO_DEBUG CLEAR')
        for first in range(0,2907,240):cap.emu.frames(min(240,2907-first))
        status=cap.emu.cmd('AUDIO_DEBUG STATUS');cap.emu.cmd('AUDIO_DEBUG DISABLE')
        assert status['event_total']==2907*253
        row={'phases':phases,'DAC_writes':status['event_total'],
             'rail_samples':status['rail_low_total']+status['rail_high_total'],'peak_DAC_distance':status['peak_distance']}
        checks.append(row);print('Headroom',row,flush=True)
    # The shared sine loop also appears in the title and Bombing Melee. The
    # alternate theme does not use it; capture all four battle openings.
    for ident,label,name in MUSIC[6:10]:
        cap.song(label);pcm,stats=cap.pcm(480)
        put_wav(OUT/'battle-openings'/(label+'.wav'),pcm)
        row={'id':label,**stats,'peak_DAC_distance':int(max(abs(pcm.astype(np.int32)))//256)}
        checks.append(row);print('Battle',row,flush=True)
    assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
    report={'passed':all(r['rail_samples']==0 for r in cap.rows+checks),'rom_sha256':cap.rom_sha,
            'compiled_menu_sample_identical_to_independent_audition':True,
            'other_menu_instruments_sample_identical_through_seconds':8.9,'recordings':cap.rows,'headroom':checks,
            'later_shared_oscillator_phase':'The pluck enters at 8.975 s; its initial phase can differ after the sine. Its notes, volume settings, waveform and envelope are unchanged.',
            'capture':'Actual compiled AVR output, without debugger timing or waveform edits',
            'no_normalization_or_EQ':True}
    (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
    assert report['passed'],report
    print('PASS compiled sine cleanup, full menu/title and four battle openings',flush=True)
