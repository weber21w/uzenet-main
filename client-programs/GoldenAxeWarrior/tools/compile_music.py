"""Compile complete original PSG tracks, with verified driver-state loops.

The ROM sound driver executes only at build time. A loop is accepted only
after all 512 driver RAM bytes AND the PSG register state repeat, and a
second traversal produces exactly the same ordered writes and end state.
"""
import binascii
import hashlib
import json
import struct
from collections import Counter
from build import ROOT,BUILD
from trace_audio import Z80Machine,ROM_SHA256

class Driver:
    def __init__(self,rom,command):
        self.m=Z80Machine();self.writes=[]
        self.m.set_memory_block(0,rom[:0x8000])
        self.m.set_memory_block(0x8000,rom[0x18000:0x1c000])
        self.m.set_breakpoint(0x4000)
        def output(port,value):
            assert port&255==0x7f
            self.writes.append(value)
        self.m.set_output_callback(output)
        self.period=[0,0,0];self.volume=[15]*4;self.noise=0;self.latch=0
        self.call(0x83ef);self.initial=self.take()
        self.m.memory[0xde08]=command
    def call(self,address):
        self.m.sp=0xd000;self.m.memory[0xd000:0xd002]=b'\x00\x40';self.m.pc=address
        for _ in range(4):
            self.m.ticks_to_stop=60000;self.m.run()
            if self.m.pc==0x4000:return
        raise RuntimeError('Music driver did not return')
    def take(self):
        result=bytes(self.writes);self.writes.clear()
        for b in result:
            if b&128:self.latch=(b>>4)&7
            ch=self.latch>>1
            if self.latch&1:self.volume[ch]=b&15
            elif ch==3:self.noise=b&7
            elif b&128:self.period[ch]=(self.period[ch]&0x3f0)|(b&15)
            else:self.period[ch]=(self.period[ch]&15)|((b&63)<<4)
        return result
    def step(self):self.call(0x8000);return self.take()
    def state(self):
        return bytes(self.m.memory[0xde00:0xe000])+struct.pack('<3H4BBB',*self.period,*self.volume,self.noise,self.latch)

def pack(records):
    result=bytearray();i=0
    while i<len(records):
        if not records[i]:
            n=1
            while n<128 and i+n<len(records) and not records[i+n]:n+=1
            result.append(127+n);i+=n
        else:
            assert len(records[i])<128
            result.extend(bytes([len(records[i])])+bytes(records[i]));i+=1
    return result

def compile_track(rom,command):
    driver=Driver(rom,command);records=[];audible=[];seen={}
    # State before the requested first frame differs from all playing states.
    for frame in range(60000):
        record=driver.step()
        records.append((driver.initial if frame==0 else b'')+record)
        audible.append(any(v<15 for v in driver.volume))
        state=driver.state()
        if state in seen:
            # A state AFTER frame f repeats AFTER frame g. The next loop
            # iteration begins at f+1, preserving the initial intro once.
            start=seen[state]+1;end=frame+1;loop=records[start:end]
            assert [driver.step() for _ in loop]==loop,(command,'unstable loop writes')
            assert driver.state()==state,(command,'unstable loop state')
            looping=any(audible[start:end])
            prefix=pack(records[:start]);body=pack(loop)
            return prefix+body,len(prefix) if looping else None,{
                'command':command,'intro_frames':start,'loop_frames':len(loop) if looping else 0,
                'total_frames':end,'bytes':len(prefix)+len(body),'ending':not looping,
                'state_sha256':hashlib.sha256(state).hexdigest()}
        seen[state]=frame
    raise RuntimeError(f'No proven boundary for music {command:02x}')

def dictionary_bank(payload,entries):
    """Replace frequent complete command frames; preserve every loop boundary."""
    def frames(start,end):
        while start<end:
            count=payload[start]
            assert count!=127,'127 is reserved for dictionary references'
            size=1 if count>=128 else count+1
            assert start+size<=end
            yield start,bytes(payload[start:start+size])
            start+=size
        assert start==end
    counts=Counter(frame for start,end,_ in entries for _,frame in frames(start,end) if frame[0]<128)
    benefit=lambda frame:(len(frame)-2)*counts[frame]-len(frame)-2
    dictionary=sorted((f for f in counts if benefit(f)>0),key=lambda f:(-benefit(f),f))[:256]
    indexes={frame:i for i,frame in enumerate(dictionary)}
    result=bytearray(len(dictionary)*2)
    for i,frame in enumerate(dictionary):
        assert len(result)<65536
        struct.pack_into('<H',result,i*2,len(result));result.extend(frame)
    relocated=[]
    for start,end,loop in entries:
        new_start=len(result);new_loop=0xffffffff
        for at,frame in frames(start,end):
            if at==loop:new_loop=len(result)
            result.extend(bytes((127,indexes[frame])) if frame in indexes else frame)
        assert loop==0xffffffff or new_loop!=0xffffffff
        relocated.append((new_start,len(result),new_loop))
    # Independent expansion checks both the whole stream and its loop suffix.
    def expand(start,end):
        out=bytearray()
        while start<end:
            count=result[start];start+=1
            if count==127:
                index=result[start];start+=1
                at=struct.unpack_from('<H',result,index*2)[0];n=result[at]
                assert n<127
                out.extend(result[at:at+n+1])
            else:
                n=0 if count>=128 else count
                out.append(count);out.extend(result[start:start+n]);start+=n
        assert start==end
        return out
    for old,new in zip(entries,relocated):
        assert expand(new[0],new[1])==payload[old[0]:old[1]]
        if old[2]!=0xffffffff:assert expand(new[2],new[1])==payload[old[2]:old[1]]
    return result,relocated,len(dictionary)


def compile_bank(rom):
    assert hashlib.sha256(rom).hexdigest()==ROM_SHA256
    payload=bytearray();entries=[];report=[]
    for command in range(0x81,0x8e):
        data,loop,info=compile_track(rom,command)
        if command==0x81:(BUILD/'title_music.pack').write_bytes(data)
        at=len(payload);payload.extend(data)
        entries.append((at,len(payload),at+loop if loop is not None else 0xffffffff))
        info.update(start=at,end=len(payload),loop=entries[-1][2]);report.append(info)
        # Independent long-run oracle from the existing isolated trace tool.
        from trace_audio import trace
        initial,reference=trace(rom,command,max(7200,info['total_frames']+2*info['loop_frames']+120))
        reference[0]=initial+reference[0]
        (BUILD/f'music_reference_{command:02x}.psg').write_bytes(b''.join(bytes([len(r)])+bytes(r) for r in reference))
    original_bytes=len(payload)
    payload,entries,dictionary=dictionary_bank(payload,entries)
    for info,entry in zip(report,entries):
        info.update(start=entry[0],end=entry[1],loop=entry[2],resident_bytes=entry[1]-entry[0])
    assert len(payload)<=131072,'Music bank exceeds 128 KiB SPI RAM'
    from extract_game import ROOMS
    from rom_machine import SmsProbe
    rooms=[SmsProbe.load(name).mem[0xc065] for name in ROOMS]
    assert all(0x81<=v<=0x8d for v in rooms)
    crc=binascii.crc_hqx(payload,0xffff)
    header=bytearray(512);header[:8]=b'GAWMUS3\0'
    struct.pack_into('<IHH',header,8,len(payload),len(entries),crc)
    # The catalog is also part of the media identity / validation.
    for i,entry in enumerate(entries):struct.pack_into('<III',header,16+i*12,*entry)
    struct.pack_into('<H',header,172,dictionary)
    header_crc=binascii.crc_hqx(header[:510],0xffff);struct.pack_into('<H',header,510,header_crc)
    (BUILD/'GAWMUS.DAT').write_bytes(header+payload+bytes((-len(payload))%512))
    (BUILD/'music_meta.h').write_text(f'#define MUSIC_FORMAT 51u\n#define MUSIC_DICTIONARY {dictionary}u\n#define MUSIC_BYTES {len(payload)}UL\n#define MUSIC_CRC {crc}u\n#define MUSIC_HEADER_CRC {header_crc}u\n#define MUSIC_TRACKS 13u\n')
    (BUILD/'music_tracks.h').write_text('static const uint32_t music_tracks[13][3] PROGMEM={\n'+
        ',\n'.join('{'+','.join(str(v)+'UL' for v in e)+'}' for e in entries)+'\n};\n'+
        'static const uint8_t room_music[] PROGMEM={'+','.join(map(str,rooms))+'};\n')
    (BUILD/'music_catalog.json').write_text(json.dumps({'rom_sha256':ROM_SHA256,'tracks':report,'rooms':dict(zip(ROOMS,rooms)),'bytes':len(payload),'original_bytes':original_bytes,'dictionary_frames':dictionary,'saved_bytes':original_bytes-len(payload)},indent=2)+'\n')
    print(f'Music: 13 complete tracks, {len(payload)} SPI bytes; {original_bytes-len(payload)} bytes saved losslessly, every stream/loop suffix verified')
