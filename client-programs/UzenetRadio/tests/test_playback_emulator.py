#!/usr/bin/env python3
"""Exercise the built radio through private real services and its PCM mixer.

Usage: python3 tests/test_playback_emulator.py EMULATOR EMULATOR_SOURCE
By default uses private fixtures. Set RADIO_LIVE_CONFIG to an existing
CUzebox config to test its saved TLS developer identity against the live service.
The live run copies the config, preserves TLS verification, and does not edit
account favorites or publish a ROM. It starts and stops station playback.
"""
import hashlib
import json
import os
import signal
from pathlib import Path
import sqlite3
import subprocess
import sys
import time
from radio_service_fixture import start_radio

root = Path(__file__).resolve().parents[1]
server = root.parents[1]
exe, emusrc = [Path(p).resolve() for p in sys.argv[1:3]]
sys.path.insert(0, str(emusrc / 'tools'))
from cuzebox_api import CUzeBoxApi
from uzenet_local import LocalNetwork, run
from test_uzenet_room import port

out = root/'build/playback'/(time.strftime('%Y%m%d-%H%M%S')+('-'+Path(os.environ['RADIO_TEST_ROM']).parent.name if os.getenv('RADIO_TEST_ROM') else ''))
out.mkdir(parents=True)
print('Evidence:', out, flush=True)
live_config = os.getenv('RADIO_LIVE_CONFIG')
pointer_checks=bool(live_config or os.getenv('RADIO_TEST_POINTER'))
rate_checks=bool(os.getenv('RADIO_TEST_RATES'))
stall_checks=bool(os.getenv('RADIO_TEST_STALLS'))
recovery_observations=[]
network = LocalNetwork(server, out/'services', 1, 9600)
api = httpd = None
layout=(root/'radio_layout.h').read_text()
control_row=int(__import__('re').search(r'#define RADIO_PLAYER_CONTROL_ROW (\d+)u',layout)[1])
jitter_capacity=0
room_malformed_offset=16+int(__import__("re").search(r"#define UR_MAX_TUNNEL_PAYLOAD\s+(\d+)", (root/"radio_client_protocol.h").read_text())[1])
symbols = {}
for line in subprocess.check_output(['avr-nm', os.getenv('RADIO_TEST_ELF', str(root/'default/UzenetRadio.elf'))],text=True).splitlines():
    fields = line.split()
    if len(fields) == 3: symbols[fields[2]] = int(fields[0],16) & 65535

def read(address, length):
    data = bytearray()
    while length:
        count = min(length,4096-(address & 4095),128)
        data.extend(api.command(f'READ_MEM SRAM {address & 4095} {count}')['values'])
        address += count
        length -= count
    return bytes(data)

def value(name, length=1):
    return int.from_bytes(read(symbols[name], length), 'little')

def footer_y():
    player=not value('browser_visible') and not value('diagnostics_visible') and not (value('network_ui') and not value('network_background'))
    return 13-(2 if player and control_row==5 else int(player and control_row==6))

def status_y():return footer_y()+1

def status():
    return bytes(api.command(f'READ_MEM SPIRAM {value("ur_radio_ram_bytes",4)-3200} 64')['values']).split(b'\0')[0].decode('ascii','replace')

def wait(check, seconds, label):
    deadline = time.monotonic()+seconds
    while time.monotonic() < deadline:
        if label != 'Main entry' and os.getenv('RADIO_DEBUG_PACKET') and api.command('GET_STATE')['paused']:
            packet=read(symbols['radio_workspace'],102)
            (out/'bad-packet.bin').write_bytes(packet)
            raise AssertionError('Bad AVR audio packet: '+packet.hex())
        if check():
            print(label, 'PASS', flush=True)
            return
        time.sleep(.25)
    raise AssertionError(label+': '+(str(api.command('GET_STATE')) if label=='Main entry' else status()))

def display_row(row):
    tiles=read(symbols['vram']+32*row+1,30)
    return ''.join(chr(t-4+32) if 4<=t<99 else ' ' for t in tiles)

def screenshot(name):
    # Page flags change before the cooperative renderer finishes painting.
    # Capture a settled screen rather than a partially rebuilt tile map.
    frame=api.command('GET_STATE')['frame']
    deadline=time.monotonic()+8
    while api.command('GET_STATE')['frame']<frame+12:
        if time.monotonic()>deadline:raise AssertionError('Screenshot did not reach a settled frame')
        time.sleep(.025)
    # Capture CUEX's displayed game frame. Its raw cycle exporter can omit
    # unchanged glyphs even when the displayed frame and AVR VRAM are correct.
    api.command('SCREENSHOT_SETTINGS SET BYPASS_FILTERS 0')
    # SCREENSHOT_CAPTURE freezes its own image buffer. Keep the AVR running:
    # the external live fixture continues transmitting while CPU is paused.
    capture=api.command('SCREENSHOT_CAPTURE')
    pixels=bytearray()
    while len(pixels)<capture['size']:
        pixels.extend(api.command(f'SCREENSHOT_READ {len(pixels)} 4096')['values'])
    (out/name).write_bytes(pixels)
    api.command('SCREENSHOT_CLEAR')

def capture_sync():
    from collections import Counter
    api.command('LOGIC_TRACE MASK 4');api.command('LOGIC_TRACE CLEAR')
    api.command('LOGIC_TRACE ENABLE');time.sleep(.15);api.command('LOGIC_TRACE DISABLE')
    state=api.command('LOGIC_TRACE STATUS');events=[]
    for seq in range(state['first_seq'],state['first_seq']+state['count'],256):
        events.extend(api.command(f'LOGIC_TRACE READ {seq} 256')['events'])
    widths=Counter();periods=Counter();fall=normal=None
    for e in events:
        if e['type']!='SYNC':continue
        if not e['value']:fall=e['abs_cycle']
        elif fall is not None:
            width=(e['abs_cycle']-fall)&0xffffffff;widths[width]+=1
            if 100<=width<=170:
                if normal is not None:periods[(fall-normal)&0xffffffff]+=1
                normal=fall
    assert widths[136]>100 and set(widths)<={68,136,774},widths
    assert periods[1820]>100 and set(periods)<={1820,18200},periods
    (out/'sync-edges.json').write_text(json.dumps(events,indent=2)+'\n')
    (out/'sync-summary.json').write_text(json.dumps(dict(widths=dict(widths),periods=dict(periods),passed=True),indent=2)+'\n')
    print(f'Steady HSync: {widths[136]} normal pulses at 136 cycles, 1820-cycle lines PASS',flush=True)

def hold(mask, frames, player=0):
    start=api.command('GET_STATE')['frame']
    api.command(f'SET_INPUT {player} {mask} {frames}')
    deadline=time.monotonic()+8
    while api.command('GET_STATE')['frame']<start+frames+5:
        if time.monotonic()>deadline:raise AssertionError('Controller input did not advance')
        time.sleep(.025)

def button(mask):
    hold(mask,30)

def cursor_to(x,y):
    # Drive the actual controller rather than writing the cursor's SRAM state.
    # The target is an 8x8 hit-test cell; stop within its middle six pixels.
    deadline=time.monotonic()+25
    while time.monotonic()<deadline:
        px,py=read(symbols['sprites'],2)
        dx=x*8+4-px;dy=y*8+4-py
        if abs(dx)<=2 and abs(dy)<=2:return
        horizontal=abs(dx)>2
        delta=dx if horizontal else dy
        mask=(128 if delta>0 else 64) if horizontal else (32 if delta>0 else 16)
        hold(mask,min(10,max(2,abs(delta)//2-1)))
    raise AssertionError(('Could not position cursor',x,y,read(symbols['sprites'],2)))

def click(x,y):
    cursor_to(x,y)
    button(256)


try:
    if live_config:
        import re
        config = out/'live.cfg'
        # Reference the existing identity; never read or copy the private key.
        settings = Path(live_config).resolve().read_text()
        for key, setting in dict(ResidentBootloader=0, Baud=9600, SpiRamPagesMode=3, RenderPath=3).items():
            settings = re.sub(r'^'+key+r'=.*$', f'{key}={setting}', settings, flags=re.M)
        config.touch(mode=0o600)
        config.write_text(settings)
    else:
        network.start()
        with sqlite3.connect(network.work/'accounts.db') as db:
            db.execute('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1001,?,?)',('radio.use',int(time.time())))
        httpd = start_radio(network, out, server, run)
        config = network.identities[0]['config']
        config.write_text(config.read_text().replace('ResidentBootloader=1','ResidentBootloader=0'))
    rom = Path(os.getenv('RADIO_TEST_ROM', str(root/'default/UN_RADIO.UZE')))
    rom_digest=hashlib.sha256(rom.read_bytes()).hexdigest()
    api_port = port()
    network.launch([exe,'--headless','--paused','--config',config,'--api-port',str(api_port),rom],cwd=config.parent,name='emulator')
    api = CUzeBoxApi(port=api_port)
    api.wait_ready(20)
    api.command('AUDIO_SCOPE ENABLE')
    api.command('SERIAL_TRACE ON')
    api.command(f'BREAK SET {symbols["main"]//2}')
    api.command('RESUME')
    wait(lambda:api.command('GET_STATE')['paused']==1,15,'Main entry')
    guard_start = symbols['__bss_end']
    guard_end = api.command('READ_REGS')['sp']-16
    address = guard_start
    while address < guard_end:
        count = min(64,guard_end-address,4096-(address & 4095))
        api.command(f'WRITE_MEM SRAM {address & 4095} '+' '.join(['165']*count))
        address += count
    api.command('BREAK CLEAR ALL')
    if os.getenv('RADIO_DEBUG_PACKET'):
        api.command(f'BREAK SET {symbols["radio_bad_audio"]//2}')
    api.command('RESUME')
    wait(lambda:value('capabilities_received')==1,120,'Radio v5 connection')
    jitter_capacity=value('ur_radio_ram_bytes',4)-3200-(value('ur_radio_ram_bytes',4)//128*5)
    if os.getenv('RADIO_TEST_SSL_FAULT'):
        wait(lambda:value('radio_ssl_fault_state')==2 and value('network_state')==9,180,'Injected ESP reset recovered without input')
    if live_config:
        if not value('playback_started'):
            wait(lambda:value('list_count')>0,30,'Favorite stations received')
            for _ in range(3): button(2)
            wait(lambda:value('list_mode')==3 and value('list_count')>0,45,'Curated stations received')
            click(8,5)
    else:
        wait(lambda:value('list_count')==1,30,'Favorite station received')
        # Fresh history must autoplay the first favorite without input.
        assert value('preference_auto_resume') == 1
    wait(lambda:value('playback_started')==1,60,'Audio started')
    # The stream-start flag precedes publication of the first mixed bank.
    # Begin steady playback measurements after that bank contains audio.
    wait(lambda:len(set(read(symbols['mix_buf'],128)))>1,10,'First mixed audio bank')
    if os.getenv('RADIO_TEST_FIRMWARE_DEBUG'):
        # Seed a retained numeric report in the actual external scratch area.
        # Native parser tests independently cover every AT byte/line boundary.
        pages={0:[0x17b736d4,2,3,0,0x17b736d4,1234],
               4:[0x52544332,0x17b736d4,2,10000,1,200],
               7:[0x314b5453,2048,1472,1,0,0],8:[0,32768,1,285,2,0],
               9:[100,1000,25,500,25,500],10:[26748,4960,24000,9000,1000,225]}
        api.command('PAUSE')
        scratch=value('ur_radio_ram_bytes',4)-512
        for page,words in pages.items():
            data=b''.join(word.to_bytes(4,'little') for word in words)
            api.command(f'WRITE_MEM SPIRAM {scratch+page*24} '+' '.join(map(str,data)))
        pending=sum(1<<page for page in pages)
        api.command(f'WRITE_MEM SRAM {symbols["firmware_debug"]&4095} {pending&255} {pending>>8}')
        api.command('RESUME')
        logfile=out/'firmware-debug/firmware-current.jsonl'
        wait(lambda:logfile.exists() and len(logfile.read_text().splitlines())==len(pages),8,'Retained firmware report reached server through real Radio tunnel')
        logged=[json.loads(line) for line in logfile.read_text().splitlines()]
        assert all(row['uid']==1001 and row['words']==pages[row['page']] for row in logged)
        assert value('packet_drops',2)==0 and value('firmware_debug',2)==0
        print('ESP report scratch -> AVR UART -> TLS/Room -> authenticated numeric server log PASS',flush=True)
    if os.getenv("RADIO_TEST_PROFILE"):
        api.command("PROFILE CLEAR");api.command("PROFILE ON")
    observations = []
    for _ in range(int(os.getenv('RADIO_TEST_OBSERVATIONS','60'))):
        pcm = read(symbols['mix_buf'], 128)
        observations.append(dict(wall=time.monotonic(),frames=value('client_frame_clock',2),
                                 emulator_frame=api.command('GET_STATE')['frame'],
                                 malformed=int.from_bytes(read(symbols['radio_workspace']+room_malformed_offset,2),'little'),
                                 buffer=value('jitter_count',4),underruns=value('underruns',2),
                                 bits=value('current_bits'),
                                 missed_banks=value('audio_missed_banks',2) if 'audio_missed_banks' in symbols else 0,
                                 overlapped_refills=value('audio_overlapped_refills',2) if 'audio_overlapped_refills' in symbols else 0,
                                 overlap_trace=list(__import__('struct').unpack('<6H',read(symbols['audio_overlap_trace'],12))) if 'audio_overlap_trace' in symbols else [],
                                 received=value('audio_received_total',4),
                                 drops=value('packet_drops',2),rx_faults=value('radio_rx_faults'),pcm_min=min(pcm),pcm_max=max(pcm)))
        time.sleep(.5)
    (out/'observations.json').write_text(json.dumps(observations,indent=2)+'\n')
    if os.getenv('RADIO_TEST_PROFILE'):
        api.command('PAUSE');api.command('PROFILE OFF')
        profile=[]
        for address in range(0,32768,128):profile+=api.command(f'READ_PROFILE {address} 128')['samples']
        (out/'profile.json').write_text(json.dumps(profile))
        guard=read(guard_start,guard_end-guard_start)
        (out/'profile-stack.json').write_text(json.dumps(dict(intact=next((i for i,b in enumerate(guard) if b!=165),len(guard)),guard_start=guard_start,guard_end=guard_end)))
        api.command('RESUME')
    if os.getenv('RADIO_TEST_FIXED_HIGH4') or os.getenv('RADIO_TEST_FIXED_HIGH8'):
        assert all(o['bits']==(8 if os.getenv('RADIO_TEST_FIXED_HIGH8') else 4) for o in observations),observations
        assert value('current_rate_high')==2
    assert all(o['pcm_max']>o['pcm_min'] for o in observations), observations
    assert observations[-1]['drops']==0, observations[-1]
    assert observations[-1]['underruns']==0, observations[-1]
    assert observations[-1]['malformed']==0, observations[-1]
    assert observations[-1]['missed_banks']==0 and observations[-1]['overlapped_refills']==0,observations[-1]
    assert not (observations[-1]['rx_faults']&0x1d), observations[-1]
    if os.getenv('RADIO_TEST_FIXED_HIGH4') or os.getenv('RADIO_TEST_FIXED_HIGH8'):
        print('Sustained fixed '+('8-bit PCM' if os.getenv('RADIO_TEST_FIXED_HIGH8') else '4-bit ADPCM')+' @47.20 kHz through real UART and PCM mixer PASS',flush=True)
    if os.getenv('RADIO_TEST_DEPTHS') and not live_config:
        baseline_underruns=value('underruns',2)
        click(25,footer_y());wait(lambda:value('diagnostics_visible'),5,'Adaptive audio settings')
        for depth in range(1,5):
            target=depth+2
            for _ in range(7):
                if value('preference_policy')==target:break
                old_policy=value('preference_policy')
                click(22,6)
                wait(lambda:value('preference_policy')!=old_policy,8,'Quality policy acknowledged')
            wait(lambda:value('current_bits')==depth,15,f'Actual AVR accepts{depth}-bit native47 packets')
            assert value('current_rate_high')==2 and value('playback_started')
            assert value('packet_drops',2)==0
            assert value('missed_audio_banks',2)==0 if 'missed_audio_banks' in symbols else True
        click(22,6);wait(lambda:value('preference_policy')==0,8,'Automatic quality restored')
        wait(lambda:value('current_bits')>=2,20,'Automatic quality promotes from1-bit')
        assert value('underruns',2)==baseline_underruns
        click(25,footer_y());wait(lambda:not value('diagnostics_visible'),5,'Return to player after depth changes')
        print('PASS: actual AVR1/2/3/4-bit native47 transitions, fixed policy and automatic promotion without underruns/drops',flush=True)
    if os.getenv('RADIO_TEST_PCM_TRACE'):
        from collections import Counter
        api.command('PAUSE')
        assert value('current_rate_high')==0 and value('jitter_count',4)>16032
        api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
        api.command('RUN_FRAMES 8');api.wait_run_complete(20)
        trace=api.command('AUDIO_DEBUG STATUS');events=[]
        for seq in range(trace['first_seq'],trace['first_seq']+trace['count'],128):
            events+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
        assert all(z['seq']==x['seq']+1 for x,z in zip(events,events[1:])), 'Incomplete API trace'
        (out/'playback-pwm-writes.json').write_text(json.dumps(events,indent=2)+'\n')
        samples=[e['value'] for e in events]
        errors=[sum(x!=z for x,z in zip(samples[phase::2],samples[phase+1::2])) for phase in (0,1)]
        gaps=Counter((z['cycle']-x['cycle'])&0xffffffff for x,z in zip(events,events[1:]))
        report=dict(pair_errors=errors,gaps=dict(gaps),samples=len(samples),bits=value('current_bits'),buffer=value('jitter_count',4))
        (out/'playback-pwm-summary.json').write_text(json.dumps(report,indent=2)+'\n')
        assert min(errors)==0,report
        assert set(gaps)<=set(range(908,913)),report
        api.command('RESUME')
        print('Real decoded low-rate playback: exact paired PWM values and half-line cadence PASS',report,flush=True)
    if os.getenv('RADIO_TEST_EQ'):
        wait(lambda:any(read(symbols['spectrum_levels'],16)),20,'Real received spectrum remains active at one bit')
        assert value('current_bits')==1 and value('spectrum_requested')==5
        border=api.command(f'READ_MEM FLASH {symbols["radio_eq_border_tiles"]} 27')['values']
        empty=bytes([141]*64+[border[9]+4]+[border[0]+4]*30+[border[18]+4])
        wait(lambda:read(symbols['vram'],96)!=empty,5,'One-bit EQ reaches visible ROM tiles')
        screenshot('one-bit-eq.png')
        print('PASS: one-bit playback receives5Hz EQ and draws the actual player',flush=True)
    capture_sync()
    if pointer_checks:
        api.command('EMU_SET input_kbuzem 0')
        before_xy=read(symbols['sprites'],2)
        hold(128,8,1)
        after_xy=read(symbols['sprites'],2)
        assert after_xy[0]>before_xy[0], 'Port 2 did not move the cursor'
        hold(64,8,1)
        assert read(symbols['sprites'],2)[0]<after_xy[0]
        before_xy=read(symbols['sprites'],2)
        api.command('SET_INPUT 1 32 8')
        hold(128,8)
        after_xy=read(symbols['sprites'],2)
        assert after_xy[0]>before_xy[0] and after_xy[1]>before_xy[1], 'Ports were not ORed together'
        hold(8,8,1);wait(lambda:value('paused')==1,5,'Port 2 pause shortcut')
        hold(8,8,1);wait(lambda:value('paused')==0,5,'Port 2 resume shortcut')
        print('Both controller ports and combined directions PASS',flush=True)
        before_volume=value('preference_volume')
        before_selection=value('list_selected')
        cursor_to(4,control_row)
        assert value('preference_volume')==before_volume, 'D-pad changed volume'
        assert value('list_selected')==before_selection, 'D-pad changed station'
        assert read(symbols['sprites']+3,1)[0]==0, 'Sprite cursor is hidden'
        # Exercise the same click hit regions used by the SNES mouse.
        # The dark original art means physically held, not hover/playing.
        cursor_to(4,control_row)
        normal=api.command(f'READ_MEM FLASH {symbols["radio_transport_tiles"]+8} 4')['values']
        pressed=api.command(f'READ_MEM FLASH {symbols["radio_transport_tiles"]+12} 4')['values']
        def transport_cells():
            return list(read(symbols['vram']+control_row*32+3,2))+list(read(symbols['vram']+(control_row+1)*32+3,2))
        wait(lambda:transport_cells()==[t+4 for t in normal],3,'Hover keeps normal UzeMOD button pixels')
        api.command('SET_INPUT 0 256 120')
        wait(lambda:value('paused')==1 and transport_cells()==[t+4 for t in pressed],3,'Held button uses dark UzeMOD pixels')
        screenshot('pressed.png')
        api.command('CLEAR_INPUT 0')
        wait(lambda:transport_cells()==[t+4 for t in normal],4,'Released button restores normal pixels')
        click(6,control_row);wait(lambda:value('paused')==0,5,'Graphical Play after held Pause')
        click(4,control_row);wait(lambda:value('paused')==1,5,'Cursor click pause')
        click(6,control_row);wait(lambda:value('paused')==0,5,'Cursor click resume')
        click(14,control_row);wait(lambda:value('preference_volume')==max(0,before_volume-10),5,'Cursor volume down')
        click(16,control_row);wait(lambda:value('preference_volume')==before_volume,5,'Cursor volume up')
    if os.getenv('RADIO_TEST_FOOTER'):
        def footer_snapshot():
            # Keep the AVR running while the real backend sends audio. Two
            # matching reads outside a staged-row commit give a coherent
            # snapshot without manufacturing a UART backlog by pausing CPU.
            for _ in range(20):
                row=footer_y()
                first=list(read(symbols['vram']+row*32,32))
                second=list(read(symbols['vram']+row*32,32))
                if first==second and value('ui_row_y')!=row:return second
                time.sleep(.005)
            raise AssertionError('Footer snapshot did not settle')
        def expected_footer(x,player=False,settings=False):
            row=[4]*32;row[0]=139;row[31]=140
            for start,label in ((1,'PLAYER' if player else 'STATIONS'),(13,'SEARCH'),(23,'BACK' if settings else 'SETTINGS')):
                inverse=64 if start<=x<start+len(label) else 0
                for index,char in enumerate(label):row[start+index]=4+ord(char)-32+inverse
            return row
        for x in (1,8,9,12,13,18,19,22,23,30,22,13,8):
            cursor_to(x,footer_y())
            time.sleep(.3)
            expected=expected_footer(x)
            for _ in range(4):
                row=footer_snapshot()
                assert row==expected,(x,row,expected)
                time.sleep(.055)
        for x in (10,20):
            click(x,footer_y())
            assert not value('browser_visible') and not value('diagnostics_visible') and not value('modal_visible'),'Footer gap activated a page'
        click(4,footer_y());wait(lambda:value('browser_visible')==1,5,'Footer PLAYER variant')
        cursor_to(6,footer_y());time.sleep(.3)
        assert footer_snapshot()==expected_footer(6,player=True)
        click(4,footer_y());wait(lambda:not value('browser_visible'),5,'Footer returns to STATIONS')
        cursor_to(2,footer_y());time.sleep(.3);screenshot('footer-stations-hover.png')
        cursor_to(14,footer_y());time.sleep(.3);screenshot('footer-search-hover.png')
        cursor_to(29,footer_y());time.sleep(.3);screenshot('footer-settings-hover.png')
        assert not value('packet_drops',2) and not value('underruns',2)
        if control_row in (5,6):
            assert value('radio_frame_height')==(112 if control_row==5 else 120),('Configured player height',value('radio_frame_height'))
            eq=read(symbols['vram'],96)
            assert all(141<=t<=149 for t in eq[:64])
            border=api.command(f'READ_MEM FLASH {symbols["radio_eq_border_tiles"]} 27')['values']
            assert eq[64] in [t+4 for t in border[9:18]] and all(t in [x+4 for x in border[:9]] for t in eq[65:95]) and eq[95] in [t+4 for t in border[18:]]
            assert list(read(symbols['vram']+(13 if control_row==5 else 14)*32,32))==[137]+[136]*30+[138]
        else:
            assert all(141<=t<=149 for t in read(symbols['vram'],96))
            assert list(read(symbols['vram']+3*32,32))==[133]+[135]*30+[134]
        print('Footer exact highlights and borders; full-width EQ above intact player window PASS',flush=True)
    if os.getenv('RADIO_TEST_GUI') and not live_config:
        click(5,control_row+3)
        wait(lambda:value('radio_button_active')==0 and value('playback_started'),20,'First graphical preset')
        for x,expected in ((10,2),(2,0),(2,5),(10,0)):
            click(x,control_row)
            expected_name={0:'Local tone',2:'Second private station',5:'Last private station'}[expected]
            def selected():
                actual=read(symbols['radio_workspace']+room_malformed_offset+6,72).split(b'\0')[0].decode('ascii','replace')
                sessions=json.loads((out/'radio-status.json').read_text())['sessions']
                return (value('radio_button_active')==expected and value('playback_started') and
                        actual==expected_name and any(s['station']==expected_name for s in sessions))
            wait(selected,20,f'Graphical preset cycle to {expected+1}, server and AVR station changed')
            # Verify the actual decoded waveform, not just labels or local selection.
            import math
            # Capture the actual PWM stream after AVR decoding. SPI RAM now
            # retains encoded records, so interpreting its bytes as PCM would
            # measure packet headers and compressed codes instead of audio.
            api.command('AUDIO_DEBUG ENABLE');api.command('AUDIO_DEBUG CLEAR')
            time.sleep(.07)
            api.command('AUDIO_DEBUG DISABLE')
            trace=api.command('AUDIO_DEBUG STATUS');events=[]
            for seq in range(trace['first_seq'],trace['first_seq']+trace['count'],128):
                events+=api.command(f'AUDIO_DEBUG READ {seq} 128')['events']
            pcm=[e['value'] for e in events]
            assert len(pcm)>1024,len(pcm)
            scores={f:sum((v-128)*math.sin(2*math.pi*f*i/47202.79) for i,v in enumerate(pcm))**2+
                      sum((v-128)*math.cos(2*math.pi*f*i/47202.79) for i,v in enumerate(pcm))**2
                    for f in (440,880,1320)}
            expected_frequency={0:440,2:880,5:1320}[expected]
            assert max(scores,key=scores.get)==expected_frequency,(expected,scores)
            print(f'Preset {expected+1}: decoded {expected_frequency} Hz audio confirmed PASS',flush=True)
        offset=lambda:int.from_bytes(read(symbols['wall_clock']+6,2),'little',signed=True)
        wait(lambda:offset()==-360 and value('wall_clock')<24,35,'Account US/Central reaches real ROM clock')
        sys.path.insert(0,str(server/'uzenet-common'))
        from uzenet_preferences import PreferenceStore
        PreferenceStore(out/'preferences').set(1001,'account.timezone','Asia/Kathmandu')
        wait(lambda:offset()==345,40,'Running clock follows changed account timezone')
        assert value('playback_started') and value('packet_drops',2)==0
        print('Account timezone -> real Time packet -> AVR clock; live resync PASS',flush=True)
    # A pinned depth must show. In automatic quality the server starts each
    # stream at 1-bit and promotes it a step every few seconds about 35-45 s
    # in, and the label trails each step, so any native47 depth counts.
    pinned=os.getenv('RADIO_TEST_FIXED_BITS') or ('4' if os.getenv('RADIO_TEST_FIXED_HIGH4') or os.getenv('RADIO_TEST_FIXED_HIGH8') else None)
    label_depths=(int(pinned),) if pinned and not os.getenv('RADIO_TEST_DEPTHS') else (1,2,3,4)
    wait(lambda:any(f'{depth}-BIT' in display_row(status_y()) for depth in label_depths) and '@47.20KHZ' in display_row(status_y()),5,'Native47 playback status label')
    screenshot('playing.png')
    if pointer_checks:
        # Skin clicks change the real video port mask, then restore it.
        mask=api.command('READ_MEM IO 39 1')['values'][0]
        click(20,control_row)
        assert api.command('READ_MEM IO 39 1')['values'][0]!=mask
        screenshot('skin.png')
        click(18,control_row)
        assert api.command('READ_MEM IO 39 1')['values'][0]==mask
        # Exercise navigation and editor cancellation through real controller input.
        click(4,footer_y()); wait(lambda:value('browser_visible')==1,5,'Station browser')
        screenshot('stations.png')
        click(4,footer_y()); wait(lambda:value('browser_visible')==0,5,'Return to player')
        click(25,footer_y()); wait(lambda:value('diagnostics_visible')==1,5,'Audio settings')
        if rate_checks:
            # Enter the low-rate policy through real controls even when the
            # transport fixture began in forced high-rate PCM mode.
            for _ in range(3):
                if value('preference_sample_rate')==1 and not value('current_rate_high'):break
                click(25,10)
                time.sleep(1)
            wait(lambda:value('current_rate_high')==0,30,'Low-rate policy before rate-transition checks')
            wait(lambda:'@15.7KHZ' in display_row(4),5,'15.7 kHz bit-depth label in Settings')
            click(23,7) # A real policy acknowledgement contains a bit-depth label.
            wait(lambda:'@15.7KHZ' in display_row(18),12,'Scrolling status includes the actual sample rate')
            assert value('preference_sample_rate')==1
            before_underruns=value('underruns',2)
            click(25,10)
            wait(lambda:value('preference_sample_rate')==2 and value('current_rate_high')==1,30,'Select 31.4 kHz')
            wait(lambda:'@31.47KHZ' in display_row(4),5,'31.4 kHz bit-depth labels update from packets')
            screenshot('settings-31.4khz.png')
            boundary=value('spectrum_played',4)+value('jitter_count',4)
            wait(lambda:value('spectrum_played',4)>=boundary,60,'31.4 kHz reached playback head')
            assert value('playback_started') and value('underruns',2)==before_underruns
            assert value('packet_drops',2)==0
            capture_sync()
            click(25,10)
            wait(lambda:value('preference_sample_rate')==0,10,'Select automatic sample rate')
            click(25,10)
            wait(lambda:value('preference_sample_rate')==1 and value('current_rate_high')==0,30,'Return to 15.7 kHz')
            wait(lambda:'@15.7KHZ' in display_row(4),5,'Bit-depth labels return to 15.7 kHz')
            boundary=value('spectrum_played',4)+value('jitter_count',4)
            wait(lambda:value('spectrum_played',4)>=boundary,60,'15.7 kHz reached playback head')
            assert value('underruns',2)==before_underruns and value('packet_drops',2)==0
            assert not (value('radio_rx_faults')&0x1d), value('radio_rx_faults')
            assert int.from_bytes(read(symbols['radio_workspace']+room_malformed_offset,2),'little')==0
        screenshot('settings.png')
        click(25,footer_y()); wait(lambda:value('diagnostics_visible')==0,5,'Close settings')
    if os.getenv('RADIO_TEST_BUFFER_DEADLOCK') and not live_config:
        # Recreate capture338: playback stopped with89808 PCM samples,
        # above the75% probe exemption but below the98304 restart reserve.
        button(8);wait(lambda:value('paused'),5,'Pause to prepare captured buffer state')
        rebuffer_level=jitter_capacity*3//4+48
        room=next(p for p in network.processes if str(network.work/'room') in p.args)
        room.send_signal(signal.SIGSTOP)
        try:
            time.sleep(1)
            api.command('PAUSE');api.command(f'BREAK SET {symbols["pump_uart"]//2}');api.command('RESUME')
            wait(lambda:api.command('GET_STATE')['paused'],3,'Quiescent buffer deadlock injection')
            api.command('BREAK CLEAR ALL')
            def put_value(name,n,width=1):
                api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(str(b) for b in n.to_bytes(width,'little')))
            put_value('paused',0);put_value('playback_started',0);put_value('playback_notice',0)
            put_value('jitter_count',rebuffer_level,4)
            put_value('jitter_tail',(value('jitter_head',4)-rebuffer_level)%jitter_capacity,4)
            put_value('last_audio_tick',value('client_frame_clock',2),2)
            put_value('stall_stage',0);put_value('pending_action',0)
            put_value('station_connecting',0);put_value('stream_failure',0)
            api.command('RESUME')
            wait(lambda:value('network_state')==1 and value('network_reconnecting'),6,'High buffer below resume threshold still resets dead link')
            assert value('jitter_count',4)==rebuffer_level,'Rebuffering consumed PCM while stopped'
            recovery_observations.append(dict(kind='captured-buffer-deadlock',buffer=rebuffer_level,reset=True))
        finally:room.send_signal(signal.SIGCONT)
        wait(lambda:not value('network_ui') and value('playback_started'),120,'Captured buffer deadlock resumes audio automatically')
        print(f'Captured buffering deadlock scaled to {rebuffer_level} samples recovered PASS',flush=True)

    if stall_checks and not live_config:
        gate=out/'pause-audio'
        def fast_wait(check,seconds,label):
            deadline=time.monotonic()+seconds
            while time.monotonic()<deadline:
                if check():
                    print(label,'PASS',flush=True);return
                time.sleep(.01)
            raise AssertionError(label+': '+status())
        def age():return (value('client_frame_clock',2)-value('last_audio_tick',2))&65535
        wait(lambda:value('jitter_count',4)>=4*47203 and age()<5,30,'Four-second reserve before delivery-gap test')
        before=value('local_reconnects',2);before_underflow=value('underruns',2)
        gate.touch()
        try:
            fast_wait(lambda:value('stall_stage')==1 and value('server_pong_received')==1,3,'Early Ping reaches live service')
            fast_wait(lambda:age()>=210,5,'3.5-second delivery gap retains source and buffered audio')
            assert value('playback_started') and value('underruns',2)==before_underflow
            assert value('local_reconnects',2)==before
        finally:gate.unlink(missing_ok=True)
        fast_wait(lambda:age()<5 and value('stall_stage')==0,5,'Audio arrival cancels probe')
        assert value('local_reconnects',2)==before

        wait(lambda:value('jitter_count',4)>24000 and age()<5,20,'Reserve before source-stall test')
        gate.touch()
        try:
            fast_wait(lambda:value('local_reconnects',2)>before,6,'PONG selects source restart after reserve drains')
            assert value('network_ui')==0,'Healthy TLS link was reset for a source-only stall'
            recovery_observations.append(dict(kind='source-stall',network_reset=False))
        finally:gate.unlink(missing_ok=True)
        wait(lambda:age()<5 and value('playback_started')==1,30,'Restarted source resumes audio')

        # Start a fresh station buffer after the deliberate source interruption.
        button(1);wait(lambda:value('streaming_requested')==0,10,'Stop after source-only recovery')
        button(8);wait(lambda:value('playback_started')==1,30,'Refill before silent-link test')
        wait(lambda:value('jitter_count',4)>35000 and age()<5,20,'Reserve before silent-link test')
        room=next(p for p in network.processes if str(network.work/'room') in p.args)
        # Suspend the whole TLS peer, including PONGs. A six-second transport
        # delay must not be mistaken for a dead ESP connection.
        before=value('local_reconnects',2)
        room.send_signal(signal.SIGSTOP)
        try:
            fast_wait(lambda:age()>=360,8,'Six-second silent transport delay')
            assert value('network_ui')==0 and value('local_reconnects',2)==before
        finally:room.send_signal(signal.SIGCONT)
        fast_wait(lambda:age()<5 and value('stall_stage')==0,5,'Transport resumes without ESP reset')
        assert value('network_ui')==0 and value('local_reconnects',2)==before,dict(stage=value('stall_stage'),network=value('network_state'),reconnects=value('local_reconnects',2),before=before,age=age(),buffer=value('jitter_count',4),failure=value('stream_failure'))
        recovery_observations.append(dict(kind='transient-silent-link',network_reset=False))
        wait(lambda:value('jitter_count',4)>35000 and age()<5,20,'Reserve before dead-link test')
        room.send_signal(signal.SIGSTOP)
        try:
            fast_wait(lambda:value('network_state')==1 and value('network_reconnecting')==1,15,'Dead link resets after twelve-second PONG budget')
            state=dict(kind='silent-link',audio_age_frames=age(),buffer=value('jitter_count',4),
                       radio_fast_baud=value('radio_fast_baud'),pending_action=value('pending_action'),
                       reset_asserted=bool(api.command('READ_MEM IO 42 1')['values'][0]&8))
            # DDRD is I/O0x0a / data0x2a. PD3 output-low asserts reset.
            assert state['reset_asserted'] and state['radio_fast_baud']==0,state
            assert state['pending_action']==0,'Watchdog queued a duplicate reconnect after handing off UART'
            assert 750<=state['audio_age_frames']<=765,state
            assert value('network_background')==1
            # Rendering after a reset still shows presets, transport and the
            # retained now-playing station, rather than a recovery text page.
            fast_wait(lambda:read(symbols['vram']+3*32,1)==bytes([139]) and read(symbols['vram']+3*32+31,1)==bytes([140]),1,'Player side borders remain during reconnect')
            assert read(symbols['vram']+(control_row+2)*32+2,7)==bytes(4+ord(c)-32 for c in 'PRESETS')
            recovery_observations.append(state)
        finally:room.send_signal(signal.SIGCONT)
        wait(lambda:value('network_ui')==0 and value('primary_network_error')==0,120,'Reset restores saved TLS link')
        assert value('station_connecting')==1,'ResumeLast has no startup grace before CONNECTING arrives'
        # The private service delays its first CONNECTING response by1.2s.
        # A newly resumed source must not be subjected to the500ms live stall
        # rule or queue another hardware reset before receiving that reply.
        clock=value('client_frame_clock',2)
        fast_wait(lambda:((value('client_frame_clock',2)-clock)&65535)>=45,2,'Delayed ResumeLast startup allowance')
        assert value('network_ui')==0 and value('pending_action')==0,'Valid source startup caused another reconnect'
        wait(lambda:value('playback_started')==1,60,'Silent-link recovery resumes last station')

    if os.getenv('RADIO_TEST_SEARCH') and not live_config:
        wait(lambda:value('playback_started') and value('radio_button_count'),30,'Audio before live search')
        before=dict(received=value('audio_received_total',4),underruns=value('underruns',2),
                    reconnects=value('local_reconnects',2))
        click(15,footer_y());wait(lambda:value('modal_visible'),5,'Search editor while playing')
        assert value('streaming_requested') and value('playback_started'),'Opening search stopped the station'
        # Longer than the entire PCM reserve and periodic Info interval.
        time.sleep(8)
        assert value('playback_started') and value('audio_received_total',4)>before['received']+250000,'Editor starved audio or credit feedback'
        assert value('underruns',2)==before['underruns'],'Editor caused an underrun'
        button(8);wait(lambda:not value('modal_visible'),5,'Submit live search')
        wait(lambda:value('list_mode')==4 and not value('list_loading') and value('list_count')==1,30,'Search finishes during playback')
        from urllib.parse import urlsplit,parse_qs
        queries=[parse_qs(urlsplit(json.loads(line)).query) for line in (out/'search-requests.jsonl').read_text().splitlines()]
        assert any(q.get('name')==['chiptune'] for q in queries) and any(q.get('tag')==['chiptune'] for q in queries),queries
        print('Periodic Info updates preserve the editor query PASS',flush=True)
        cursor_to(25,12);time.sleep(.4)
        normal=lambda text:bytes(4+ord(c)-32 for c in text)
        assert read(symbols['vram']+11*32+21,4)==normal('NEXT'),'Set Preset also highlighted the navigation row'
        assert read(symbols['vram']+12*32+20,10)==bytes(t+64 for t in normal('SET PRESET')),'Set Preset was not highlighted'
        assert read(symbols['vram']+12*32+3,4)==normal('PLAY'),'Set Preset also highlighted Play'
        screenshot('search-playing.png')
        assert value('streaming_requested') and value('playback_started'),'Server search stopped audio'
        click(3,footer_y());wait(lambda:not value('browser_visible'),5,'Return to playing station')
        click(5,control_row+3);wait(lambda:value('radio_button_active')==0 and value('playback_started'),30,'Preset still works after search')
        assert value('local_reconnects',2)==before['reconnects'],'Search forced a reconnect'
        (out/'live-search.json').write_text(json.dumps(dict(passed=True,before=before,received=value('audio_received_total',4),
            underruns=value('underruns',2)),indent=2)+'\n')
        print('Live editor feedback, concurrent search, disjoint Y hover and post-search preset PASS',flush=True)

    button(8); wait(lambda:value('paused')==1,5,'Pause')
    button(8); wait(lambda:value('paused')==0,5,'Resume')
    button(1); wait(lambda:value('streaming_requested')==0,10,'Stop')
    if pointer_checks:
        click(15,footer_y()); wait(lambda:value('modal_visible')==1,5,'Search editor')
        screenshot('search.png')
        button(1); wait(lambda:value('modal_visible')==0,5,'Cancel search')
        if value('browser_visible'):button(1024)
    if not live_config:
        # Reach Search through the real controller UI; its default query is chiptune.
        for _ in range((4-value("list_mode"))%5): button(2)
        wait(lambda:value('list_mode')==4 and value('list_count')==1,30,'Station search')
        if not value('browser_visible'):click(4,footer_y())
        click(8,5)
        wait(lambda:value('playback_started')==1,60,'Search result audio')
        time.sleep(2)
        pcm = read(symbols['mix_buf'],128)
        assert max(pcm)>min(pcm), 'Search result is silent'
    if os.getenv('RADIO_TEST_NOTICES') and not live_config:
        def put_notice_value(name,n,width=1):
            api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,n.to_bytes(width,'little'))))
        # Inject the ISR's real sticky fault, not a UI variable. Its history
        # must survive the toast, and one old fault must not repeat forever.
        put_notice_value('radio_rx_faults',1)
        wait(lambda:'RX OVERFLOW' in display_row(status_y()),3,'RX overflow notice')
        screenshot('rx-overflow.png')
        wait(lambda:'RX OVERFLOW' not in display_row(status_y()),5,'RX overflow notice expires')
        assert value('radio_rx_faults')&1,'Notice erased diagnostic history'
        time.sleep(1.5)
        assert 'RX OVERFLOW' not in display_row(status_y()),'Sticky history restarted the notice'
        put_notice_value('radio_rx_faults',0)
        wait(lambda:not value('rx_overflow_shown'),3,'RX notice rearms after UART fault reset')
        # Hold delivery long enough to empty real decoded PCM. Resume Room as
        # soon as the mixer observes an underrun, before dead-link recovery.
        baseline_underruns=value('underruns',2)
        room=next(p for p in network.processes if str(network.work/'room') in p.args)
        room.send_signal(signal.SIGSTOP)
        try:
            wait(lambda:value('underruns',2)>baseline_underruns,6,'Real PCM underflow')
            wait(lambda:'AUDIO UNDERFLOW' in display_row(status_y()),2,'Audio underflow notice')
            screenshot('audio-underflow.png')
        finally:room.send_signal(signal.SIGCONT)
        wait(lambda:'AUDIO UNDERFLOW' not in display_row(status_y()),5,'Audio underflow notice expires')
        wait(lambda:value('playback_started')==1,120,'Playback resumes after diagnostic underflow')
        # Fatal status text remains primary even while a transient is pending.
        put_notice_value('primary_source_error',1)
        put_notice_value('audio_notice',2)
        put_notice_value('audio_notice_frame',value('client_frame_clock',2),2)
        time.sleep(.4)
        assert 'RX OVERFLOW' not in display_row(status_y()),'Notice hid the primary source error'
        assert value('audio_notice')==2,'Precedence test expired instead of preserving the pending notice'
        put_notice_value('primary_source_error',0)
        # A long modal edit must not revive an old notice after the low byte
        # of the frame counter wraps. Leave it 300 frames in the past.
        put_notice_value('audio_notice_frame',(value('client_frame_clock',2)-300)&65535,2)
        wait(lambda:not value('audio_notice'),3,'Old notice expires across low-byte frame wrap')
        (out/'notices.json').write_text(json.dumps(dict(passed=True,rx_fault_injected=True,
            real_pcm_underflow=True,sticky_history_preserved=True,expiry_seconds=3,
            primary_error_precedence=True),indent=2)+'\n')
    if not live_config:
        button(1);wait(lambda:value('streaming_requested')==0,10,'Stop before recovery tests')
        time.sleep(.5)
        def store(name, data):
            api.command(f'WRITE_MEM SRAM {symbols[name]&4095} '+' '.join(map(str,data)))
        def inject_frame(payload):
            # Stop before the consumer loads ring cursors. Pausing at an
            # arbitrary instruction can leave an old cursor in registers;
            # resuming then overwrites or skips the synthetic test frame.
            api.command('PAUSE')
            api.command(f'BREAK SET {symbols["pump_uart"]//2}')
            api.command('RESUME')
            wait(lambda:api.command('GET_STATE')['paused']==1,5,'Quiescent UART injection')
            api.command('BREAK CLEAR ALL')
            base=symbols['radio_rx_buf']&4095
            data=b'\xf1'+bytes([len(payload)])+payload
            api.command(f'WRITE_MEM SRAM {base} '+' '.join(map(str,data)))
            for name in ['radio_rx_read_head','radio_rx_read_tail']:
                store(name,base.to_bytes(2,'little'))
            store('radio_rx_tail',base.to_bytes(2,'little')*2)
            store('radio_rx_head',(base+len(data)).to_bytes(2,'little'))
            api.command('RESUME')
        def inject_status(text):
            inject_frame(b'S\x01'+text.encode())
        api.command('PAUSE')
        store('list_mode',[4]);store('list_count',[0])
        store('list_loading',[1]);store('list_failed',[0]);store('list_dirty',[1])
        api.command('RESUME')
        inject_status('STATION SEARCH SERVICE FAILED')
        wait(lambda:value('list_failed')==1 and value('list_loading')==0,5,'Search failure is distinct from an empty result')
        api.command('PAUSE')
        store('list_loading',[1]);store('list_failed',[0])
        api.command('RESUME')
        # An actual zero-result L/0 reply is successful completion, not failure.
        inject_frame(b'L\x00')
        wait(lambda:value('list_loading')==0,5,'Zero-result search completes without failure')
        assert value('list_failed')==0 and value('list_count')==0
        inject_status('HISTORY READ FAILED')
        wait(lambda:value('primary_source_error')==1,5,'Primary source error latched')
        inject_status('NO ACTIVE SOURCE');time.sleep(.3)
        assert status()=='HISTORY READ FAILED',status()
        assert value('streaming_requested')==0 and value('pending_action')==0
        # Exercise the real network-failure path with a completed failed
        # identify operation, including a stale queued ResumeLast action.
        api.command('PAUSE')
        store('primary_network_error',[0]);store('primary_source_error',[0])
        store('network_reconnecting',[0]);store('pending_action',[2])
        store('network_state',[5]);store('network_boot',[0]*19)
        api.command(f'WRITE_MEM SRAM {(symbols["network_boot"]+18)&4095} 4')
        api.command('RESUME')
        wait(lambda:value('primary_network_error')==1,5,'Room-login error latched')
        assert value('pending_action')==0,'Stale playback action survived failed login'
        assert status()=='ROOM LOGIN RESPONSE FAILED',status()
        api.command('PAUSE')
        store('network_state',[10]);store('bootstrap_owns_uart',[0])
        store('radio_workspace',[1]) # parser/logged_in begins the runtime workspace
        api.command('RESUME')
        inject_status('NO ACTIVE SOURCE');time.sleep(.3)
        assert status()=='ROOM LOGIN RESPONSE FAILED',status()
        print('Primary error preservation and stale-action cancellation PASS',flush=True)
        cursor_to(5,control_row+3)
        api.command('PAUSE')
        store('network_state',[2]);store('radio_fast_baud',[1])
        store('radio_boot_attempted',[1]);store('network_reconnecting',[1])
        store('network_boot',[0]*19) # completed successful baud restore
        api.command('RESUME')
        wait(lambda:value('network_state')==1,2,'Baud restore forces a fresh ESP reset')
        api.command('SET_INPUT 0 256 12')
        wait(lambda:value('queued_preset')==0,2,'Preset click queued while bootstrap owns UART')
        api.command('CLEAR_INPUT 0')
        wait(lambda:value('network_ui')==0 and value('primary_network_error')==0,120,'Fresh Room login clears primary error')
        wait(lambda:value('playback_started')==1 and value('radio_button_active')==0,30,'Reconnect honors queued preset and resumes audio')

    (out/'audio-scope.json').write_text(json.dumps(api.command('AUDIO_SCOPE SOURCE 512'),indent=2)+'\n')
    screenshot('stopped.png')
    api.command('PAUSE')
    guard = read(guard_start, guard_end-guard_start)
    intact = next((i for i,b in enumerate(guard) if b!=165),len(guard))
    assert intact >= 32, ('Stack guard exhausted',intact)
    assert hashlib.sha256(rom.read_bytes()).hexdigest()==rom_digest, 'ROM artifact changed while emulator was running'
    report = dict(passed=True,rom_sha256=rom_digest,
                  observations=observations,untouched_stack_bytes=intact,
                  sampled_stack_bound=4352-(guard_start+intact),
                  recovery_observations=recovery_observations,
                  hardware_tested=False,live_service=bool(live_config))
    (out/'result.json').write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps(report,indent=2),flush=True)
finally:
    if api:
        try:
            (out/'final-counters.json').write_text(json.dumps(dict(rx_faults=value('radio_rx_faults'),underruns=value('underruns',2),drops=value('packet_drops',2),bits=value('current_bits'),rate_high=value('current_rate_high')),indent=2)+'\n')
            (out/'esp-status.json').write_text(json.dumps(api.command('ESP_STATUS'),indent=2)+'\n')
            if not live_config: api.command('SERIAL_TRACE EXPORT RAW')
            (out/'last-status.txt').write_text(status())
        except Exception: pass
        if live_config:
            try:
                api.command('RESUME')
                button(1)
            except Exception: pass
        api.close()
    if httpd: httpd.shutdown()
    network.stop()
