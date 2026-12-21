"""Execute the supplied ROM's sound driver offline, then pack mixer states.

py65 is an extraction dependency only: no 6502 emulator runs on the Uzebox.
This exporter covers the four tonal/noise channels. export_speech.py handles
the original food and death DMC clips separately.
"""
from pathlib import Path
import sys,json,struct
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'build/python'))
from py65.devices.mpu6502 import MPU

class ApuMemory(list):
    def __init__(self):
        super().__init__([0]*65536);self.writes=set()
    def __setitem__(self,address,value):
        if isinstance(address,int) and 0x4000<=address<=0x4017:self.writes.add(address)
        super().__setitem__(address,value)

class Driver:
    def __init__(self):
        rom=(ROOT/'assets/Gauntlet (USA).nes').read_bytes()
        self.mem=ApuMemory();self.timers=[0,0];self.dividers=[0,0];self.reload=[False,False]
        self.mem[0x8000:0xc000]=rom[16+8*8192:16+10*8192]
        self.mem[0xc000:]=rom[16+14*8192:16+16*8192]
        self.cpu=MPU(memory=self.mem)
        self.call(0x8003)
    def call(self,pc,a=0):
        c=self.cpu;c.pc=pc;c.a=a;c.sp=255;c.stPushWord(0x7ffe)
        for _ in range(100000):
            c.step()
            if c.pc==0x7fff:return
        raise RuntimeError(('Sound driver did not return',hex(c.pc)))
    def state(self,sfx=False):
        m=self.mem;s=m[0x4015];result=[]
        for channel in range(4):
            a=0x4000+channel*4;ctrl=m[a];timer=m[a+2]|((m[a+3]&7)<<8)
            if channel<2:
                # Hardware sweeps change the oscillator independently of CPU
                # register writes. NESdev APU_Sweep: two half-frame clocks per
                # exported 60 Hz frame, including pulse 1's extra subtraction.
                if a+2 in m.writes:self.timers[channel]=(self.timers[channel]&0x700)|m[a+2]
                if a+3 in m.writes:self.timers[channel]=(self.timers[channel]&255)|((m[a+3]&7)<<8)
                if a+1 in m.writes:self.reload[channel]=True
                timer=self.timers[channel];sweep=m[a+1];shift=sweep&7
                target=timer-(timer>>shift)-(channel==0) if sweep&8 else timer+(timer>>shift)
                assert not (s&(1<<channel)) or ctrl&16,'Hardware envelopes need an explicit exporter model'
                step=min(65535,(465928+(timer+1)//2)//(timer+1))
                amp=(ctrl&15)*2 if s&(1<<channel) and timer>=8 and target<=2047 else 0
                if sfx:amp=amp*3//2
                result.append(bytes((amp,(32,64,128,192)[ctrl>>6],step&255,step>>8)))
                for _ in range(2):
                    timer=self.timers[channel]
                    target=timer-(timer>>shift)-(channel==0) if sweep&8 else timer+(timer>>shift)
                    if self.dividers[channel]==0 and sweep&128 and shift and timer>=8 and 0<=target<=2047:self.timers[channel]=target
                    if not self.dividers[channel] or self.reload[channel]:
                        self.dividers[channel]=(sweep>>4)&7;self.reload[channel]=False
                    else:self.dividers[channel]-=1
            elif channel==2:
                step=min(65535,(232964+(timer+1)//2)//(timer+1))
                result.append(bytes((12 if s&4 and ctrl&127 else 0,0,step&255,step>>8)))
            else:
                assert not (s&8) or ctrl&16,'Hardware noise envelope needs an explicit exporter model'
                reload=(1,1,1,1,1,1,1,1,2,2,3,4,7,9,18,36)[m[a+2]&15]
                result.append(bytes((((ctrl&15)*2 if sfx else (ctrl&15)//4) if s&8 else 0,m[a+2]&128,reload,0)))
        m.writes.clear()
        return b''.join(result)

def capture(sound,frames=7200):
    d=Driver();d.call(0x8035,sound);states=[];seen={};loop=None
    for f in range(frames):
        d.call(0x8062);state=d.state(sfx=sound not in (0x16,0x1a));states.append(state)
        # All persistent sequence/voice state. Scratch ZP and frame tick $e4
        # are excluded; these are not part of the music's loop state.
        key=bytes(d.mem[0x692:0x7b7])+state
        if key in seen:
            loop=seen[key]+1;break
        seen[key]=f
        if f>30 and all(not state[c*4] for c in range(4)) and not any(d.mem[0x6cf:0x6d5]):break
    if sound>=0x0f:
        # Hardware sweep timers can keep changing after the voice is silent.
        # Release the borrowed music channel at the actual end of the effect.
        last=max((i for i,state in enumerate(states) if any(state[c*4] for c in range(4))),default=0)
        states=states[:last+1];loop=None
    return states,loop

def music_loop():
    d=Driver();d.call(0x8035,5);states=[];initial=None
    for frame in range(10000):
        d.call(0x8062)
        # Sequence cursors and whole-note remaining durations identify the
        # return to the score's start. Fractional tempo/envelope accumulators
        # continue on NES; this player repeats one captured musical traversal.
        key=bytes(d.mem[0x699:0x6a5])+bytes(d.mem[0x6b7:0x6bd])
        if frame>1000 and key==initial:return states
        if initial is None:initial=key
        states.append(d.state())
    raise RuntimeError('Could not find the gameplay score loop')

def encode(states):
    # Every record is duration, channel mask, and complete changed channels.
    # A leading full state makes independent music/SFX replay deterministic.
    data=bytearray();previous=None;positions=[];i=0
    while i<len(states):
        positions.append((i,len(data)));s=states[i];n=1
        while i+n<len(states) and states[i+n]==s and n<255:n+=1
        mask=sum(1<<c for c in range(4) if previous is None or s[c*4:c*4+4]!=previous[c*4:c*4+4])
        data.extend((n,mask))
        for c in range(4):
            if mask&(1<<c):data.extend(s[c*4:c*4+4])
        previous=s;i+=n
    data.extend((0,0));return data

def main():
    import argparse
    p=argparse.ArgumentParser();p.add_argument('--probe',action='store_true');a=p.parse_args()
    if a.probe:
        for sound in range(54):
            states,loop=capture(sound,900)
            print(sound,len(states),loop,len(encode(states)),flush=True)
        return
    # Filled with the actual gameplay music and action IDs identified at $c248.
    ids=[0x18,0x16,0x1a,0x1b,0x1c,0x0f,0x15,0x22,0x10,0x24,0x25,0x11,0x23,0x17,0x12,0x13,0x28]
    states=music_loop();data=encode(states)
    (ROOT/'default/MUSIC.DAT').write_bytes(data)
    (ROOT/'audio/nes_music.h').write_text('/* Generated by tools/export_audio.py. */\n'+f'#define NES_MUSIC_SIZE 9520UL\n#define NES_MUSIC_FRAMES {len(states)}\n')
    (ROOT/'build/music-reference.bin').write_bytes(b''.join(states))
    report=[dict(id=5,frames=len(states),loop=0,bytes=len(data),storage='SD to SPI RAM')]
    out=['/* Generated from the supplied NES ROM by tools/export_audio.py. */']
    for sound in ids:
        states,loop=capture(sound);data=encode(states)
        out.append(f'static const u8 nes_sound_{sound:02x}[] PROGMEM={{'+','.join(map(str,data))+'};')
        report.append(dict(id=sound,frames=len(states),loop=loop,bytes=len(data)))
        (ROOT/f'build/sfx-{sound:02x}-reference.bin').write_bytes(b''.join(states))
    (ROOT/'audio/nes_audio.h').write_text('\n'.join(out)+'\n')
    import re
    sources={int(n,16):list(map(int,b.split(','))) for n,b in re.findall(r'nes_sound_(\w+)\[\].*?=\{([^}]+)', '\n'.join(out))}
    (ROOT/'tools/sfx_source.json').write_text(json.dumps(sources,indent=2)+'\n')
    from sfx_storage import header
    header()
    (ROOT/'build/audio-export.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2))
    from export_music_tracks import main as export_tracks
    export_tracks()
if __name__=='__main__':main()
