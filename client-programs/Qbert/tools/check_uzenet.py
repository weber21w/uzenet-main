#!/usr/bin/env python3
"""Two real AVR ROM instances, latest local Room/Identity, TLS and UART v4.
Creates temporary local identities only; never contacts production services.
"""
import argparse, json, os, struct, subprocess, sys, tempfile, time
from pathlib import Path
from PIL import Image
ROOT=Path(__file__).resolve().parents[1]
parser=argparse.ArgumentParser(description=__doc__)
parser.add_argument('--rom',type=Path,default=ROOT/'default/Qbert.uze')
parser.add_argument('--elf',type=Path,default=ROOT/'default/Qbert.elf')
parser.add_argument('--native',action='store_true')
args=parser.parse_args()
EMU=Path(os.environ.get('CUZEBOX_ROOT',str(ROOT/'build/emulator-current')))
SOURCE=Path(os.environ.get('UZENET_ROOT',str(ROOT/'build/uzenet-current')))
sys.path.insert(0,str(EMU/'tools'))
from cuzebox_api import CUzeboxEXApi
from uzenet_local import LocalNetwork
from test_uzenet_room import port
work=ROOT/'verification'/(('native-network-' if args.native else 'network-')+str(time.time_ns()))
network=LocalNetwork(SOURCE,work,players=2,baud=9600)
apis=[]
symbols={}
for line in subprocess.check_output(['avr-nm','-S','--radix=d',str(args.elf.resolve())],text=True).splitlines():
    parts=line.split()
    if len(parts)==4: symbols[parts[3]]=(int(parts[0])&0xffff,int(parts[1]))
net_address, net_size=symbols['qbert_net']
with tempfile.TemporaryDirectory() as folder:
    binary=Path(folder)/'rom.bin'
    subprocess.check_call(['avr-objcopy','-O','binary','-R','.eeprom',str(args.elf.resolve()),str(binary)])
    offset=symbols['qbert_hash_layout'][0]
    hash_layout=struct.unpack_from('<10H',binary.read_bytes(),offset)
def current_hash(api):
    size,a,an,b,bn=hash_layout[:5]
    data=[]
    for off in range(0,size,256):
        count=min(256,size-off)
        chunk=api.command(f'READ_MEM SRAM {symbols["qbert"][0]+off} {count}')['values']
        assert len(chunk)==count
        data.extend(chunk)
    assert len(data)==size
    digest=2166136261
    for i,byte in enumerate(data):
        if not (a<=i<a+an or b<=i<b+bn):digest=((digest^byte)*16777619)&0xffffffff
    return digest.to_bytes(4,'little').hex()
def state(api,full=False):
    r=api.command(f'READ_MEM SRAM {net_address} {net_size}')
    v=bytes(r['values'])
    ticks=int.from_bytes(v[76:80],'little')
    result=dict(applied=v[72],entry=v[34],since=int.from_bytes(v[32:34],'little'),phase=v[42],mask=v[70],error=v[75],ticks=ticks,
        hash=current_hash(api) if full else v[80:84].hex(),hash_tick=ticks if full else ticks&~63)
    if full:
        # AVR struct members have byte alignment; transition_value directly
        # precedes the frame counter identified by the linked probe.
        at=symbols['qbert'][0]+hash_layout[9]-2
        result['transition']=int.from_bytes(bytes(api.command(f'READ_MEM SRAM {at} 2')['values']),'little',signed=True)
    return result
def screenshot(api,name,visible=True):
    r=api.command('SCREENSHOT '+str(work/name))
    if not r.get('ok'): raise AssertionError(r)
    if visible:
        with Image.open(work/name) as frame:
            assert max(hi for lo,hi in frame.convert('RGB').getextrema())>32,('Blank video',name)
def scanline_timing(api):
    rows=[]
    for start in range(40,241,50):
        rows.extend(api.command(f'SCANLINE_PROFILE ROWS {start} {min(50,241-start)}')['rows'])
    bad=[r for r in rows if not r['valid'] or r['line_cycles']!=1820]
    assert not bad,bad
    return dict(rows_checked=len(rows),minimum_cycles=min(r['line_cycles'] for r in rows),
        maximum_cycles=max(r['line_cycles'] for r in rows))
def pause_same_tick():
    # First stop both peers at a stable poll boundary, including peers already
    # waiting for input. Waiting for another grant before pausing could leave
    # one blocked by the peer that has just paused. Then advance only the
    # lower peer, one completed grant at a time, and compare canonical SRAM.
    address=symbols['QbertNetAdvance'][0]//2
    applied=symbols['QbertNetTickApplied'][0]//2
    for api in apis:
        api.command(f'BREAK SET {address}')
        api.command('RESUME')
    deadline=time.monotonic()+20
    while not all(a.get_state()['paused'] for a in apis):
        if time.monotonic()>deadline:raise AssertionError('Network boundary timeout')
        time.sleep(.01)
    for attempt in range(400):
        states=[state(api) for api in apis]
        ticks=[s['ticks'] for s in states]
        if ticks[0]==ticks[1]:
            for api in apis:api.command('BREAK CLEAR ALL')
            return [state(api,full=True) for api in apis]
        i=0 if ticks[0]<ticks[1] else 1
        # Step past this marker with its breakpoint disabled, then stop at
        # the very next grant; a whole video field could skip multiple ticks.
        apis[i].command('BREAK CLEAR ALL')
        apis[i].command('STEP_INTO')
        apis[i].command(f'BREAK SET {applied}')
        apis[i].command('RESUME')
        deadline=time.monotonic()+10
        while not apis[i].get_state()['paused']:
            if time.monotonic()>deadline:raise AssertionError('Grant alignment timeout')
            time.sleep(.01)
    raise AssertionError(('Could not align grants',states))

report={}
started=time.monotonic()
try:
    network.start()
    for i,identity in enumerate(network.identities):
        folder=work/f'player-{i+1}'
        config=identity['config']
        config.write_text(config.read_text().replace('ResidentBootloader=1','ResidentBootloader=0').replace('EspAtTranslinkEnabled="1"','EspAtTranslinkEnabled="0"') +
            f'EspAtUzenetLinkEnabled="1"\nEspAtUzenetLinkKind="1"\nEspAtUzenetLinkHost="localhost"\nEspAtUzenetLinkPort="{network.room_port}"\nEspAtUzenetLinkAuth="3"\nEspAtUzenetLinkPki="{i}"\nEspAtUzenetLinkCa="{i}"\n')
        api_port=port()
        network.launch([EMU/'cuzebox','--headless','--paused','--data-dir',folder/'runtime','--config',config,
            '--api-port',str(api_port),args.rom.resolve()],cwd=folder,
            env=dict(os.environ,SDL_VIDEODRIVER='dummy',SDL_AUDIODRIVER='dummy',CUZEBOX_UZENET_TRACE='1'),name=f'emulator-{i+1}')
        api=CUzeboxEXApi(port=api_port,timeout=30);apis.append(api);api.wait_ready(20)
        api.command('LOGIC_TRACE ENABLE');api.command('LOGIC_TRACE MASK DEFAULT')
        api.command('SERIAL_TRACE ON')
        api.command('STACK_PROBE ON')
        api.command('SCANLINE_PROFILE ENABLE')
        api.command('DIAGNOSTICS ENABLE')
        api.command('DIAGNOSTICS MASK 5')
        if os.environ.get('QBERT_DIAG_ARM'):
            api.command('DIAGNOSTICS TRIGGERS 5')
            api.command('DIAGNOSTICS ARM '+str(folder/'diagnostics'))
        api.command(f'BREAK SET {symbols["QbertFramePresented"][0]//2}')
        api.command('SCREENSHOT_SETTINGS PRESET WIDTH256')
        api.command('SCREENSHOT_SETTINGS SET Y_SCALE 2')
        api.command('SCREENSHOT_SETTINGS SET X_WIDTH 576')
        api.command('RESUME')
    deadline=time.monotonic()+45
    while not all(a.get_state()['paused'] for a in apis):
        if time.monotonic()>deadline:raise AssertionError('Menu presentation timeout')
        time.sleep(.02)
    for api in apis:
        api.command('BREAK CLEAR ALL')
        # Asset upload fills the bounded trace at boot. Retain the network
        # entry handshake as well as the later gameplay records.
        api.command('SERIAL_TRACE CLEAR')
        api.command('SERIAL_TRACE ON')
        api.command('SET_INPUT 0 32 300')
        api.command('RESUME')
    time.sleep(1)
    for api in apis: api.command('CLEAR_INPUT 0')
    time.sleep(1)
    for api in apis: api.command('SET_INPUT 0 8 300')
    time.sleep(1)
    for api in apis: api.command('CLEAR_INPUT 0')
    deadline=time.monotonic()+150
    last=None;trace_online=False;strict_sync=False;pixel_armed=False
    while time.monotonic()<deadline:
        if os.environ.get('QBERT_DIAG_ARM') and any(a.get_state()['paused'] for a in apis):
            raise AssertionError('Diagnostic capture paused an emulator')
        states=[state(api) for api in apis]
        if os.environ.get('QBERT_STRICT_SYNC') and not strict_sync and min(s['ticks'] for s in states)>=20:
            for i,api in enumerate(apis):
                api.command('DIAGNOSTICS DISARM')
                api.command('DIAGNOSTICS TRIGGERS 21')
                api.command('DIAGNOSTICS ARM '+str(work/f'player-{i+1}'/'strict-sync'))
            strict_sync=True
        if not pixel_armed and min(s['ticks'] for s in states)>=20:
            for api in apis:api.command(f'WRITE_MEM SRAM {symbols["qbert_scanout_late"][0]} 0');api.command(f'WRITE_MEM SRAM {symbols["qbert_spi_window_overrun"][0]} 0')
            pixel_armed=True
        key=tuple((s['entry'],s['mask'],s['error'],s['ticks']//64) for s in states)
        if key!=last:
            print('Progress:',states,flush=True);last=key
            errors=[a.command(f'READ_MEM SRAM {symbols["qbert_cp_error"][0]} 1')['values'][0] for a in apis]
            assert not any(errors),('Coprocessor error',errors,states)
        if not trace_online and all(s['mask'] for s in states):
            for api in apis:api.command('SERIAL_TRACE CLEAR');api.command('SERIAL_TRACE ON')
            trace_online=True
        if any(s['phase']==6 for s in states):
            raise AssertionError(('Session failed',states))
        if min(s['ticks'] for s in states)>=410: break
        time.sleep(.03)
    else: raise AssertionError(('No running game',states))
    # Sample continuously running frames, before debugger grant alignment.
    report['active_scanline_timing']=[scanline_timing(a) for a in apis]
    # Compare the actual SPI front bank with a complete ESP read on each
    # console. This also covers the menu-to-online coprocessor re-entry:
    # zero rows must contain zero bytes, not hidden leftovers from the menu.
    report['front_bank_verification']=[]
    verified=symbols['QbertFrameVerified'][0]//2
    for i,api in enumerate(apis):
        api.command(f'WRITE_MEM SRAM {symbols["qbert_verify_request"][0]} 1')
        api.command(f'BREAK SET {verified}')
        deadline=time.monotonic()+45
        while not api.get_state()['paused']:
            if time.monotonic()>deadline:raise AssertionError(('Online pixel comparison timeout',i))
            time.sleep(.01)
        assert api.command('READ_REGS')['pc']==verified,('Unexpected online verification stop',i)
        error=api.command(f'READ_MEM SRAM {symbols["qbert_verify_error"][0]} 1')['values'][0]
        count=int.from_bytes(bytes(api.command(f'READ_MEM SRAM {symbols["qbert_verify_bytes"][0]} 2')['values']),'little')
        assert error==0 and count==8192,('Online framebuffer differs from ESP',i,error,count)
        report['front_bank_verification'].append(dict(error=error,bytes_compared=count))
        api.command('BREAK CLEAR ALL');api.command('RESUME')
    initial=pause_same_tick()
    assert initial[0]['hash']==initial[1]['hash'],initial
    assert sorted(s['mask'] for s in initial)==[1,2],initial
    report['initial']=initial
    for api in apis: api.command('RESUME')
    # Drive each console's local pad independently, then release.
    for api in apis:
        mask=state(api)['mask']
        api.command(f'SET_INPUT 0 {128 if mask==1 else 32} 300')
    target=min(s['ticks'] for s in initial)+45
    deadline=time.monotonic()+60
    while min(state(a)['ticks'] for a in apis)<target:
        if time.monotonic()>deadline:raise AssertionError('Movement timeout')
        if any(state(a)['phase']==6 for a in apis):raise AssertionError(('Movement failed',[state(a) for a in apis]))
        time.sleep(.03)
    for api in apis:api.command('CLEAR_INPUT 0')
    # A team wipe can cover the whole picture at this arbitrary grant. Let
    # both real games finish that animation before the stable screenshots.
    # Hash agreement is checked on every boundary, including during wipes.
    for attempt in range(4):
        final=pause_same_tick()
        assert final[0]['hash']==final[1]['hash'],final
        if all(s['transition']>=128 for s in final):break
        for api in apis:api.command('RESUME')
        goal=max(s['ticks'] for s in final)+40
        deadline=time.monotonic()+60
        while min(state(a)['ticks'] for a in apis)<goal:
            if time.monotonic()>deadline:raise AssertionError('Transition completion timeout')
            if any(state(a)['phase']==6 for a in apis):raise AssertionError('Transition session failed')
            time.sleep(.03)
    else:raise AssertionError(('No completed transition',final))
    assert final[0]['hash']==final[1]['hash'],final
    assert final[0]['hash']!=initial[0]['hash'],final
    report['after_independent_input']=final
    # Pause one console: its partner must stop consuming grants once buffered
    # delayed input is exhausted. Resuming must restore agreement, not guess.
    apis[0].command('RESUME')
    time.sleep(2)
    stalled=state(apis[0]);time.sleep(1)
    assert state(apis[0])['ticks']==stalled['ticks'],('Peer pause did not stall',stalled,state(apis[0]))
    report['stalled_ticks']=stalled['ticks']
    # Keep video running while no new input grant exists. This gives the
    # actual scanout a stable whole bitmap, without writing game memory.
    screenshot(apis[0],f'online-player-{state(apis[0])["mask"]}.png')
    report['scanline_timing']=[scanline_timing(apis[0])]
    apis[0].command('PAUSE')
    apis[1].command('RESUME')
    time.sleep(2)
    second_stall=state(apis[1]);time.sleep(1)
    assert state(apis[1])['ticks']==second_stall['ticks']
    report['second_stalled_ticks']=second_stall['ticks']
    screenshot(apis[1],f'online-player-{state(apis[1])["mask"]}.png')
    report['scanline_timing'].append(scanline_timing(apis[1]))
    apis[0].command('RESUME')
    goal=max(s['ticks'] for s in final)+80
    deadline=time.monotonic()+70
    while min(state(a)['ticks'] for a in apis)<goal:
        if os.environ.get('QBERT_DIAG_ARM') and any(a.get_state()['paused'] for a in apis):
            raise AssertionError('Diagnostic capture paused recovery')
        if time.monotonic()>deadline:raise AssertionError(('Resume timeout',[state(a) for a in apis]))
        if any(state(a)['phase']==6 for a in apis):raise AssertionError(('Resume failed',[state(a) for a in apis]))
        time.sleep(.03)
    recovered=pause_same_tick()
    assert recovered[0]['hash']==recovered[1]['hash'],recovered
    report['after_peer_pause']=recovered
    report['stack']=[a.command('STACK_PROBE STATUS') for a in apis]
    cp_ready,cp_size=symbols['qbert_cp_ready']
    cp_error,cp_error_size=symbols['qbert_cp_error']
    report['coprocessor']=[dict(ready=a.command(f'READ_MEM SRAM {cp_ready} 1')['values'][0],
        error=a.command(f'READ_MEM SRAM {cp_error} 1')['values'][0]) for a in apis]
    assert all(c['ready']==(1 if args.native else 2) and c['error']==0 for c in report['coprocessor']),report['coprocessor']
    report['spi_window_overrun']=[a.command(f'READ_MEM SRAM {symbols["qbert_spi_window_overrun"][0]} 1')['values'][0] for a in apis]
    assert not any(report['spi_window_overrun']),report['spi_window_overrun']
    report['scanout_deadline_missed']=[a.command(f'READ_MEM SRAM {symbols["qbert_scanout_late"][0]} 1')['values'][0] for a in apis]
    assert not any(report['scanout_deadline_missed']),report['scanout_deadline_missed']
    report['rows_read_last']=[a.command(f'READ_MEM SRAM {symbols["qbert_cp_rows_last"][0]} 1')['values'][0] for a in apis]
    report['diagnostics']=[a.command('DIAGNOSTICS STATUS') for a in apis]
    report['diagnostics_events']=[[a.command(f'DIAGNOSTICS READ {i}')
        for i in range(d['first_event'],d['events'])] for a,d in zip(apis,report['diagnostics'])]
    report['serial_status']=[a.command('SERIAL_STATUS') for a in apis]
    assert all(d['events']==0 for d in report['diagnostics']),report['diagnostics']
    report['package']=json.loads((ROOT/('verification/native-package.json' if args.native else 'verification/package.json')).read_text())
    report['emulator']=str(EMU/'cuzebox')
    report['elapsed_seconds']=round(time.monotonic()-started,3)
    report.update(result='PASS',rom=str(args.rom.resolve()),renderer='AVR tile/sprite band compositor' if args.native else 'ESP graphics coprocessor',uzenet_head=subprocess.check_output(['git','-C',str(SOURCE),'rev-parse','HEAD'],text=True).strip(),
        transport='UART v4 / real Room and Identity / mutual TLS / authenticated game route',screenshots=['online-player-1.png','online-player-2.png'])
    (work/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    (ROOT/('verification/latest-native-network.txt' if args.native else 'verification/latest-network.txt')).write_text(str(work)+'\n')
    print('PASS',work,flush=True)
except Exception as e:
    report.update(result='FAIL',error=repr(e))
    if apis:
        report['diagnostics']=[a.command('DIAGNOSTICS STATUS') for a in apis]
        report['diagnostics_events']=[[a.command(f'DIAGNOSTICS READ {i}')
            for i in range(d['first_event'],d['events'])] for a,d in zip(apis,report['diagnostics'])]
        report['states']=[state(a) for a in apis]
        report['coprocessor']=[{name:a.command(f'READ_MEM SRAM {symbols[name][0]} 1')['values'][0]
            for name in ('qbert_cp_ready','qbert_cp_error')} for a in apis]
        report['serial']=[a.command('SERIAL_STATUS') for a in apis]
        report['esp']=[a.command('ESP_STATUS') for a in apis]
        report['logic']=[a.command('LOGIC_TRACE READ 0 8192') for a in apis]
        report['trace']=[a.command('SERIAL_TRACE READ 0 8192') for a in apis]
        report['stack']=[a.command('STACK_PROBE STATUS') for a in apis]
        report['registers']=[a.command('READ_REGS') for a in apis]
        report['scanline_failure']=[a.command('SCANLINE_PROFILE ROWS 40 64') for a in apis]
        report['video_failure']=[{name:a.command(f'READ_MEM SRAM {symbols[name][0]} {min(symbols[name][1],256)}')['values']
            for name in ('g_video_enable','g_scanline','g_fb_front_idx','g_jitter_base','g_pal_hi','qbert')} for a in apis]
        report['front_bank_failure']=[a.command('READ_MEM SPIRAM '+str(
            a.command(f'READ_MEM SRAM {symbols["g_fb_front_idx"][0]} 1')['values'][0]*8192)+' 256') for a in apis]
        report['net_bytes']=[a.command(f'READ_MEM SRAM {net_address} {net_size}') for a in apis]
        for i,a in enumerate(apis):screenshot(a,f'failure-{i+1}.png',visible=False)
    (work/'results.json').write_text(json.dumps(report,indent=2)+'\n')
    print('FAIL',work,repr(e),flush=True)
    raise
finally:
    for api in apis:api.close()
    network.stop()
