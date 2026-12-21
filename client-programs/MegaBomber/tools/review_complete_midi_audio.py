#!/usr/bin/env python3
"""Render source/previous/new comparisons for the complete MIDI music bank."""
import json
import re
import subprocess
import wave

import numpy as np

from build_spc_sequences import TRACKS
from finish_midi_audio import listening
from midi_audio_review import Synth, stage, synth_for_song
from review_midi_sfx_fit import ROOT, RATE, FRAME, write_wav


def offsets(header):
    return {name:(int(start),int(re.search(rf'#define {name}_SONG_LENGTH (\d+)U',header)[1]))
            for name,start in re.findall(r'#define (\w+)_SONG_OFFSET (\d+)U',header)}


def main():
    out=ROOT/'build/midi-audio-complete';out.mkdir(exist_ok=True)
    tracer=out/'spc_trace'
    lib=ROOT/'tools/vendor/snes_spc/snes_spc'
    subprocess.run(['g++','-O2','-DSPC_NO_COPY_STATE_FUNCS=1','-include',ROOT/'tools/spc_trace_hook.h',
                    ROOT/'tools/spc_trace.cpp',lib/'SNES_SPC.cpp',lib/'SNES_SPC_misc.cpp',
                    lib/'SNES_SPC_state.cpp',lib/'SPC_DSP.cpp','-o',tracer],check=True)
    before=json.loads((out/'approved-baseline/tools/audio_review/fit.json').read_text())
    after=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
    old_bank=(out/'before/data/MUSIC.DAT').read_bytes();new_bank=(ROOT/'data/MUSIC.DAT').read_bytes()
    old_offsets=offsets((out/'before/data/music_stream.inc').read_text())
    new_offsets=offsets((ROOT/'data/music_stream.inc').read_text())
    report={};montage=[];matched_montage=[]
    for name in new_offsets:
        start,length=new_offsets[name];raw=new_bank[start:start+length]
        old_start,old_length=old_offsets[name];old_raw=old_bank[old_start:old_start+old_length]
        seconds=4.5 if name in ('PREGAME','TROPHY','DRAW') else 1.3 if name=='PAUSE' else 12
        if name in TRACKS:
            source_path=ROOT/'data/music/spc'/(TRACKS[name][0]+'.spc')
            raw_path=out/(name.lower()+'-source.raw')
            subprocess.run([tracer,source_path,str(int(np.ceil(seconds))),raw_path],stdout=subprocess.DEVNULL,check=True)
            source_wav=out/(name.lower()+'-source.wav')
            subprocess.run(['ffmpeg','-v','error','-y','-f','s16le','-ar','32000','-ac','2','-i',raw_path,
                            '-ac','1','-ar',str(RATE),source_wav],check=True)
        else:
            source_wav=ROOT/'tools/audio_reference'/('ready.wav'if name=='PREGAME'else'pause-spc.wav')
        with wave.open(str(source_wav))as f:
            assert f.getsampwidth()==2 and f.getframerate()==RATE and f.getnchannels()==1
            source=np.frombuffer(f.readframes(f.getnframes()),'<i2').astype(float)/32768
        def synth(fit,data):
            patches={int(k):(v[0],[tuple(e)for e in v[1]]+[(v[2],'PC_NOTE_CUT',0)],v[2])for k,v in fit['patches'].items()}
            return stage(synth_for_song(fit,name),seconds,data)
        a,b=synth(before,old_raw),synth(after,raw)
        limit=round(seconds*RATE);source=np.pad(source,(0,max(0,limit-len(source))))[:limit]
        write_wav(out/(name.lower()+'-before.wav'),a);write_wav(out/(name.lower()+'-new.wav'),b)
        listening(out/(name.lower()+'-music-listening.wav'),[source,a,b])
        report[name]={'seconds':seconds,'bytes_before':old_length,'bytes_after':length,
                      'rms_before':float(np.sqrt(np.mean(a*a))),'rms_after':float(np.sqrt(np.mean(b*b))),
                      'clipped_fraction_before':float(np.mean((a<=-1)|(a>=127/128))),
                      'clipped_fraction_after':float(np.mean((b<=-1)|(b>=127/128)))}
        if name in ('STAGE','STAGE_ALT','TROPHY'):
            montage.extend([a[:4*RATE],np.zeros(RATE//3),b[:4*RATE],np.zeros(RATE//2)])
            pair=[v[:4*RATE]/max(float(np.sqrt(np.mean(v[:4*RATE]**2))),1e-12)for v in(a,b)]
            gain=.6/max(max(abs(v))for v in pair)
            matched_montage.extend([pair[0]*gain,np.zeros(RATE//3),pair[1]*gain,np.zeros(RATE//2)])
        print(name,report[name],flush=True)
    write_wav(out/'music-before-after.wav',np.concatenate(montage))
    write_wav(out/'music-before-after-matched.wav',np.concatenate(matched_montage))
    (out/'music-review.json').write_text(json.dumps(report,indent=2)+'\n')


if __name__=='__main__':main()
