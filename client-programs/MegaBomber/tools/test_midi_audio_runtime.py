#!/usr/bin/env python3
"""Exercise the embedded MIDI cache and real hurry/draw events in an owned AVR."""
from pathlib import Path
import hashlib
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import time
import zlib
from music_format import events as music_events

ROOT=Path(__file__).resolve().parents[1]
sys.path.insert(0,str(ROOT/'resident'))
from check import Emu,TC


def main():
    out=ROOT/f'build/midi-audio-runtime-{time.time_ns()}';out.mkdir()
    probe=out/'layout.c'
    probe.write_text('#include <stdint.h>\n#include <stdbool.h>\n#include <stddef.h>\n#include "kernel.h"\n'
        'const uint8_t layout[] __attribute__((section(".probe")))={sizeof(struct TrackStruct),'
        'offsetof(struct TrackStruct,fxPatchNo),offsetof(struct TrackStruct,priority),'
        'offsetof(struct TrackStruct,patchPlaying),offsetof(struct TrackStruct,noteVol),'
        'offsetof(struct TrackStruct,patchPlayingTime),offsetof(struct TrackStruct,note),'
        'offsetof(struct TrackStruct,patchCommandStreamPos),offsetof(struct TrackStruct,patchNextDeltaTime),'
        'offsetof(struct TrackStruct,patchCurrDeltaTime)};\n')
    flags=['NO_CHANNEL_ALLOC','NO_MIDI_EXPRESSION','NO_MIDI_VOLUME','NO_PATCH_WAVE_STATE','NO_PC_NOTE_HOLD','NO_PCM_PATCHES']
    subprocess.run([TC/'avr-gcc','-mmcu=atmega644','-I'+str(ROOT/'kernel'),'-DVIDEO_MODE=3','-DSOUND_MIXER=1',
        '-DSOUND_CHANNEL_5_ENABLE=1',*['-D'+f for f in flags],'-c',probe,'-o',out/'layout.o'],check=True)
    subprocess.run([TC/'avr-objcopy','-O','binary','-j','.probe',out/'layout.o',out/'layout.bin'],check=True)
    size,fx,priority,playing,note_vol,age,note_field,command_ptr,next_delta,curr_delta=(out/'layout.bin').read_bytes()
    with socket.socket()as sock:sock.bind(('127.0.0.1',0));port=sock.getsockname()[1]
    cfg=out/'guest.cfg';cfg.write_text(f'ResidentBootloader=1\nResidentBootloaderFile={ROOT}/default/Bootloader.hex\nFastFlash=1\nFrameRateLimiter=0\nSerialRoute="0"\nEspEmulationModel="0"\n')
    rom=out/'MGABMBER.UZE';shutil.copy2(ROOT/'build/resident-midi-network-pipeline/MGABMBER.UZE',rom)
    sy={};emu=child=None
    def symbols(m):
        nonlocal sy
        listing=subprocess.check_output([TC/'avr-nm','-n',ROOT/f'.resident-midi-network-pipeline-map{m}/resident.elf'],text=True)
        sy={name:int(value,16)for value,_,name in re.findall(r'^([0-9a-f]+)\s+(\w)\s+(\S+)$',listing,re.M)}
    def read(name,n=1):return emu.read(sy,name,n)
    header=(ROOT/'data/music_stream.inc').read_text()
    resident_rounds='sprite_banks' in json.loads((ROOT/'build/resident-midi-network-pipeline/build-report.json').read_text())
    def song_bounds(label):
        start=int(re.search(rf'#define {label}_SONG_OFFSET (\d+)U',header)[1])
        length=int(re.search(rf'#define {label}_SONG_LENGTH (\d+)U',header)[1])
        return start,length
    def check_alternate_music(label):
        start,length=song_bounds(label)
        assert start<int.from_bytes(read('songPos',2),'little')<start+length,label
        raw=(ROOT/'data/MUSIC.DAT').read_bytes()[start:start+length]
        allowed={0:{0},3:{0}}
        for event in music_events(raw):
            status=event.payload[0]
            if status&240==144 and status&15 in allowed:
                allowed[status&15].add(event.payload[2]*2)
        observed={0:set(),3:set()};slides=[]
        for frame in range(720 if label=='STAGE_ALT'else 240):
            block=read('tracks',size*5)
            for ch in observed:
                if block[ch*size+priority]:continue # Separate live FX from music.
                volume=block[ch*size+note_vol]
                assert volume in allowed[ch],('unexpected native music velocity',label,ch,volume)
                observed[ch].add(volume)
            delta=int.from_bytes(read('midi_slide_delta',2),'little',signed=True)
            if delta:
                step=int.from_bytes(emu.block('SRAM',(sy['mixer']+1)&4095,2),'little')
                target=int.from_bytes(read('midi_slide_target',2),'little')
                slides.append({'frame':frame,'step':step,'delta':delta,'target':target})
            emu.frames(1)
        assert all(any(v for v in values)for values in observed.values()),('missing native lead/drums',label)
        assert len(slides)>=20,('missing native melody slides',label,slides)
        for a,b in zip(slides,slides[1:]):
            if a['target']==b['target'] and a['frame']+1==b['frame']:
                assert b['step']>a['step'] if b['delta']>0 else b['step']<a['step']
        (out/(label.lower()+'-slides.json')).write_text(json.dumps(slides,indent=2)+'\n')
        return {'note_volumes':{str(ch):sorted(values)for ch,values in observed.items()},'observed_slide_frames':len(slides)}
    def check_slide_direction(patch,semitones,note=79):
        emu.stop(sy,'Logic');emu.put(sy,'playSong',[0]);emu.put(sy,'midi_slide_delta',[0,0])
        address=sy['tracks']&4095
        for off,value in[(priority,0),(playing,1),(note_vol,200),(age,0),(note_field,note),(next_delta,0),(curr_delta,0)]:
            emu.cmd(f'WRITE_MEM SRAM {address+off} {value}')
        ptr=(sy[f'patch{patch}']+1).to_bytes(2,'little')
        emu.cmd(f'WRITE_MEM SRAM {address+command_ptr} '+' '.join(map(str,ptr)))
        steps=json.loads((ROOT/'tools/audio_review/fit.json').read_text())['steps']
        at=(sy['mixer']+1)&4095
        emu.cmd(f'WRITE_MEM SRAM {at} '+' '.join(map(str,steps[note].to_bytes(2,'little'))))
        curve=[]
        for _ in range(24):
            emu.frames(1);curve.append(int.from_bytes(emu.block('SRAM',at,2),'little'))
        target=max(0,min(len(steps)-1,note+semitones))
        assert curve[-1]==steps[target],('native slide missed target',patch,note,curve)
        assert all(b>=a for a,b in zip(curve,curve[1:])) if semitones>0 else all(b<=a for a,b in zip(curve,curve[1:]))
        return {'patch':patch,'note':note,'semitones':semitones,'target_note':target,'target_step':curve[-1],'curve':curve}
    def overlay(m):
        expected=zlib.crc32((ROOT/f'.resident-midi-network-pipeline-map{m}/resident.bin').read_bytes().ljust(61440,b'\xff'))
        for _ in range(60):
            emu.frames(30)
            if emu.block('FLASH',5142,1)==bytes([m])and emu.cmd('GET_ROM_INFO')['live_flash_crc32']==expected:
                symbols(m)
                if m==29 and read('guistate')[0]in(8,128):return
                if m!=29 and read('guistate')==b'\0' and read('gamestate')[0]&2 and not(read('gamestate')[0]&16):return
        raise AssertionError(('overlay timeout',m))
    def check_bell_curves():
        fit=json.loads((ROOT/'tools/audio_review/fit.json').read_text())
        checks=[]
        for program,ratios in fit['bell_pitch_curves'].items():
            for key in (76,77,78,80,82,84):
                emu.stop(sy,'Logic');emu.put(sy,'playSong',[0])
                address=(sy['tracks']+size)&4095
                for off,value in [(priority,0),(playing,1),(note_vol,100),(age,0),
                                  (note_field,key),(9,int(program)),(next_delta,0),(curr_delta,0)]:
                    emu.cmd(f'WRITE_MEM SRAM {address+off} {value}')
                ptr=(sy['patch57']+1).to_bytes(2,'little')
                emu.cmd(f'WRITE_MEM SRAM {address+command_ptr} '+' '.join(map(str,ptr)))
                at=(sy['mixer']+7)&4095;expected=fit['steps'][key];curve=[]
                emu.cmd(f'WRITE_MEM SRAM {at} '+' '.join(map(str,expected.to_bytes(2,'little'))))
                for ratio in ratios+[256]*4:
                    expected=expected*ratio//256
                    emu.frames(1)
                    observed=int.from_bytes(emu.block('SRAM',at,2),'little')
                    assert observed==expected,('native bell curve',program,key,len(curve),observed,expected)
                    curve.append(observed)
                checks.append({'program':int(program),'key':key,'steps':curve})
        # An interrupted effect, a muted music note, and another instrument
        # must not inherit the bell's pitch curve or phase correction.
        exclusions=[]
        for program,pri,volume,active in [(55,0,100,1),(57,1,100,1),(57,0,0,1),(57,0,100,0)]:
            emu.stop(sy,'Logic');address=(sy['tracks']+size)&4095
            for off,value in [(priority,pri),(playing,active),(note_vol,volume),(age,0),(9,program)]:
                emu.cmd(f'WRITE_MEM SRAM {address+off} {value}')
            emu.cmd(f'WRITE_MEM SRAM {address+command_ptr} 0 0')
            emu.cmd(f'WRITE_MEM SRAM {at} 52 18');emu.frames(1)
            assert emu.block('SRAM',at,2)==bytes([52,18])
            exclusions.append([program,pri,volume,active])
        (out/'bell-curves.json').write_text(json.dumps(checks,indent=2)+'\n')
        return {'curves':len(checks),'exact_native_fixed_point_steps':True,'tail_holds_target':True,'excluded_states':exclusions}
    def results_screen():
        if not resident_rounds:
            overlay(29);return
        expected=zlib.crc32((ROOT/'.resident-midi-network-pipeline-map2/resident.bin').read_bytes().ljust(61440,b'\xff'))
        writes=read('mb_resident_writes')
        for _ in range(60):
            emu.frames(30)
            if read('guistate')==bytes([128]):break
        assert read('guistate')==bytes([128])
        assert read('mb_resident_writes')==writes and emu.cmd('GET_ROM_INFO')['live_flash_crc32']==expected

    with(out/'emulator.log').open('w')as log:
        try:
            child=subprocess.Popen([ROOT/'build/network-emulator/cuzebox','--headless','--paused','--unthrottled','--api-port',str(port),'--config',cfg],cwd=out,stdout=log,stderr=subprocess.STDOUT,
                env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy'))
            deadline=time.monotonic()+20
            while emu is None:
                try:emu=Emu(port)
                except ConnectionRefusedError:assert time.monotonic()<deadline;time.sleep(.05)
            emu.cmd('LOAD_ROM WAIT '+str(rom));emu.cmd('SD_PRESET NORMAL');emu.frames(2500);emu.key(8);overlay(29)
            music=(ROOT/'data/MUSIC.DAT').read_bytes()
            assert emu.block('SPIRAM',0,len(music))==music,'Title cached stale or incorrect music'
            assert read('masterVolume')==bytes([128])
            for pc in(0,0xf030//2,0x1404//2):emu.cmd(f'BREAK SET {pc}')
            # StartMapChoice toggles this bit when confirming a new match.
            # Select the alternate arrangement explicitly for this audio check.
            emu.put(sy,'midi_battle_state',[0])
            emu.key(8);emu.key(128);emu.key(128);emu.key(8);overlay(2)
            emu.stop(sy,'Logic')
            emu.put(sy,'bot_mask',[0]);emu.put(sy,'padstate',[0]*8);emu.put(sy,'oldpadstate',[0]*8)
            for bomb in range(16):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
            assert read('midi_battle_state')[0]&4,'Alternate theme not selected'
            alternate_normal=check_alternate_music('STAGE_ALT')
            emu.stop(sy,'Logic')
            emu.put(sy,'gameoptions',[read('gameoptions')[0]&~64]) # Hurry must also work without BLITZ.
            for off in(priority,playing):emu.cmd(f'WRITE_MEM SRAM {(sy["tracks"]+4*size+off)&4095} 0')
            emu.put(sy,'roundtime',list((3600).to_bytes(2,'little')))
            at=(sy['tracks']+4*size+fx)&4095
            emu.cmd('WATCH VALUE 0 7');emu.cmd(f'WATCH SET 0 SRAM W {at}');emu.cmd('RESUME');emu.wait()
            hit=emu.cmd('WATCH HIT');assert hit['hit'],'Hurry event did not reach the fifth voice'
            assert emu.block('SRAM',at,1)==bytes([7])
            assert read('midi_battle_state')[0]&1,'Critical theme did not start'
            emu.cmd('WATCH CLEAR ALL');emu.cmd('WATCH HIT CLEAR')
            # The watch stops inside TriggerFx, immediately after StartSong
            # changes its pointer. Let the new stream's first VSync callback
            # replace the preceding song's still-live mixer notes.
            emu.frames(2)
            alternate_fast=check_alternate_music('STAGE_ALT_CRITICAL')
            slide_up=check_slide_direction(43,2)
            slide_down=check_slide_direction(44,-2)
            slide_bounds=[check_slide_direction(43,2,126),check_slide_direction(44,-2,0)]
            bell_curves=check_bell_curves()
            emu.stop(sy,'Logic')
            # A draw ends a real round and crosses the shared result overlay.
            for player in range(4):
                for off in(0,4):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11+off)&4095} 255')
            for bomb in range(16):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
            results_screen();emu.frames(120)
            assert read('guistate')==bytes([128])
            assert emu.block('SRAM',(sy['tracks']+4*size+fx)&4095,1)==bytes([41]),'Draw cue missing'
            # Enter an ordinary round win, then observe the actual AVR player,
            # rather than relying only on the offline preview's note-off model.
            emu.key(8);overlay(2);emu.stop(sy,'Logic')
            emu.put(sy,'bot_mask',[0]);emu.put(sy,'padstate',[0]*8);emu.put(sy,'oldpadstate',[0]*8)
            for player in range(1,4):
                for off in(0,4):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_pl"]+player*11+off)&4095} 255')
            for bomb in range(16):emu.cmd(f'WRITE_MEM SRAM {(sy["mb_bm"]+bomb*7+6)&4095} 255')
            results_screen()
            samples=[]
            for frame in range(180):
                block=read('tracks',size*5)
                samples.append([(block[ch*size+note_vol],block[ch*size+age])for ch in(0,1,2,4)])
                emu.frames(1)
            releases=[]
            for role,ch in enumerate((0,1,2,4)):
                starts=[i for i,s in enumerate(samples)if s[role][0] and s[role][1]==1]
                assert starts,('missing trophy tone',ch)
                start=starts[-1]
                stop=next(i for i in range(start+1,len(samples))if not samples[i][role][0])
                assert stop-start<=4,('trophy final note held too long',ch,start,stop)
                releases.append({'channel':ch,'observed_final_note_frames':stop-start})
            assert not read('playSong')[0],'Trophy stream did not finish promptly'
            assert all(not v for v,_ in samples[-1]),'A trophy tone remained held'
            (out/'trophy-track-samples.json').write_text(json.dumps(samples)+'\n')
            result={'passed':True,'rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),
                'embedded_music_cache_matches':True,'music_bytes':len(music),'game_master_volume':128,
                'hurry_cue_without_blitz':7,'critical_theme_started':True,'draw_cue_after_result_flash':41,
                'no_reset_or_full_boot_flash_after_title':True,'native_track_size':size,
                'trophy_final_notes':releases,'trophy_stream_finished':True,
                'alternate_normal_native_note_volumes':alternate_normal,
                'alternate_fast_native_note_volumes':alternate_fast}
            result['native_bidirectional_slides']=[slide_up,slide_down]
            result['native_slide_table_bounds']=slide_bounds
            result['native_bell_pitch_curves']=bell_curves
            (out/'verification.json').write_text(json.dumps(result,indent=2)+'\n');print('PASS',out,result,flush=True)
        finally:
            if emu:
                try:emu.cmd('QUIT')
                finally:emu.s.close()
            if child:
                try:child.wait(timeout=5)
                except subprocess.TimeoutExpired:child.kill();child.wait()


if __name__=='__main__':main()
