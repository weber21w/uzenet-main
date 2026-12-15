#!/usr/bin/env python3
"""Optional full-ROM smoke/stack check using CUzeBox's local debug API."""
import argparse
import json
import os
from pathlib import Path
import socket
import subprocess
import time
import wave
from collections import Counter

ROOT = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--emulator', type=Path, required=True)
parser.add_argument('--fixture', action='store_true')
parser.add_argument('--audio', action='store_true',help='capture and verify six effects and sync edges after the AVR fixture')
parser.add_argument('--keep-audio-traces', action='store_true',help='save large raw PWM/sync trace JSON files for debugging')
args = parser.parse_args()
OUT = ROOT / ('default/avr-fixture-test' if args.fixture else 'default/emulator-test')
ROM = ROOT / ('default/tests/authority-avr.uze' if args.fixture else 'default/QuadraPong.uze')
ELF = ROOT / ('default/tests/authority-avr.elf' if args.fixture else 'default/QuadraPong.elf')
OUT.mkdir(exist_ok=True)
with socket.socket() as s:
    s.bind(('127.0.0.1', 0))
    port = s.getsockname()[1]
(OUT/'config.cfg').write_text(f'ApiServer=1\nApiServerPort={port}\nFrameRateLimiter=0\nAudioMasterVolume=0\nRenderPath=3\nDisplayGameOnly=1\nSystemMessages=0\nFrameMerge=0\nFastFlash=0\n')
symbols = {p[-1]: int(p[0], 16) for line in subprocess.check_output(['avr-nm', ELF], text=True).splitlines() if len(p:=line.split()) in (3,4)}
log = (OUT/'emulator.log').open('w')
proc = subprocess.Popen([args.emulator.resolve(), ROM], cwd=OUT, env={**os.environ, 'SDL_VIDEODRIVER':'dummy','SDL_AUDIODRIVER':'dummy','SDL_RENDER_DRIVER':'software'}, stdout=log, stderr=log)
sock = None
try:
    for _ in range(100):
        try:
            sock = socket.create_connection(('127.0.0.1',port), timeout=2)
            break
        except OSError:
            if proc.poll() is not None:
                raise RuntimeError((OUT/'emulator.log').read_text())
            time.sleep(.1)
    assert sock, 'emulator API unavailable'
    sock.settimeout(20)
    stream = sock.makefile('rb')
    json.loads(stream.readline())
    def command(text):
        sock.sendall((text+'\n').encode())
        result = json.loads(stream.readline())
        assert result.get('ok'), (text,result)
        return result
    def wait_paused():
        for _ in range(2000):
            if command('GET_STATE')['paused']:
                return
            time.sleep(.005)
        raise TimeoutError('emulator did not pause')
    def frames(n):
        command(f'RUN_FRAMES {n}');wait_paused()
    def read(name,n=1):
        return b''.join(bytes(command(f'READ_MEM SRAM {(symbols[name]+at)&4095} {min(128,n-at)}')['values']) for at in range(0,n,128))
    def press(mask,n=3):
        command(f'SET_INPUT 0 {mask} {n+1}')
        frames(n)
        command('SET_INPUT 0 0 3')
        frames(3)
    def screenshot(name):
        if name=='game.png':frames(1)
        else:command('RESUME');time.sleep(.06)
        info=command('SCREENSHOT_CAPTURE');command('PAUSE');data=bytearray()
        while len(data)<info['size']:
            data.extend(command(f'SCREENSHOT_READ {len(data)} 4096')['values'])
        (OUT/name).write_bytes(data);command('SCREENSHOT_CLEAR')
        from PIL import Image
        import io
        im=Image.open(io.BytesIO(data));im.save(OUT/name)
        if name=='game.png':
            # Export the actual composed tile framebuffer at native pixel
            # proportions. The raw signal buffer has wide NTSC sample pixels.
            im.save(OUT/'game-signal.png')
            # Stop after the compositor, rather than mid-way through the
            # next pre-vsync background rebuild.
            command(f'RUN_TO {symbols["ProcessSprites"]//2}');wait_paused()
            command('STEP_OUT');wait_paused()
            video=read('vram',768);ram=read('ram_tiles',1536)
            flash=ROM.read_bytes()[512:];base=symbols['tile_data'];pixels=bytearray()
            for y in range(192):
                for x in range(256):
                    tile=video[(y//8)*32+x//8];at=(y&7)*8+(x&7)
                    c=ram[tile*64+at] if tile<24 else flash[base+(tile-24)*64+at]
                    pixels.extend(((c&7)*255//7,((c>>3)&7)*255//7,((c>>6)&3)*255//3))
            im=Image.frombytes('RGB',(256,192),bytes(pixels)).resize((512,384),Image.Resampling.NEAREST)
            im.save(OUT/name)
        assert len(im.getcolors(im.width*im.height))>=2, 'empty screenshot'
        if name=='game.png':assert len(im.getcolors(im.width*im.height))>5, 'missing arena colors'

    command('LOAD_ROM WAIT '+str(ROM))
    try:command('STACK_PROBE CLEAR');has_stack=True
    except AssertionError:has_stack=False
    if args.fixture:
        frames(2200)
        assert read('fixture_error')==b'\0', ('AVR ownership failed',read('fixture_error'))
        assert read('fixture_ready')==b'\2'
        assert int.from_bytes(read('fixture_handoffs',2),'little')==64
        assert int.from_bytes(read('fixture_steps',2),'little')==2048
        assert int.from_bytes(read('fixture_overruns',2),'little')==0, ('missed fields',int.from_bytes(read('fixture_overruns',2),'little'), 'audio underruns',read('qp_audio_underruns'))
    else:
        frames(30);screenshot('title.png')
        press(8)  # local setup
        for _ in range(5):press(32)
        press(8)  # start battle
        assert read('playing')==b'\x01', 'local match did not start'
        # Capture all four paddles during the automatic serve countdown.
        frames(8);screenshot('game.png');frames(112)
        for _ in range(16):
            press(2|16,20);press(2|32,20);press(0,20)
    audio_report=None
    if args.audio:
        assert args.fixture, '--audio needs --fixture'
        command('AUDIO_DEBUG ENABLE');command('LOGIC_TRACE MASK 4');command('LOGIC_TRACE ENABLE')
        effects=[];montage=bytearray()
        for effect,name in enumerate(('paddle','wall','serve','goal','elimination','winner')):
            command('AUDIO_DEBUG CLEAR');command('LOGIC_TRACE CLEAR')
            command(f'WRITE_MEM SRAM {symbols["fixture_sound"]&4095} {effect}')
            events=[];sync=[];seq=lseq=0
            for chunk in range(6):
                frames(4)
                while True:
                    r=command(f'AUDIO_DEBUG READ {seq} 256');events+=r['events'];seq=r['next_seq']
                    if not r['count']:break
                status=command('LOGIC_TRACE STATUS')
                while lseq<status['first_seq']+status['count']:
                    want=min(384,status['first_seq']+status['count']-lseq)
                    r=command(f'LOGIC_TRACE READ {lseq} {want}');sync+=r['events'];lseq=r['next_seq']
            assert all(b['seq']==a['seq']+1 for a,b in zip(sync,sync[1:])), 'trace read skipped events'
            pcm=bytes(e['value'] for e in events)
            with wave.open(str(ROOT/'default/audio'/f'{name}.wav'),'rb') as f:golden=f.readframes(f.getnframes())
            offset=pcm.find(golden);assert offset>=0, ('AVR PCM differs from reference',name,len(pcm))
            assert pcm[-128:]==bytes([128])*128, ('effect did not end at neutral',name)
            if args.keep_audio_traces:
                (OUT/f'audio-{name}.json').write_text(json.dumps(dict(pwm=events,sync=sync)))
            widths=Counter(b['abs_cycle']-a['abs_cycle'] for a,b in zip(sync,sync[1:]) if a['value']==0 and b['value']==1)
            periods=Counter(b['abs_cycle']-a['abs_cycle'] for a,b in zip([e for e in sync if e['value']==0],[e for e in sync if e['value']==0][1:]))
            assert set(widths)=={68,136,774}, ('sync pulse width changed',name,widths)
            # Masked pointer publication can delay one interrupt by two CPU
            # clocks; require bounded, canceling latency and exact pulse widths.
            jitter={p:min((p-base for base in (910,1820)),key=abs) for p in periods}
            assert max(map(abs,jitter.values()))<=2 and sum(periods[p]*d for p,d in jitter.items())==0, ('scanline period changed',name,periods)
            assert read('qp_audio_underruns')==b'\0'
            measured_rate=round((len(events)-1)*28636360/(events[-1]['cycle']-events[0]['cycle']))
            effects.append(dict(name=name,effective_pcm_rate_hz=measured_rate,matched_samples=len(golden),pwm_writes=len(pcm),neutral_tail=True,sync_width_cycles=dict(widths),sync_period_cycles=dict(periods)))
            montage+=pcm[offset:offset+len(golden)]+bytes([128])*1967
        with wave.open(str(ROOT/'default/audio/emulator-preview.wav'),'wb') as f:
            f.setnchannels(1);f.setsampwidth(1);f.setframerate(measured_rate);f.writeframes(montage)
        # Every consumer path must retain the same cycle budget, including
        # deliberately starved/saturated diagnostics that ordinary play avoids.
        consumer_paths=[]
        for name,head,expected,under in (('sample',1,0,0),('idle',0,0,0),('underrun',0,1,254),('saturated',0,1,255)):
            command(f'RUN_TO {symbols["qp_pcm_sample"]//2}');wait_paused()
            saved={k:read(k,n) for k,n in (('qp_audio_head',2),('qp_audio_tail',2),('qp_audio_expected',1),('qp_audio_underruns',1))}
            for key,data in (('qp_audio_head',[head,0]),('qp_audio_tail',[0,0]),('qp_audio_expected',[expected]),('qp_audio_underruns',[under])):
                command(f'WRITE_MEM SRAM {symbols[key]&4095} '+ ' '.join(map(str,data)))
            before=command('READ_REGS')['cycle'];command('STEP_OUT');wait_paused()
            elapsed=(command('READ_REGS')['cycle']-before)&0xffffffff
            assert elapsed==55, ('PCM path timing',name,elapsed)
            assert read('qp_audio_underruns')[0]==(255 if expected else under)
            assert int.from_bytes(read('qp_audio_tail',2),'little')==head
            for key,data in saved.items():command(f'WRITE_MEM SRAM {symbols[key]&4095} '+ ' '.join(map(str,data)))
            consumer_paths.append(dict(name=name,body_plus_return_cycles=elapsed))
        audio_report=dict(passed=True,effects=effects,consumer_paths=consumer_paths,underruns=0,reference='Decoded synthesized WAVs compared byte-for-byte with actual AVR OCR2A writes')
        (ROOT/'default/audio/emulator-results.json').write_text(json.dumps(audio_report,indent=2)+'\n')
    assert read('qp_audio_underruns')==b'\0', ('audio underruns',read('qp_audio_underruns'))
    stack=command('STACK_PROBE') if has_stack else {'minimum_sp':0x10ff}
    static_end=symbols['__bss_end']&65535
    assert stack['minimum_sp']>=static_end, (stack,static_end)
    report={'passed':True,'stack':stack if has_stack else None,'static_end':static_end,'gap_bytes':stack['minimum_sp']+1-static_end if has_stack else None,'game_state':list(read('game',8)),'audio':audio_report,'audio_underruns':read('qp_audio_underruns')[0],'fixture':({name:int.from_bytes(read(name,2),'little') for name in ('fixture_steps','fixture_handoffs','fixture_messages','fixture_overruns')} if args.fixture else None)}
    (OUT/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report))
    command('QUIT')
finally:
    if sock:sock.close()
    if proc.poll() is None:
        proc.terminate()
    proc.wait(timeout=10)
    if sock:stream.close()
    log.close()
