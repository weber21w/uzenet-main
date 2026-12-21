#!/usr/bin/env python3
"""Record real OCR2A writes while the packaged ROM runs in an AVR emulator.

The game and native music player execute normally. The owned test fixture
disables CPUs/bombs and restarts the selected cached stream through its RAM
player state. No software synth, source SPC audio, normalization or EQ is used.
WAV output reconstructs the DAC's sample-and-hold levels at 44.1 kHz from
actual AVR cycle timestamps. PWM carrier and physical analog filtering are
not simulated by this export.
"""
from pathlib import Path
import argparse,hashlib,json,os,re,shutil,socket,subprocess,sys,time,wave,zlib
import numpy as np
from music_format import events as music_events
ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu,TC
F_CPU=28636360


def main():
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('--rom',type=Path,default=ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE')
    p.add_argument('--output',type=Path,required=True)
    p.add_argument('--seconds',type=int,default=12)
    p.add_argument('--full-loops',action='store_true')
    p.add_argument('--family',choices=('alternate','standard'),default='alternate',help='Battle theme pair to record')
    isolation=p.add_mutually_exclusive_group()
    isolation.add_argument('--drums-only',action='store_true',help='Mute tonal note velocities in the private cached stream for an isolated native percussion audition')
    isolation.add_argument('--channels',nargs='+',type=int,choices=range(5),help='Retain only these music channels in the private cached stream')
    args=p.parse_args();out=args.output.resolve();out.mkdir(parents=True,exist_ok=True)
    labels=('STAGE','STAGE_CRITICAL')if args.family=='standard'else('STAGE_ALT','STAGE_ALT_CRITICAL')
    theme=0 if args.family=='standard'else 4
    blob=args.rom.read_bytes();rom=out/'MGABMBER.UZE';rom.write_bytes(blob)
    symbols={}
    for m in(2,29):
        nm=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'.resident-midi-network-pipeline-map{m}/resident.elf'],text=True)
        symbols[m]={n:int(v,16)for v,_,n in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',nm,re.M)}
    probe=out/'layout.c';probe.write_text('#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n#include "kernel.h"\nconst uint8_t layout[] __attribute__((section(".probe")))={sizeof(struct TrackStruct),offsetof(struct TrackStruct,priority),offsetof(struct TrackStruct,noteVol)};\n')
    flags=['NO_CHANNEL_ALLOC','NO_MIDI_EXPRESSION','NO_MIDI_VOLUME','NO_PATCH_WAVE_STATE','NO_PC_NOTE_HOLD','NO_PCM_PATCHES']
    subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-I'+str(ROOT/'kernel'),'-DVIDEO_MODE=3','-DSOUND_MIXER=1','-DSOUND_CHANNEL_5_ENABLE=1',*['-D'+f for f in flags],'-c',probe,'-o',out/'layout.o'],check=True)
    subprocess.run([TC/'avr-objcopy','-O','binary','-j','.probe',out/'layout.o',out/'layout.bin'],check=True)
    size,priority,note_vol=(out/'layout.bin').read_bytes()
    with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    cfg=out/'guest.cfg';cfg.write_text(f'ResidentBootloader=1\nResidentBootloaderFile={ROOT}/default/Bootloader.hex\nFastFlash=1\nFrameRateLimiter=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
    emu=child=None;sy={};report={'passed':True,'rom_sha256':hashlib.sha256(blob).hexdigest(),'capture':'actual AVR OCR2A register writes','F_CPU':F_CPU,'output_rate':44100,'tracks':{}}
    def read(name,n=1):return emu.read(sy,name,n)
    def overlay(m):
        nonlocal sy
        at=61952 if m==29 else (m+1)*61952
        expected=zlib.crc32(blob[at+512:at+61952])
        for _ in range(60):
            emu.frames(30)
            if emu.block('FLASH',5142,1)==bytes([m])and emu.cmd('GET_ROM_INFO')['live_flash_crc32']==expected:
                sy=symbols[m]
                if m==29 and read('guistate')[0]in(8,9):return
                if m!=29 and read('gamestate')[0]&2:return
        raise AssertionError(('overlay timeout',m))
    with(out/'emulator.log').open('w')as log:
        try:
            child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=out,stdout=log,stderr=subprocess.STDOUT,env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
            deadline=time.monotonic()+20
            while emu is None:
                try:emu=Emu(port)
                except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
            emu.cmd('LOAD_ROM WAIT '+str(rom));emu.cmd('SD_PRESET NORMAL');emu.frames(2500);emu.key(8);overlay(29)
            emu.key(8);emu.key(128);emu.key(128);emu.key(8);overlay(2)
            for pc in(0,0xf030//2,0x1404//2):emu.cmd(f'BREAK SET {pc}')
            emu.stop(sy,'Logic');emu.put(sy,'bot_mask',[0]);emu.put(sy,'padstate',[0]*8);emu.put(sy,'oldpadstate',[0]*8)
            for bomb in range(16):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
            header=(ROOT/'data/music_stream.inc').read_text()
            expected_cache=blob[30*61952:30*61952+72*512]
            assert emu.block('SPIRAM',0,len(expected_cache))==expected_cache
            report['embedded_music_cache_matches_ROM']=True
            if args.drums_only or args.channels is not None:
                keep={3}if args.drums_only else set(args.channels)
                cache=bytearray(expected_cache);muted=0
                for label in labels:
                    start=int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U',header)[1])
                    length=int(re.search(rf'#define {label}_SONG_LENGTH (\d+)U',header)[1])
                    for event in music_events(cache[start:start+length]):
                        status=event.payload[0]
                        if status&240==144 and status&15 not in keep and event.payload[2]:
                            cache[start+event.data_offset+1]=0;muted+=1
                for first in range(0,len(cache),128):
                    block=cache[first:first+128]
                    if block!=expected_cache[first:first+128]:
                        emu.cmd(f'WRITE_MEM SPIRAM {first} '+' '.join(map(str,block)))
                assert emu.block('SPIRAM',0,len(cache))==cache
                report['private_fixture']={'retained_channels':sorted(keep),'note_velocities_muted':muted,'percussion_bytes_unchanged':3 in keep,'ROM_unchanged':True}
            manifest=json.loads((ROOT/'data/music/sequences/manifest.json').read_text())
            for label,stem in zip(labels,('normal','fast')):
                emu.stop(sy,'Logic');start=int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U',header)[1])
                for name in('songPos','loopStart'):emu.put(sy,name,list((start+1).to_bytes(2,'little')))
                for name in('currDeltaTime','nextDeltaTime','music5_volume'):emu.put(sy,name,[0])
                emu.put(sy,'midi_slide_delta',[0,0]);emu.put(sy,'masterVolume',[128]);emu.put(sy,'playSong',[1])
                emu.put(sy,'roundtime',list((60000).to_bytes(2,'little')))
                emu.put(sy,'midi_battle_state',[theme if stem=='normal'else theme|1])
                for ch in range(5):
                    for off in(priority,note_vol):emu.cmd(f'WRITE_MEM SRAM {(sy["tracks"]+ch*size+off)&4095} 0')
                emu.frames(1) # Align all subsequent chunks to video-field boundaries.
                assert emu.cmd('AUDIO_DEBUG ENABLE')['enabled']
                cycles=[];values=[];counts=[]
                frames=manifest[label]['duration_frames']if args.full_loops else args.seconds*60
                for first in range(0,frames,8):
                    fields=min(8,frames-first)
                    emu.cmd('AUDIO_DEBUG CLEAR');emu.frames(fields)
                    status=emu.cmd('AUDIO_DEBUG STATUS');assert status['count']==status['event_total']<status['capacity']
                    seq=0;block=[]
                    while len(block)<status['count']:
                        page=emu.cmd(f'AUDIO_DEBUG READ {seq} 256');assert page['events']
                        block+=page['events'];seq=page['next_seq']
                    assert len(block)==status['count']
                    counts.append(len(block));cycles.extend(e['cycle']for e in block);values.extend(e['value']for e in block)
                assert sum(counts)==frames*253,(label,sum(counts),counts[:3])
                raw_ticks=np.array(cycles,dtype=np.int64)
                deltas=np.diff(raw_ticks);deltas[deltas<0]+=1<<32
                assert np.all(deltas>0)
                ticks=raw_ticks[0]+np.r_[0,np.cumsum(deltas)]
                sample_times=ticks[0]+np.arange(round((ticks[-1]-ticks[0])*44100/F_CPU))*F_CPU/44100
                indices=np.searchsorted(ticks,sample_times,side='right')-1
                pcm=(np.array(values,dtype=np.int16)[indices]-128)*256
                path=out/(stem+'-avr-dac.wav')
                with wave.open(str(path),'wb')as wav:
                    wav.setparams((1,2,44100,0,'NONE','not compressed'));wav.writeframes(pcm.astype('<i2').tobytes())
                np.savez_compressed(out/(stem+'-register-writes.npz'),cycles=ticks,values=np.array(values,dtype=np.uint8))
                report['tracks'][label]={'DAC_writes':len(values),'captured_video_fields':frames,'seconds':len(pcm)/44100,'wav':path.name,'sha256':hashlib.sha256(path.read_bytes()).hexdigest(),'rail_samples':sum(v in(0,255)for v in values),'complete_loop':args.full_loops}
                print(label,report['tracks'][label],flush=True)
                emu.cmd('AUDIO_DEBUG DISABLE')
            (out/'capture.json').write_text(json.dumps(report,indent=2)+'\n')
        finally:
            if emu:
                try:emu.cmd('QUIT')
                finally:emu.s.close()
            if child:
                try:child.wait(timeout=5)
                except subprocess.TimeoutExpired:child.kill();child.wait()


if __name__=='__main__':main()
