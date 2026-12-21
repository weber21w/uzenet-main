"""Compile fixed voice phrases into one ordinary ADPCM stream at build time.

The original audition clips and stable source IDs stay independent. Runtime
needs no sequencer state, extra buffer, or additional SPI reads per sample.
Only fixed phrases belong here. Contact-dependent follow-ups must remain
gameplay events so a startup clip cannot announce a hit that never occurred.
"""
import hashlib,wave
from audio_codec import encode_precedent,decode_precedent

def runtime_clip(clip,catalog,out,rate=15180):
    sequence=clip.get('runtime_sequence')
    if not sequence:return clip,(out/(clip['name']+'.ad2')).read_bytes()
    fps=sequence['fps'];parts=sequence['parts'];pcm=bytearray();resolved=[]
    assert fps>0 and len(parts)>1
    assert parts[0]['frame']==0 and parts[0]['source_sha256']==clip['source_sha256']
    for part in parts:
        source=next(c for c in catalog['clips'] if c['fighter']==clip['fighter'] and c['source_sha256']==part['source_sha256'])
        with wave.open(str(out/(source['name']+'-resampled.wav')),'rb') as w:
            assert (w.getframerate(),w.getnchannels(),w.getsampwidth())==(rate,1,1)
            raw=w.readframes(w.getnframes())
        start=round(part['frame']*rate/fps)
        assert start>=len(pcm),'Voice phrases overlap; define an explicit mix instead'
        pcm.extend(bytes([128])*(start-len(pcm)));pcm.extend(raw)
        resolved.append(dict(source=source['source'],source_sha256=source['source_sha256'],
                             frame=part['frame'],start_sample=start,samples=len(raw)))
    pcm.extend(bytes([128])*(-len(pcm)%8));data=encode_precedent(pcm,2)
    assert 2<=len(data)//2 and len(data)<=65534
    name=clip['name']+'-sequence';(out/(name+'.ad2')).write_bytes(data)
    for suffix,raw in [('resampled',bytes(pcm)),('uzebox',decode_precedent(data,2,len(pcm)))]:
        with wave.open(str(out/(name+'-'+suffix+'.wav')),'wb') as w:
            w.setparams((1,1,rate,len(raw),'NONE','not compressed'));w.writeframes(raw)
    result=dict(clip,payload_name=name,sequence_parts=resolved,sequence_pcm_sha256=hashlib.sha256(pcm).hexdigest(),
                bytes=len(data),pairs=len(data)//2,first0=data[0],first1=data[1],samples=len(pcm),seconds=len(pcm)/rate)
    return result,data
