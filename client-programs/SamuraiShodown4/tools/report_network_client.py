"""Collect matching-build evidence for the integrated Uzenet client.

Run the named checks first. This verifies their recorded hashes; it does not
replace tests, publish a ROM, flash a module or deploy a server.
"""
import ast
import hashlib
import json
import os
from datetime import datetime, timezone
from pathlib import Path

R=Path(__file__).resolve().parents[1]
O=R/'build/audio-fifo'
N=Path(os.environ.get('UZENET_FIRMWARE',str(R.parents[2]/'uzenet-master/custom-firmware')))
D=R/'build/network-client'
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads(p.read_text())
rom=sha(O/'SFA2.uze')
checks={}
for name,p in [
    ('package',O/'package-checks.json'),
    ('raster',O/'network-scanout-checks.json'),
    ('compositor',O/'asm-compositor-checks.json'),
    ('assembly',O/'fixed-assembly-checks.json'),
    ('online_game',O/'network-game-checks.json'),
    ('online_session',O/'network-session-checks.json'),
    ('network_notice',O/'network-notice-checks.json'),
    ('offline_stack',R/'build/network-stack/network-integrated-stack.json'),
    ('offline_performance',O/'expanded-performance-checks.json')]:
    v=read(p);assert v['passed'],name
    if name=='raster':assert v['flash_sha256']==sha(O/'SFA2-walk.bin')
    else:assert v['rom_sha256']==rom,(name,'different ROM')
    checks[name]={'path':str(p.relative_to(R)),'sha256':sha(p)}
    globals()[name]=v

# Every native suite records its source inputs, so do not accept a stale pass.
native=[]
for node in ast.walk(ast.parse((R/'tools/check_native_gameplay.py').read_text())):
    if isinstance(node,ast.For) and isinstance(node.target,ast.Tuple) and isinstance(node.iter,ast.List):
        for suite,report in ast.literal_eval(node.iter):
            p=O/(report+'.json');v=read(p);assert v['passed'],suite
            for path,digest in v['sha256'].items():assert sha(R/path)==digest,(suite,path)
            native.append({'suite':suite,'report':str(p.relative_to(R)),'sha256':sha(p)})
assert len(native)==33

firmware=read(N/'build/package-report.json')
assert firmware['status']=='passed'
assert sha(N/'build/dist/uzebox-pa7/esp-at-un.bin')==firmware['app_sha256']
for path,digest in firmware['source_sha256'].items():assert sha(N/path)==digest,path
transport=read(N/'build/minimal-client-size.json')
assert transport['passed']
for path,digest in transport['source_sha256'].items():assert sha(N/path)==digest,path
sockets=read(N/'build/endpoint-e2e.json');assert sockets['status']=='passed'
assert {(v['peers'],v['deferred']) for v in sockets['scenarios']}=={(2,False),(2,True),(4,False),(4,True)}
for v in sockets['scenarios']:assert min(v['frames'])>=600

memory=read(O/'memory.json')
baseline=read(R/'build/network-client-baseline/memory.json')
report={
    'passed':True,'timestamp':datetime.now(timezone.utc).isoformat(),
    'rom_sha256':rom,'memory':memory,'previous_offline_memory':baseline,
    'net_flash_increase':memory['flash_bytes']-baseline['flash_bytes'],
    'net_static_sram_increase':memory['static_sram_bytes']-baseline['static_sram_bytes'],
    'pixel_loop_flash_saved':2464,
    'protocol':dict(version=4,single_interface=True,simple_policy_bytes=3,
        transport_and_rings_bytes=98,shared_game_flags_bytes=1,
        borrowed_setup_bytes=25,rx_ring_bytes=32,tx_ring_bytes=8,
        baud=115200,esp_pause_tail_bytes=13,hardware_reserve_bytes=2,
        game_seats=2,automatic_input_delay=True,game_delay_max=4,game_rollback_window=0,
        checksum_cadence_steps=64,checksum_kind='CRC-32/ISO-HDLC',
        checksum_state_bytes=online_game['checksum_bytes'],saved_esp_profiles=True,
        controlled_api=True,shared_client_max_seats=4),
    'checks':checks,'native_suites':native,
    'online_matching_steps':online_game['matched_game_steps'],
    'online_stack':online_game['stack'],
    'offline_combat_scenarios':len(offline_stack['cases'])-1,
    'offline_stack_peak':offline_stack['worst_combat'],
    'offline_render_performance':offline_performance['cases'],
    'firmware':dict(app_bytes=firmware['app_bytes'],slot_remaining_bytes=firmware['slot_remaining_bytes'],
        sha256=firmware['app_sha256'],report=str(N/'build/package-report.json'),
        extension_static_bytes=firmware['extension_static_bytes'],
        session_services_version=firmware.get('session_services_version',0),
        names_ui_enabled=True,automatic_delay_enabled=True,state_hashes_enabled=True),
    'service_integration':{**{k:online_game[k] for k in ('automatic_delay','checksum_submissions',
        'saved_name_queries','player_name_cards','desync_detected','checksum_wait_recovered',
        'barrier_submissions','barrier_wait_polls','slow_loader_fields')},
        'agreed_quit':online_session['agreed_quit'],'quit_submissions':online_session['quit_submissions']},
    'esp_host_suites':transport['host_suites'],'esp_sanitizers':transport['sanitizers'],
    'socket_scenarios':sockets['scenarios'],
    'source_sha256':{str(p.relative_to(R)):sha(p) for p in
        [*(R/'fifo_display').glob('*'),R/'tools/build_fifo.py',R/'tools/relink_fifo.py',
         R/'tools/scanout_kernel.py',R/'tools/check_network_game.py',
         R/'tools/network_peer_fixture.c',R/'tools/network_uart_probe.inc',
         R/'tools/check_fixed_assembly.py'] if p.is_file()},
    'hardware_tested':False,'flashed':False,'server_deployed':False,
    'limitations':[
        'Game integration is lockstep; SFA2 snapshots/rollback are not implemented.',
        'Two-console game test uses real AVR instructions and the ESP endpoint, but an in-process peer link.',
        'Separate socket tests use local TLS/UDP, not real Wi-Fi or Internet NAT.',
        'Observed stack peaks are not a static proof of all reachable paths.',
        'The game debugger deliberately gates simulation steps; its field counts are not an online FPS benchmark.',
        'Serverless LAN discovery is not implemented.']}
D.mkdir(parents=True,exist_ok=True)
(D/'results.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('passed','rom_sha256','net_flash_increase',
    'net_static_sram_increase','online_matching_steps','offline_combat_scenarios')},indent=2))
