#!/usr/bin/env python3
"""Built AVR cartridge + real Room/Identity/ROM/Radio (FFmpeg) services.

python3 tests/test_local_services.py EMULATOR EMULATOR_SOURCE UN_TOOL.UZE
Creates only private test accounts, certificates, SD files and loopback services.
Production ROM pacing is retained (10 ms/64 bytes); allow ~15 minutes for UNTool.
"""
import hashlib
import http.server
import json
import math
import os
from pathlib import Path
import shutil
import sqlite3
import struct
import subprocess
import sys
import threading
import time
import wave

root = Path(__file__).resolve().parents[1]
server = root.parents[1]
exe, emusrc, esprom = map(lambda x: Path(x).resolve(), sys.argv[1:4])
sys.path.insert(0, str(emusrc / 'tools'))
from cuzebox_api import CUzeBoxApi
from uzenet_local import LocalNetwork, run
import uzenet_local
from test_uzenet_room import port
sys.path.insert(0, str(root / 'tools'))
from prepare_updater_recovery import fixed_uze

out = server / 'build/uzespy-services' / time.strftime('%Y%m%d-%H%M%S')
out.mkdir(parents=True)
print('Evidence:', out, flush=True)
network = LocalNetwork(server, out/'services', 1, 9600)
api = None
httpd = None
observations = []
# Mirror Room syslog into the PRIVATE test log so protocol rejections are
# attributable without access to the machine's system journal.
real_run = uzenet_local.run
def logged_run(*arguments):
    for argument in arguments:
        path = Path(str(argument))
        if path.name == 'room-server-local.c' and path.is_file():
            source = path.read_text()
            marker = '#include <syslog.h>'
            if marker in source:
                source = source.replace(marker, marker + '\n#include <stdarg.h>\nstatic void test_syslog(int priority,const char *fmt,...){ (void)priority;va_list ap;va_start(ap,fmt);vfprintf(stderr,fmt,ap);fputc(10,stderr);va_end(ap);}\n#define syslog test_syslog\n')
                source=source.replace('c->last_activity_us = now_us();\n\t\t\tif(!tcp_stash_feed', 'c->last_activity_us = now_us(); syslog(LOG_INFO,\"RECEIVE %d bytes first=%02x\",r,buf[0]);\n\t\t\tif(!tcp_stash_feed')
                source=source.replace('if(!tcp_stash_feed(c, client_index, buf, r))\n\t\t\t\tbreak;', 'if(!tcp_stash_feed(c, client_index, buf, r)){ syslog(LOG_ERR,"bad input frame bytes=%d",r); break; }')
                source=source.replace('if(e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE)\n\t\t\t\t\tbreak;', 'if(e != SSL_ERROR_WANT_READ && e != SSL_ERROR_WANT_WRITE){ syslog(LOG_ERR,"TLS receive error=%d reason=%lu",e,ERR_get_error()); break; }')
                source=source.replace('now_us() - c->last_activity_us > 30000000ULL)\n\t\t\tbreak;', 'now_us() - c->last_activity_us > 30000000ULL){ syslog(LOG_ERR,"idle timeout now=%llu last=%llu",(unsigned long long)now_us(),(unsigned long long)c->last_activity_us); break; }')
                path.write_text(source)
    real_run(*arguments)
uzenet_local.run = logged_run
symbols = {}
for line in subprocess.check_output(['avr-nm', str(root/'default/UzeSpy.elf')],text=True).splitlines():
    fields=line.split()
    if len(fields)==3: symbols[fields[2]]=int(fields[0],16)&4095

def value(name, n=1):
    return int.from_bytes(bytes(api.command(f'READ_MEM SRAM {symbols[name]} {n}')['values']),'little')

def spi_text(address):
    return bytes(api.command(f'READ_MEM SPIRAM {address} 64')['values']).split(b'\0')[0].decode('ascii','replace')

def wait_until(check, timeout, label):
    deadline=time.monotonic()+timeout
    while time.monotonic()<deadline:
        if check(): return
        time.sleep(.25)
    raise AssertionError(label)

def button(mask):
    api.command(f'SET_INPUT 0 {mask} 12')
    time.sleep(.5)

def tab(n):
    api.command(f'WRITE_MEM SRAM {symbols["g_tab"]} {n}')
    time.sleep(.3)

def screenshot(name):
    if os.getenv('UZESPY_SKIP_RADIO'): return
    capture=api.command('SCREENSHOT_CAPTURE'); data=bytearray()
    while len(data)<capture['size']:
        data.extend(api.command(f'SCREENSHOT_READ {len(data)} 4096')['values'])
    (out/name).write_bytes(data); api.command('SCREENSHOT_CLEAR')

try:
    network.start()
    work=network.work
    with sqlite3.connect(work/'accounts.db') as db:
        for permission in ('radio.use','updater.use'):
            db.execute('INSERT INTO user_permissions(user_id,permission,granted_at) VALUES(1001,?,?)',(permission,int(time.time())))
    # The Identity daemon queries permissions during the forthcoming login.
    romdir=out/'roms'; romdir.mkdir()
    official=fixed_uze((root/'default/UzeSpy.uze').read_bytes())
    esp=esprom.read_bytes()
    assert len(esp)==8514048 and esp[:6]==b'UZEBOX'
    # Exercise two full windows plus a partial final window and the large-file
    # journal cleanup quickly. This private truncated fixture is never booted
    # and is not a substitute for the complete UNTool transfer regression.
    short_large=bool(os.getenv('UZESPY_SHORT_LARGE'))
    if short_large:
        fixture=bytearray(esp[:2*65536+512])
        struct.pack_into('<I',fixture,0x195,len(fixture)-61952)
        esp=bytes(fixture)
    small=bool(os.getenv('UZESPY_SMALL_ONLY'))
    test_target='UZESPY.UZE' if small else 'UN_TOOL.UZE'
    test_image=official if small else esp
    with sqlite3.connect(work/'accounts.db') as db:
        for index,(rid,filename,title,data) in enumerate((
            ('UNTOOL00','UN_TOOL.UZE','UNTool',esp),
            ('UZESPY00','UZESPY.UZE','UzeSpy',official))):
            (romdir/filename).write_bytes(data)
            db.execute('INSERT INTO official_roms(room_rom_id,build,title,version,description,file_name,stored_name,file_size,sha256,published,created_at,updated_at) VALUES(?,?,?,?,?,?,?,?,?,1,?,?)',
                       (rid,2,title,'test','',filename,filename,len(data),hashlib.sha256(data).hexdigest(),int(time.time()),int(time.time())))
    run('make','-C',server/'uzenet-roms')
    network.launch([server/'uzenet-roms/uzenet-roms-server'], name='roms',env=dict(os.environ,
        UZENET_ROOM_SOCKET=str(Path(network.runtime.name)/'room.sock'),
        UZENET_DB_PATH=str(work/'accounts.db'),UZENET_ROM_DIR=str(romdir),
        UZENET_ROMS_STATUS_PATH=str(out/'roms-status.json'),UZENET_ROMS_CHUNK_DELAY_NS='10000000'))

    # Full FFmpeg path, deterministic local WAV station. Allow private sources
    # only in this isolated radio executable; never change production policy.
    media=out/'media';media.mkdir()
    with wave.open(str(media/'tone.wav'),'wb') as wav:
        wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(15720)
        second=bytes(128+int(70*math.sin(2*math.pi*440*i/15720)) for i in range(15720))
        wav.writeframes(second*600)
    class Handler(http.server.SimpleHTTPRequestHandler):
        def __init__(self,*a,**kw): super().__init__(*a,directory=str(media),**kw)
        def log_message(self,*args): pass
        def handle(self):
            try: super().handle()
            except (BrokenPipeError,ConnectionResetError): pass
    httpd=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
    threading.Thread(target=httpd.serve_forever,daemon=True).start()
    radio=server/'uzenet-radio'; defs=[]
    for macro,folder in [('FAVORITES_ROOT','favorites'),('BUTTONS_ROOT','buttons'),('STATE_ROOT','state'),
                         ('PREFERENCES_ROOT','preferences'),('LEGACY_SETTINGS_ROOT','legacy-settings'),('TRACKS_ROOT','tracks')]:
        (out/folder).mkdir();defs.append(f'-D{macro}="{out/folder}"')
    name=b'Local tone';url=f'http://127.0.0.1:{httpd.server_port}/tone.wav'.encode()
    (out/'favorites/01001.dat').write_bytes(b'UZRF1\x01'+bytes([len(name)])+len(url).to_bytes(2,'big')+name+url)
    sources=['uzenet-radio-'+n+'.c' for n in ('server','protocol','clock','search','defaults','favorites','buttons','playlist','playlist-fetch','state','manifest','settings','tracks','metadata','dsp','health','url-policy')]
    pkg=subprocess.check_output(['pkg-config','--cflags','--libs','libavformat','libavcodec','libswresample','libavutil','libcurl'],text=True).split()
    run('cc','-std=c11','-O2','-pthread','-DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1',*defs,
        f'-DROOM_SOCKET_PATH="{Path(network.runtime.name)/"room.sock"}"',
        f'-DRADIO_STATUS_PATH="{out/"radio-status.json"}"',
        f'-DRADIO_CONTROL_PATH="{Path(network.runtime.name)/"radio-control.sock"}"',
        *[radio/s for s in sources],server/'uzenet-common/uzenet-preferences.c',*pkg,'-o',out/'radio')
    network.launch([out/'radio'],name='radio')

    config=network.identities[0]['config'];card=config.parent
    (card/'UZESPY.UZE').write_bytes(official[:-1]+b'\x00' if small else official)
    (card/'UZRECOVR.UZE').write_bytes(official)
    (card/'UZUPD.JRN').write_bytes(bytes(512))
    (card/'UN_TOOL.UZE').write_bytes(bytes(len(esp)))
    # Run this cartridge from a separate directory: self-update operates on the
    # same SD file, but never changes our checked-in build.
    api_port=port()
    emulator_process=network.launch([exe,'--headless','--paused','--config',config,'--api-port',str(api_port),card/'UZESPY.UZE'],cwd=card,name='emulator')
    api=CUzeBoxApi(port=api_port);api.wait_ready(20)
    # Select before boot: changing timing presets resets the virtual card.
    if not os.getenv('UZESPY_HANDOFF_ONLY'): api.command('SD_PRESET FAST')
    api.command('AUDIO_SCOPE ENABLE');api.command('RESUME')
    wait_until(lambda:value('uzenet_step')==6 and not value('uzenet_error'),120,'network login')
    wait_until(lambda:value('favorite_count')==1,30,'v5 favorites list')
    api.command('PAUSE')
    stack_start=symbols['__bss_end']
    stack_end=min(4096,api.command('READ_REGS')['sp']-32)
    for start in range(stack_start,stack_end,128):
        api.command(f'WRITE_MEM SRAM {start} '+' '.join(['165']*min(128,stack_end-start)))
    api.command('RESUME')
    if not os.getenv('UZESPY_SKIP_RADIO'):
        api.command('SERIAL_TRACE CLEAR');api.command('SERIAL_TRACE ON')
        tab(2);button(8) # Start: play favorite
        wait_until(lambda:value('playback_started')==1,45,'non-silent radio playback')
        for i in range(30):
            ram=bytearray(4096)
            for start in (min(symbols['mix_buf'],symbols['vsync_counter']),symbols['uzenet_error']):
                data=bytes(api.command(f'READ_MEM SRAM {start} 256')['values']);ram[start:start+len(data)]=data
            def snap(name,n=1): return int.from_bytes(ram[symbols[name]:symbols[name]+n],'little')
            sample=ram[symbols['mix_buf']:symbols['mix_buf']+128]
            observations.append(dict(playing=snap('streaming_requested'),buffer=snap('jitter_count',2),
                                     underruns=snap('underruns',2),drops=snap('packet_drops',2),
                                     vsync=snap('vsync_counter',2),wall=time.monotonic(),
                                     net_step=snap('uzenet_step'),net_error=snap('uzenet_error'),
                                     head=snap('jitter_head',2),tail=snap('jitter_tail',2),
                                     pcm_min=min(sample),pcm_max=max(sample)))
            if i in (4, 12):
                api.command('SERIAL_TRACE EXPORT RAW')
                shutil.copy2(card/'serial-trace-raw.txt',out/f'serial-{i}.txt')
                api.command('SERIAL_TRACE CLEAR');api.command('SERIAL_TRACE ON')
            time.sleep(1)
        assert all(o['playing'] and o['pcm_max']>o['pcm_min'] for o in observations)
        assert observations[-1]['drops']==0,observations[-1]
        screenshot('radio.png')
        (out/'audio.json').write_text(json.dumps(api.command('AUDIO_SCOPE SOURCE 512'),indent=2))
        # Joypad A pauses/resumes, B stops (see UzeSpy controls).
        button(256); wait_until(lambda:value("paused")==1,5,"pause")
        time.sleep(1)
        button(256); wait_until(lambda:value("paused")==0,5,"resume")
    tab(4)
    wait_until(lambda:value('ru_count')==2,30,'V2 official catalog')
    screenshot('catalog.png')
    # Find UNTool in the actual received catalog, not an assumed ordering.
    entries=api.command('READ_MEM SPIRAM 18432 128')['values']
    index=next(i for i in range(2) if bytes(entries[i*64+22:i*64+35]).split(b'\0')[0]==test_target.encode())
    api.command(f'WRITE_MEM SRAM {symbols["ru_selected"]} {index}')
    button(8)
    wait_until(lambda:value('ru_mode')!=0,10,'updater Start accepted: '+spi_text(0x5800))
    if not small:
        wait_until(lambda:value('ru_received',4)>65536 or value('ru_mode')==0,120,'large transfer beyond 64 KiB')
        assert value('ru_received',4)>65536,spi_text(0x5800)
    if os.getenv('UZESPY_HANDOFF_ONLY'):
        print('PASS: radio playback, pause/resume, Stop acknowledgement and first 64 KiB SD commit',flush=True)
        raise SystemExit(0)
    deadline=time.monotonic()+2400;last=-1
    while time.monotonic()<deadline:
        received=value('ru_received',4);mode=value('ru_mode')
        percent=100*received//len(test_image)
        if percent//10!=last:
            last=percent//10;print(f'{test_target} {percent}% received, mode {mode}',flush=True)
        if mode==0:
            status=spi_text(0x5800)
            assert received==len(test_image) and 'UPDATED' in status,status
            break
        time.sleep(1)
    else: raise AssertionError('large update timeout')
    screenshot('updated.png')
    api.command('PAUSE')
    status=api.command('ESP_STATUS')
    assert status['uart_overrun']==0 and status['uart_rx_error_flags']==0,status
    unused=0
    for start in range(stack_start,stack_end,128):
        values=api.command(f'READ_MEM SRAM {start} {min(128,stack_end-start)}')['values']
        for v in values:
            if v!=165: break
            unused+=1
        if v!=165: break
    assert unused>=32,('stack margin',unused)
    (out/'final-status.json').write_text(json.dumps(dict(esp=status,sd=api.command('SD_STATUS'),
        updater=spi_text(0x5800),received=value('ru_received',4),written=value('ru_written',4),
        mode=value('ru_mode'),radio=spi_text(65536+0x8c00)),indent=2))
    # Graceful shutdown flushes the virtual FAT's stdio channel. SIGTERM would
    # leave the last journal-sector write buffered in this desktop build.
    api.command('QUIT');api.close();api=None
    assert emulator_process.wait(timeout=15)==0
    assert (card/test_target).read_bytes()==test_image,'on-card full-file mismatch'
    assert (card/'UZUPD.JRN').read_bytes()==bytes(512),'journal not cleared'
    assert (card/'UZRECOVR.UZE').read_bytes()==official,'recovery ROM mismatch'
    result=dict(stack_margin_at_least=unused,target=test_target,passed=True,rom_sha256=hashlib.sha256(official).hexdigest(),
                payload_size=len(esp),payload_sha256=hashlib.sha256(esp).hexdigest(),
                short_large_fixture=short_large,radio_seconds=0 if os.getenv('UZESPY_SKIP_RADIO') else 30)
    (out/'result.json').write_text(json.dumps(result,indent=2));print(result,flush=True)
finally:
    (out/'radio-observations.json').write_text(json.dumps(observations,indent=2))
    if api:
        try:
            (out/'final-status.json').write_text(json.dumps(dict(esp=api.command('ESP_STATUS'),sd=api.command('SD_STATUS'),updater=spi_text(0x5800),received=value('ru_received',4),written=value('ru_written',4),mode=value('ru_mode'),radio=spi_text(65536+0x8c00)),indent=2))
            api.command('SERIAL_TRACE EXPORT RAW')
        finally: api.close()
    network.stop()
    if httpd:httpd.shutdown();httpd.server_close()
