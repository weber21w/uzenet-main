"""Private FFmpeg station fixture, adapted from UzeSpy integration testing."""
import os, math, re, wave, http.server, threading, subprocess, json
from pathlib import Path

def start_radio(network, out, server, run):
    # Match the physical board's two 64K banks. Mode 3 selects 128 KiB.
    cfg=network.identities[0]['config']
    text=cfg.read_text()
    import re
    text=re.sub(r'^SpiRamPagesMode=.*$', 'SpiRamPagesMode=3', text, flags=re.M)
    if not re.search(r'^SpiRamPagesMode=',text,re.M):text+='\nSpiRamPagesMode=3\n'
    cfg.write_text(text)
    # Full FFmpeg path, deterministic local WAV station. Allow private sources
    # only in this isolated radio executable; never change production policy.
    media=out/'media';media.mkdir()
    with wave.open(str(media/'tone.wav'),'wb') as wav:
        wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(31469)
        second=bytes(128+int(70*math.sin(2*math.pi*440*i/31469)) for i in range(31469))
        wav.writeframes(second*600)
    if os.getenv('RADIO_TEST_GUI'):
        for index,frequency in ((2,880),(5,1320)):
            with wave.open(str(media/f'tone{index}.wav'),'wb') as wav:
                wav.setnchannels(1);wav.setsampwidth(1);wav.setframerate(31469)
                second=bytes(128+int(70*math.sin(2*math.pi*frequency*i/31469)) for i in range(31469))
                wav.writeframes(second*600)
    class Handler(http.server.SimpleHTTPRequestHandler):
        def do_GET(self):
            if self.path.startswith('/json/stations/search'):
                with (out/'search-requests.jsonl').open('a') as log:log.write(json.dumps(self.path)+'\n')
                data = json.dumps([dict(name='Local tone',url_resolved=f'http://127.0.0.1:{self.server.server_port}/tone.wav',
                                        codec='PCM',bitrate=126,lastcheckok=1,tags='chiptune')]).encode()
                self.send_response(200); self.send_header('Content-Type','application/json')
                self.send_header('Content-Length',str(len(data))); self.end_headers()
                self.wfile.write(data)
            else: super().do_GET()
        def __init__(self,*a,**kw): super().__init__(*a,directory=str(media),**kw)
        def log_message(self,*args): pass
        def handle(self):
            try: super().handle()
            except (BrokenPipeError,ConnectionResetError): pass
    httpd=http.server.ThreadingHTTPServer(('127.0.0.1',0),Handler)
    threading.Thread(target=httpd.serve_forever,daemon=True).start()
    radio=server/'uzenet-radio'; defs=[]
    for macro,folder in [('RADIO_FW_DEBUG_DIRECTORY','firmware-debug'),('FAVORITES_ROOT','favorites'),('BUTTONS_ROOT','buttons'),('STATE_ROOT','state'),
                         ('PREFERENCES_ROOT','preferences'),('LEGACY_SETTINGS_ROOT','legacy-settings'),('TRACKS_ROOT','tracks')]:
        (out/folder).mkdir();defs.append(f'-D{macro}="{out/folder}"')
    name=b'Local tone';url=f'http://127.0.0.1:{httpd.server_port}/tone.wav'.encode()
    (out/'favorites/01001.dat').write_bytes(b'UZRF1\x01'+bytes([len(name)])+len(url).to_bytes(2,'big')+name+url)
    if os.getenv('RADIO_TEST_GUI'):
        # Sparse, private presets exercise wrap and skipping empty slots.
        data=bytearray(b'UZRB1\x06')
        for index in range(6):
            ident=f'fixture-{index}'.encode() if index in (0,2,5) else b''
            label=(b'Local tone' if index==0 else b'Second private station' if index==2 else b'Last private station' if index==5 else b'')
            endpoint=(url if index==0 else url.replace(b'tone.wav',f'tone{index}.wav'.encode())) if ident else b''
            data+=bytes([len(ident),len(label)])+len(endpoint).to_bytes(2,'big')+ident+label+endpoint
        (out/'buttons/01001.dat').write_bytes(data)
        import sys
        sys.path.insert(0,str(server/'uzenet-common'))
        from uzenet_preferences import PreferenceStore
        PreferenceStore(out/'preferences').set(1001,'account.timezone','US/Central')
    sources=['uzenet-radio-'+n+'.c' for n in ('server','protocol','clock','wallclock','search','defaults','favorites','buttons','playlist','playlist-fetch','state','manifest','settings','tracks','metadata','dsp','health','url-policy')]
    # Replace only the directory endpoint in this private test executable.
    # Production parsing, search results, playback and FFmpeg remain real.
    source = (radio/sources[0]).read_text()
    if os.getenv('RADIO_TEST_PACING_TRACE'):
        entry = '        note_audio_sent(w->uid, w->generation);'
        assert source.count(entry)==2
        source=source.replace(entry,entry+'''
        static double trace_time;
        static unsigned trace_samples,trace_packets;
        trace_samples+=(unsigned)n; ++trace_packets;
        if(now-trace_time>=1.0){
            pthread_mutex_lock(&g_session_lock);
            radio_session_t *trace_s=find_session_locked(w->uid,0);
            if(trace_s)fprintf(stderr,"PACE %.6f %u %u %u %u %u %u %d %.8f %zu %u\\n",
                now,trace_samples,trace_packets,trace_s->audio_sent_total,
                trace_s->audio_received_total,trace_s->client_buffer_samples,
                trace_s->high_depth_link,catchup,duration,packet_len,quality_bits);
            pthread_mutex_unlock(&g_session_lock);
            trace_time=now;trace_samples=trace_packets=0;
        }
''',1)
    if os.getenv('RADIO_TEST_FIXED_HIGH4') or os.getenv('RADIO_TEST_FIXED_HIGH8') or os.getenv('RADIO_TEST_FIXED_BITS'):
        # Private capacity test: disable adaptive fallback so sustained four-bit
        # high-rate decoding must stand on its own through the real UART path.
        # start_session's settings call; build 50's server passes !keep_quality.
        entry = re.search(r'\n    apply_settings_locked\(s, &settings, (?:1|!keep_quality)\);',source)
        assert entry and source.count(entry.group(0))==1
        entry = entry.group(0)
        source = source.replace(entry,entry+'\n'
            f'    if(uid==1001){{s->quality_auto=0;s->quality_bits={int(os.getenv("RADIO_TEST_FIXED_BITS", "8" if os.getenv("RADIO_TEST_FIXED_HIGH8") else "4"))};'
            's->sample_rate_policy=UZENET_RADIO_RATE_HIGH;s->sample_rate_high=1;}')
    old = 'size_t api_host_count = radio_browser_hosts(api_hosts, RADIO_BROWSER_MAX_HOSTS);'
    assert old in source
    source = source.replace(old,f'snprintf(api_hosts[0], RADIO_BROWSER_HOST_MAX, "127.0.0.1:{httpd.server_port}"); size_t api_host_count = 1;')
    source = source.replace('"https://%s" RADIO_BROWSER_PATH','"http://%s" RADIO_BROWSER_PATH')
    source = source.replace('CURLOPT_PROTOCOLS_STR, "https"','CURLOPT_PROTOCOLS_STR, "http"')
    source = source.replace('CURLOPT_REDIR_PROTOCOLS_STR, "https"','CURLOPT_REDIR_PROTOCOLS_STR, "http"')
    source = source.replace('(long)CURLPROTO_HTTPS','(long)CURLPROTO_HTTP')
    if os.getenv('RADIO_TEST_STALLS'):
        # Only the private test executable can hold source audio while the
        # real main thread still answers Ping and accepts Restart.
        entry = '    for(;;){\n        unsigned frame_samples = DEFAULT_FRAME_SAMPLES;'
        assert entry in source
        gate = json.dumps(str(out/'pause-audio'))
        source = source.replace(entry,
            f'    while(access({gate},F_OK)==0){{\n'
            '        if(!session_snapshot(w->uid,w->generation,NULL,NULL))return -1;\n'
            '        sleep_ms(10);\n    }\n'+entry,1)
        # Delay even CONNECTING after ResumeLast. The recovered client must
        # allow source startup from command submission, not await that status
        # before deciding whether the new stream gets its startup grace.
        resume = 'if(strcmp(cmd, "ResumeLast") == 0){ resume_last(uid); return; }'
        assert resume in source
        source = source.replace(resume,
            'if(strcmp(cmd, "ResumeLast") == 0){ sleep_ms(1200); resume_last(uid); return; }')
    test_server = out/'radio-server-local.c'
    test_server.write_text(source)
    pkg=subprocess.check_output(['pkg-config','--cflags','--libs','libavformat','libavcodec','libswresample','libavutil','libcurl','icu-i18n'],text=True).split()
    run('cc','-std=c11','-O2','-pthread','-DUZENET_RADIO_URL_POLICY_ALLOW_PRIVATE=1',*defs,
        f'-DROOM_SOCKET_PATH="{Path(network.runtime.name)/"room.sock"}"',
        f'-DRADIO_STATUS_PATH="{out/"radio-status.json"}"',
        f'-DRADIO_CONTROL_PATH="{Path(network.runtime.name)/"radio-control.sock"}"',
        '-I'+str(radio),test_server,*[radio/s for s in sources[1:]],server/'uzenet-common/uzenet-preferences.c',server/'uzenet-audit/native.c',*pkg,'-lm','-o',out/'radio')
    network.launch([out/'radio'],name='radio')

    return httpd
