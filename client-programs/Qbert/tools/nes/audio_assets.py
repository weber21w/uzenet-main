#!/usr/bin/env python3
"""Convert only the sound driver/data in the user-supplied NES cartridge.

The original 6502 driver runs here, never on the AVR. Six logical voice lanes
become independent 60 Hz control streams; the existing Uzebox inline mixer
renders their waveforms. NES sweep and triangle counters are resolved here.
"""
from pathlib import Path
import hashlib, json, struct, sys
from cpu6502 import CPU

ROOT=Path(__file__).resolve().parents[2]
SOURCE=ROOT/'reference/nes/Qbert-USA.nes'
raw=SOURCE.read_bytes()
assert hashlib.sha256(raw).hexdigest()=='4e917d7801d8009b6b0318848f2eee44e0af3008375b726e796f3d2803c3c096'
ROM=raw[16:32784]
CPU_HZ=1789772.7272727
SAMPLE_HZ=28636360/1820
NOISE_PERIOD=[4,8,16,32,64,96,128,160,202,254,380,508,762,1016,2034,4068]
LENGTH=[10,254,20,2,40,4,80,6,160,8,60,10,14,12,26,14,12,16,24,18,48,20,96,22,192,24,72,26,16,28,32,30]
CHANNEL=[0,1,2,3,0,3]

class Bus:
    def __init__(self):
        self.ram=bytearray(2048); self.reg=bytearray(24)
        self.timer=[0]*3; self.length=[0]*4
        self.linear=0; self.reload=False
        self.sweep_div=[0,0]; self.sweep_reload=[False,False]
        self.reset=0
    def __getitem__(self,a):
        if a>=0x8000:return ROM[a-0x8000]
        if a<0x2000:return self.ram[a&2047]
        if a==0x4015:return 15
        return 0
    def __setitem__(self,a,v):
        if a<0x2000:self.ram[a&2047]=v;return
        if not 0x4000<=a<0x4018:return
        r=a-0x4000;self.reg[r]=v;ch=r//4
        if r in (1,5):self.sweep_reload[ch]=True
        if r in (2,6,10):self.timer[ch]=(self.timer[ch]&0x700)|v
        if r in (3,7,11):
            self.timer[ch]=(self.timer[ch]&255)|((v&7)<<8)
            self.length[ch]=LENGTH[v>>3]
            if ch==2:self.reload=True
            else:self.reset|=1<<ch
        if r==15:self.length[3]=LENGTH[v>>3]
    def key(self,slot):
        # Excludes CPU stack/scratch and oscillator phase. All sequencer and
        # sweep/counter state that can affect future control events is kept.
        state=bytearray(self.ram[0x680:0x6e9])
        # Noise skips the pitch/modulation path, so its unused free-running
        # note-age counter cannot affect future output. Triangle uses bit 4.
        if CHANNEL[slot]==3:
            state[0x15]=0;state[0x17]=0 # Aux noise slot 5 shares slot 3's age.
        if slot==2:state[0x14]&=31
        return (bytes(self.ram[0x98:0xe5]),bytes(state),bytes(self.reg),
                tuple(self.timer),tuple(self.length),self.linear,self.reload,
                tuple(self.sweep_div),tuple(self.sweep_reload))
    def quarter(self,half):
        if self.reload:self.linear=self.reg[8]&127
        elif self.linear:self.linear-=1
        if not self.reg[8]&128:self.reload=False
        if not half:return
        for ch in range(4):
            halt=self.reg[ch*4]&(128 if ch==2 else 32)
            if self.length[ch] and not halt:self.length[ch]-=1
        for ch in range(2):
            r=self.reg[ch*4+1];shift=r&7;t=self.timer[ch]
            change=t>>shift
            target=t-change-(ch==0) if r&8 else t+change
            if self.sweep_div[ch]==0 and r&128 and shift and t>=8 and 0<=target<=2047:
                self.timer[ch]=target
            if self.sweep_div[ch]==0 or self.sweep_reload[ch]:
                self.sweep_div[ch]=(r>>4)&7;self.sweep_reload[ch]=False
            else:self.sweep_div[ch]-=1
    def event(self,ch):
        # Average the four APU quarter-frame windows into one control frame.
        pitches=[];gains=[]
        for q in range(4):
            self.quarter(q%2==1)
            if ch<2:
                t=self.timer[ch];r=self.reg[ch*4+1];target=t+(t>>(r&7))
                gain=self.reg[ch*4]&15
                if not self.length[ch] or t<8 or (not r&8 and target>2047):gain=0
                pitches.append(CPU_HZ/(16*(t+1)));gains.append(gain)
            elif ch==2:
                pitches.append(CPU_HZ/(32*(self.timer[2]+1)))
                gains.append(15 if self.linear and self.length[2] and self.timer[2]>=2 else 0)
            else:
                pitches.append(0);gains.append((self.reg[12]&15) if self.length[3] else 0)
        gain=round(sum(gains)/4)
        if ch==3:
            assert not self.reg[14]&128,'Unexpected short-mode NES noise'
            divider=max(1,min(128,round(NOISE_PERIOD[self.reg[14]&15]*SAMPLE_HZ/CPU_HZ)))
            step=((divider-1)<<1)|1;wave=0
        else:
            step=max(0,min(65535,round(sum(pitches)/4*65536/SAMPLE_HZ)))
            wave=(self.reg[ch*4]>>6) if ch<2 else 4
        return (step,(wave<<4)|gain|(128 if self.reset&(1<<ch) else 0))

def init(sound):
    b=Bus();c=CPU(b);c.call(0xcc56,10000);c.a=sound;c.call(0xcc8e,10000)
    return b,c

def extract(sound,slot):
    b,c=init(sound)
    for s in range(6):
        if s!=slot:b.ram[0x680+s]=0
    seen={};events=[]
    for frame in range(65536):
        key=b.key(slot)
        if key in seen:return events,seen[key]
        seen[key]=frame;b.reset=0;c.call(0xce3c,10000)
        event=b.event(CHANNEL[slot])
        if not b.ram[0x680+slot]:return events,None
        events.append(event)
    raise RuntimeError(f'No exact loop/end for request {sound}, lane {slot}')

def encode(events,loop):
    data=bytearray();at=0;loop_byte=None
    while at<len(events):
        if at==loop:loop_byte=len(data)
        end=at+1
        while end<len(events) and end-at<254 and end!=loop and events[end]==events[at]:end+=1
        step,control=events[at];data+=struct.pack('<BHB',end-at,step,control);at=end
    data+=b'\0\0\0\0' if loop is None else b'\xff'+struct.pack('<H',loop_byte//4)+b'\0'
    return bytes(data),loop_byte

def main():
    # Header + 70 directories of six 16-bit absolute stream offsets.
    tables=(ROOT/'mode74/game/nes-tables.bin').read_bytes()
    directory=16+len(tables)
    payload=bytearray(b'QBAUD01\0'+b'\0'*8+tables+b'\0'*(70*12))
    unique={};clips=[];requests=[];extracted={}
    for sound in range(1,70):
        b,c=init(sound);lanes=[]
        for slot in range(6):
            if not b.ram[0x680+slot]:continue
            pointer=b.ram[0x69e+slot]|(b.ram[0x6a4+slot]<<8)
            identity=(pointer,slot,sound==69)
            if identity not in extracted:extracted[identity]=extract(sound,slot)
            events,loop=extracted[identity];encoded,loop_byte=encode(events,loop)
            key=encoded
            if key not in unique:
                offset=len(payload);stream=bytearray(encoded)
                if loop is not None:struct.pack_into('<H',stream,len(stream)-3,(offset+loop_byte)//4)
                payload+=stream;unique[key]=offset
                clips.append(dict(offset=offset,bytes=len(stream),frames=len(events),loop_frame=loop))
            offset=unique[key];struct.pack_into('<H',payload,directory+sound*12+slot*2,offset//4)
            lanes.append(dict(lane=slot,offset=offset,frames=len(events),loop_frame=loop))
        requests.append(dict(id=sound,lanes=lanes))
        print(f'NES audio {sound}/69: {len(payload)} bytes',flush=True)
    stream_bytes=len(payload)
    sprites=(ROOT/'mode74/game/sprite-tiles.bin').read_bytes()
    assert len(payload)<=65536 and len(sprites)%32==0
    payload+=bytes(65536-len(payload))+sprites
    assert len(payload)<=131072
    assert len(payload)<=0x1c000, 'Sprite payload must not overlap the game snapshot'
    struct.pack_into('<HH',payload,8,len(payload)//4,directory)
    # Byte sum checked while transferring from SD to SPI RAM at startup.
    checksum=sum(payload[16:])&65535;struct.pack_into('<H',payload,12,checksum)
    waves=bytearray()
    for duty in [(0,1,0,0,0,0,0,0),(0,1,1,0,0,0,0,0),
                 (0,1,1,1,1,0,0,0),(1,0,0,1,1,1,1,1)]:
        mean=sum(duty)*16
        waves.extend((duty[i//32]*128-mean)&255 for i in range(256))
    triangle=list(range(15,-1,-1))+list(range(16))
    waves.extend((triangle[i//8]*8-60)&255 for i in range(256))
    out=ROOT/'mode74/game';(out/'assets.dat').write_bytes(payload);(out/'audio-waves.bin').write_bytes(waves)
    (out/'audio-assets.h').write_text(f'/* Generated from the supplied NES cartridge. */\n#define NES_AUDIO_BYTES {len(payload)}UL\n#define NES_AUDIO_STREAM_BYTES {stream_bytes}UL\n#define NES_AUDIO_DIRECTORY {directory}\n#define NES_AUDIO_CHECKSUM {checksum}\n')
    report=dict(result='PASS',source_sha256=hashlib.sha256(raw).hexdigest(),requests=requests,
                unique_clips=clips,dependency_bytes=len(payload),waveform_bytes=len(waves),sprite_cache_bytes=len(sprites),original_nes_sprite_pixels=True,
                control_rate_hz=60,original_driver_entrypoints=['CC56','CC8E','CE3C'],
                conversion='Original sequencer, resolved APU sweep/triangle counters; Uzebox inline mixer',
                payload_sha256=hashlib.sha256(payload).hexdigest())
    dest=ROOT/'verification/nes-audio';dest.mkdir(parents=True,exist_ok=True)
    (dest/'assets.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({k:v for k,v in report.items() if k not in ('requests','unique_clips')}))

if __name__=='__main__':main()
