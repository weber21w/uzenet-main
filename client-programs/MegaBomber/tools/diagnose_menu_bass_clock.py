#!/usr/bin/env python3
"""Compare held/menu bass with its phase correction spread across samples.

Diagnostic only: a debugger adjusts private mixer step/phase after the AVR
music callback. The delivered ROM, its instructions, patches and score stay
unchanged. End-of-field bass phase must match exactly in both captures.
"""
import json,zlib
import numpy as np
from capture_midi_soundbank import Capture,ROOT,RATE,F_CPU,put_wav

OUT=ROOT/'build/midi-menu-static/clock';OUT.mkdir(parents=True,exist_ok=True)

def record(cap,hook,frames,corrected):
    cycles=[];values=[];phases=[];events=[]
    cap.emu.cmd('AUDIO_DEBUG ENABLE')
    for field in range(frames):
        mix=bytearray(cap.read('mixer',30));tracks=cap.read('tracks',80)
        notes=[]
        for ch in (0,1,2,4):
            tr=tracks[ch*16:(ch+1)*16];at=ch*6
            if tr[cap.fields['patchNo']]!=28 or not tr[cap.fields['noteVol']]:continue
            step=int.from_bytes(mix[at+1:at+3],'little')
            phase=int.from_bytes(mix[at+3:at+5],'little')
            notes.append((ch,step,phase,mix[at]))
            if corrected:
                extra,remainder=divmod(step*9,253)
                adjusted=(phase-step*9+remainder)&65535
                cap.write_at('SRAM',cap.sy['mixer']+at+1,
                             list((step+extra).to_bytes(2,'little')+adjusted.to_bytes(2,'little')))
        phases.append(notes)
        cap.emu.cmd('AUDIO_DEBUG CLEAR')
        cap.emu.cmd('STEP_INTO');cap.emu.wait()
        cap.emu.cmd(f'RUN_TO {hook}');cap.emu.wait()
        status=cap.emu.cmd('AUDIO_DEBUG STATUS')
        assert status['event_total']==253,status
        page=cap.emu.cmd('AUDIO_DEBUG READ 0 256')
        assert len(page['events'])==253
        events.extend(page['events'])
    cap.emu.cmd('AUDIO_DEBUG DISABLE')
    cycles=np.array([e['cycle']for e in events],dtype=np.int64)
    delta=np.diff(cycles);delta[delta<0]+=1<<32
    cycles=cycles[0]+np.r_[0,np.cumsum(delta)]
    values=np.array([e['value']for e in events],dtype=np.int16)
    ts=cycles[0]+np.arange(round(frames*262*1820*RATE/F_CPU))*F_CPU/RATE
    ix=np.clip(np.searchsorted(cycles,ts,side='right')-1,0,len(values)-1)
    pcm=(values[ix]-128)*256
    jumps=np.abs(np.diff(values.astype(int)));normal=delta==1820;gap=delta>1820
    return pcm,phases,{'DAC_writes':len(values),'rail_samples':int(np.count_nonzero((values==0)|(values==255))),
                      'peak_DAC_distance':int(max(abs(values-128))),
                      'largest_regular_step':int(max(jumps[normal],default=0)),
                      'largest_gap_step':int(max(jumps[gap],default=0)),
                      'gap_count':int(sum(gap)),'gap_steps_at_least_5':int(sum(jumps[gap]>=5)),
                      'gap_step_squared_sum':int(sum(jumps[gap]**2))}

def main():
    with Capture(OUT,'native')as cap:
        assert cap.rom_sha=='d7552db3dd8fa4fd2709360d74f4e23a2855e404a637f6d80e99944c37ef6a45', 'Diagnostic correction requires build 29; use review_menu_bass_clock_native.py for the compiled fix'
        cap.arena();hook=(cap.sy['MixSound']+4)//2
        assert cap.image[hook*2:hook*2+2]==b'\x08\x95'
        rows={};phase_ref={}
        for kind,frames in [('held',120),('menu',240)]:
            for corrected in (False,True):
                cap.song('SETUP')
                if kind=='held':
                    cap.emu.frames(1);cap.clear();cap.seed(28,volume=162,note=25,fx=False,channel=2);cap.emu.frames(1)
                    base=cap.sy['tracks']+2*16
                    for name,value in [('envelopeVol',218),('envelopeStep',0),('patchNextDeltaTime',255),('patchCurrDeltaTime',0)]:
                        cap.write_at('SRAM',base+cap.fields[name],[value])
                cap.emu.cmd(f'RUN_TO {hook}');cap.emu.wait()
                pcm,phases,stats=record(cap,hook,frames,corrected)
                name=kind+('_distributed'if corrected else'_original')
                put_wav(OUT/(name+'.wav'),pcm)
                rows[name]=stats
                if corrected:
                    assert phases==phase_ref[kind],('End-of-field phase changed',kind)
                else:phase_ref[kind]=phases
                print(name,stats,flush=True)
                (OUT/'progress.json').write_text(json.dumps(rows,indent=2)+'\n')
        assert cap.emu.cmd('GET_ROM_INFO')['live_flash_crc32']==zlib.crc32(cap.image)
        report={'passed':True,'rom_sha256':cap.rom_sha,'all_end_of_field_bass_phases_identical':True,
                'program_flash_unchanged':True,'score_waves_and_envelopes_unchanged':True,
                'cases':rows,'fixture':'Private SRAM step/phase correction after callback, diagnostic audition only; not installed in game.'}
        (OUT/'verification.json').write_text(json.dumps(report,indent=2)+'\n')
        print('PASS',report,flush=True)

if __name__=='__main__':main()
