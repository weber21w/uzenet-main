#!/usr/bin/env python3
"""Phase-preserving menu mutes and a wrapped bass-wave phase audition.

Mute only mixer volumes after the real AVR music callback. Score, envelopes,
pitch steps and phase advancement remain active. A per-field state hash and
additive PCM check verify that the other parts did not move between takes.
"""
import hashlib,json,wave,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT,RATE,F_CPU,put_wav

OUT=ROOT/'build/midi-bass-removal-build30';OUT.mkdir(parents=True,exist_ok=True)

def capture(cap,hook,label,frames,mute=None,only=None,rotation=0,timing_programs=()):
    cap.song('SETUP');cap.emu.cmd(f'RUN_TO {hook}');cap.emu.wait()
    events=[];digest=hashlib.sha256();offsets=[0]*5
    cap.emu.cmd('AUDIO_DEBUG ENABLE')
    for field in range(frames):
        mix=bytearray(cap.read('mixer',30));tracks=cap.read('tracks',80);canonical=bytearray(mix)
        for ch in (0,1,2,4):
            at=ch*6;phase=int.from_bytes(mix[at+3:at+5],'little')
            canonical[at+3:at+5]=((phase-offsets[ch])&65535).to_bytes(2,'little')
        digest.update(canonical);digest.update(tracks);digest.update(cap.read('songPos',2))
        for ch in range(5):
            at=ch*6;program='drums'if ch==3 else tracks[ch*16+cap.fields['patchNo']]
            if program in(mute or())or(only is not None and program not in only):
                cap.write_at('SRAM',cap.sy['mixer']+at,[0])
            if ch!=3:
                if(program in timing_programs and tracks[ch*16+cap.fields['priority']]==0
                   and tracks[ch*16+cap.fields['patchPlaying']]and tracks[ch*16+cap.fields['noteVol']]):
                    step=int.from_bytes(mix[at+1:at+3],'little')
                    extra,remainder=divmod(step*9,253)
                    phase=(int.from_bytes(mix[at+3:at+5],'little')-step*9+remainder)&65535
                    cap.write_at('SRAM',cap.sy['mixer']+at+1,list((step+extra).to_bytes(2,'little')+phase.to_bytes(2,'little')))
                desired=rotation*256 if mix[at+5]==(cap.sy['waves']>>8)+2 else 0
                if desired!=offsets[ch]:
                    phase=int.from_bytes(mix[at+3:at+5],'little')
                    phase=(phase+desired-offsets[ch])&65535
                    cap.write_at('SRAM',cap.sy['mixer']+at+3,list(phase.to_bytes(2,'little')))
                offsets[ch]=desired
        cap.emu.cmd('AUDIO_DEBUG CLEAR');cap.emu.cmd('STEP_INTO');cap.emu.wait()
        cap.emu.cmd(f'RUN_TO {hook}');cap.emu.wait()
        status=cap.emu.cmd('AUDIO_DEBUG STATUS');assert status['event_total']==253,status
        page=cap.emu.cmd('AUDIO_DEBUG READ 0 256');assert len(page['events'])==253
        events.extend(page['events'])
    cap.emu.cmd('AUDIO_DEBUG DISABLE')
    cycles=np.array([e['cycle']for e in events],dtype=np.int64);delta=np.diff(cycles);delta[delta<0]+=1<<32
    cycles=cycles[0]+np.r_[0,np.cumsum(delta)];values=np.array([e['value']for e in events],dtype=np.int16)
    ts=cycles[0]+np.arange(round(frames*262*1820*RATE/F_CPU))*F_CPU/RATE
    ix=np.clip(np.searchsorted(cycles,ts,side='right')-1,0,len(values)-1)
    pcm=(values[ix]-128)*256;path=cap.out/'listening'/(label+'.wav');put_wav(path,pcm)
    row={'id':label,'path':str(path.relative_to(cap.out)),'seconds':len(pcm)/RATE,
         'DAC_writes':len(values),'rail_samples':int(sum((values==0)|(values==255))),
         'peak_DAC_distance':int(max(abs(values-128))),'state_sha256':digest.hexdigest(),
         'wav_sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'bass_phase_offset_samples':rotation}
    cap.rows.append(row);(cap.out/'progress.json').write_text(json.dumps(cap.rows,indent=2)+'\n')
    print('Recorded',label,row,flush=True)
    return pcm,row

def main():
    with Capture(OUT,'comparison')as cap:
        cap.arena();hook=(cap.sy['MixSound']+4)//2;assert cap.image[hook*2:hook*2+2]==b'\x08\x95'
        results={};rows={}
        for label,options in [('Menu_without_bass_full',{'mute':{28}}),('Menu_reference_full',{}),
                              ('Bass_only_full',{'only':{28}}),('Menu_without_drums_full',{'mute':{'drums'}}),
                              ('Menu_bass_quarter_phase_full',{'rotation':64})]:
            results[label],rows[label]=capture(cap,hook,label,2907,**options)
        assert len({r['state_sha256']for r in rows.values()})==1,'Other instrument or sequencer states changed'
        error=(results['Menu_reference_full'].astype(np.int32)-results['Menu_without_bass_full']-results['Bass_only_full'])
        assert not np.any(error),('Muted bass is not an exact subtraction',np.max(abs(error)),np.count_nonzero(error))
        with wave.open(str(ROOT/'build/midi-bass-clock/native-build30/menu_compiled.wav'))as wav:
            reference=np.frombuffer(wav.readframes(wav.getnframes()),'<i2')
        assert np.array_equal(reference,results['Menu_reference_full'][:len(reference)])
        assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
        report={'passed':True,'rom_sha256':cap.rom_sha,'game_flash_score_and_assets_unchanged':True,
                'all_field_states_identical_after_normalizing_test_phase_offset':True,
                'bass_plus_without_bass_equals_reference_every_PCM_sample':True,
                'reference_opening_matches_delivered_build30':True,'recordings':cap.rows,
                'no_normalization_or_EQ':True,'fixture':'Private mixer-volume muting after callback; waveform rotation is an equivalent phase offset applied only while bass wave 2 is selected.'}
        (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS',report,flush=True)

if __name__=='__main__':main()
