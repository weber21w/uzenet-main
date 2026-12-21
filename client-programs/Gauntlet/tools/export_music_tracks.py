"""Extract the six gameplay scores, preserving their introductions and loops."""
import json,struct
from export_audio import Driver,ROOT

CAPACITY=9520

def encode(states):
    out=bytearray();previous=None;i=0
    while i<len(states):
        state=states[i];duration=1
        while i+duration<len(states) and states[i+duration]==state and duration<255:duration+=1
        mask=sum(1<<n for n in range(16) if previous is None or state[n]!=previous[n])
        out.extend(struct.pack('<BH',duration,mask))
        out.extend(state[n] for n in range(16) if mask>>n&1)
        previous=state;i+=duration
    return out

def main():
    report=[]
    for sound in (4,5,6,7,9,10):
        driver=Driver();driver.call(0x8035,sound);states=[];seen={}
        for frame in range(30000):
            driver.call(0x8062)
            key=bytes(driver.mem[0x699:0x6a5])+bytes(driver.mem[0x6b7:0x6bd])
            if key in seen and frame-seen[key]>1000:
                loop=seen[key];break
            seen.setdefault(key,frame);states.append(driver.state())
        else:raise ValueError(('Missing score loop',sound))
        intro=encode(states[:loop]);score=encode(states[loop:])
        data=struct.pack('<H',2+len(intro))+intro+score+b'\0\0\0'
        assert len(data)<=CAPACITY,(sound,len(data))
        # Verify every captured byte after decoding, including a second
        # traversal of the loop, before shipping the asset.
        stream=data;position=2;state=bytearray(16);decoded=[]
        target=states+states[loop:]
        while len(decoded)<len(target):
            duration,mask=struct.unpack_from('<BH',stream,position)
            if not duration:position=struct.unpack_from('<H',stream)[0];continue
            position+=3
            for n in range(16):
                if mask>>n&1:state[n]=stream[position];position+=1
            decoded.extend([bytes(state)]*duration)
        assert decoded==target
        (ROOT/f'default/MUS{sound:02d}.DAT').write_bytes(data.ljust(CAPACITY,b'\0'))
        report.append(dict(sound=sound,frames=len(states),intro_frames=loop,bytes=len(data)))
    # Retain the familiar filename for external tools using the old default.
    (ROOT/'default/MUSIC.DAT').write_bytes((ROOT/'default/MUS05.DAT').read_bytes())
    (ROOT/'build/music-tracks.json').write_text(json.dumps(report,indent=2))
    print(json.dumps(report,indent=2))

if __name__=='__main__':main()
