"""Read the supplied MK3 WESS sample/sequence bank; decode with FFmpeg.

MK3SND.H supplies event IDs. LCD sample lists independently validate DAT offsets.
The existing Uzebox mixer receives converted samples, not a PS1 sound engine.
"""
import hashlib,struct,subprocess
import numpy as np


class SoundBank:
    def __init__(self,disc):
        self.wmd=disc.get('SNDDATA/MK3SND.WMD');self.data=disc.get('SNDDATA/MK3SND.DAT')
        w=self.wmd
        assert w[:4]==b'SPSX' and struct.unpack_from('<I',w,4)[0]==1
        patches,ps,voices,vs,samples,ss=struct.unpack_from('<6H',w,24)
        assert (ps,vs,ss)==(4,16,12)
        self.patches=[struct.unpack_from('<HH',w,44+i*ps) for i in range(patches)]
        offset=44+patches*ps
        self.voices=[w[offset+i*vs:offset+(i+1)*vs] for i in range(voices)]
        offset+=voices*vs
        self.samples=[struct.unpack_from('<III',w,offset+i*ss)[:2] for i in range(samples)]
        for off,size in self.samples:assert off+size<=len(self.data) and size%16==0
        offset+=samples*ss;self.sequences=[]
        while offset<len(w):
            count,_=struct.unpack_from('<HH',w,offset);offset+=4;tracks=[]
            assert count<8
            for _ in range(count):
                header=w[offset:offset+24];size=struct.unpack_from('<I',header,20)[0];offset+=24
                assert offset+size<=len(w)
                tracks.append((header,w[offset:offset+size]));offset+=size
            self.sequences.append(tracks)
        assert offset==len(w)

    def validate_lcd(self,lcd):
        count=struct.unpack_from('<H',lcd)[0]
        ids=struct.unpack_from('<'+'H'*count,lcd,2);position=2048
        for i in ids:
            off,size=self.samples[i]
            assert lcd[position:position+size]==self.data[off:off+size],('LCD sample mismatch',i)
            position+=size
        assert position==len(lcd)
        return list(ids)

    def pcm(self,sequence,rate=15180):
        tracks=self.sequences[sequence];assert len(tracks)==1
        header,events=tracks[0]
        assert events[:2]==b'\x00\x11',('Not a one-shot sample',sequence)
        patch=struct.unpack_from('<H',header,6)[0];note=events[2]
        count,voice=self.patches[patch];assert count==1
        v=self.voices[voice];sample=struct.unpack_from('<H',v,10)[0]
        source_rate=round(44100*2**((note-v[4]-v[5]/128)/12))
        offset,size=self.samples[sample]
        vag=bytearray(48);vag[:4]=b'VAGp'
        struct.pack_into('>I',vag,4,32);struct.pack_into('>II',vag,12,size,source_rate)
        raw=subprocess.run(['ffmpeg','-v','error','-f','vag','-i','pipe:0','-ac','1','-ar',str(rate),'-f','s16le','-'],
            input=bytes(vag)+self.data[offset:offset+size],capture_output=True,check=True).stdout
        return np.frombuffer(raw,'<i2').astype(np.float64),dict(sequence=sequence,patch=patch,sample=sample,
            dat_offset=offset,dat_bytes=size,sample_sha256=hashlib.sha256(self.data[offset:offset+size]).hexdigest(),
            note=note,base_note=v[4],base_note_fraction=v[5],source_rate=source_rate)
