"""Audit the bounded reliable OOB milestone. Never flash or deploy."""
import hashlib,json
from datetime import datetime,timezone
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads((root/p).read_text())
package=read('build/package-report.json');baseline=read('build/oob-baseline-package.json')
for name,digest in package['source_sha256'].items():assert sha(root/name)==digest,'Stale firmware source: '+name
assert sha(root/'build/dist/uzebox-pa7/esp-at-un.bin')==package['app_sha256']
for key in ('sdkconfig_sha256','partition_table_sha256','command_families','compiler_optimization','flash_settings','app_slot_bytes','pa7_baud_limits'):
    assert package[key]==baseline[key],'Unexpected configuration change: '+key
assert package['command_families']['CONFIG_AT_SMARTCONFIG_COMMAND_SUPPORT']=='y'
assert package['uart_protocol_version']==3 and package['udp_profiles']==[6,7]
assert package['reliable_oob_implemented'] and package['oob_pending_flag']==64
assert package['oob_extra_gameplay_uart_bytes']==0 and package['active_worker_ms']==1
assert package['oob_message_max_bytes']==128 and package['app_bytes']<=package['app_slot_bytes']
logs={
    'host':('oob-host.log','avr_oob_probe.elf'),
    'sanitizers':('oob-sanitize.log','PASS: any-source READ stays pinned'),
    'target_compile':('oob-compile.log','PASS: ESP8266 compile checks'),
    'firmware':('oob-firmware.log','Firmware linked and application-only bundle verified'),
    'relay':('oob-relay-e2e.log','PASS: authenticated TLS tickets'),
    'direct':('oob-direct-e2e.log','PASS: authenticated simultaneous punching'),
    'pacing':('oob-pacing-e2e.log','PASS: live Room pacing relay/direct'),
    'oob':('oob-e2e.log','PASS: live OOB direct/relay/fallback'),
    'room':('oob-room.log','PASS: passive !M masks'),
    'room_build':('oob-room-build.log','uzenet-room-server'),
}
for name,(file,marker) in logs.items():
    log=(root/'build'/file).read_text()
    assert marker in log and not any(s in log for s in ('Traceback','ERROR: AddressSanitizer','runtime error:','AssertionError')),name
host=(root/'build/oob-host.log').read_text()
assert '1608 entry/escaped pause boundaries across 24 baud cases' in host
assert 'paused OOB queue without unsolicited UART delivery' in host
assert 'any-source READ stays pinned until ACK' in host
oob=read('build/oob-e2e.json');relay=read('build/relay-e2e.json');direct=read('build/direct-e2e.json');pacing=read('build/pacing-e2e.json')
assert len(oob['scenarios'])==3 and len(relay['scenarios'])==6 and len(direct['scenarios'])==8 and len(pacing['scenarios'])==2
assert all(min(s['frames'])>=250 and s['busy_replies'] and s['dropped'] for s in oob['scenarios'])
rom=root.parent.parent/'uzebox-master/demos/SFA2/default/SFA2.uze'
assert sha(rom)=='c2a881d645abcb132c6afad099ff14b9e3adf28c8f9344c1abb93d87806e249f'
avr=read('build/oob-client-size.json')
report=dict(timestamp=datetime.now(timezone.utc).isoformat(),status='passed',
    milestone='Reliable polled OOB messages with pending frame bit',uart_version=3,udp_profiles=[6,7],flow_version=2,
    limits=dict(message_bytes=128,uart_write_bytes=18,uart_read_bytes=14,network_fragment_bytes=24,
        tx_message_slots=1,rx_slots_per_remote=1,network_interval_ms=20,retry_max_ms=2000),
    pending_flag=64,extra_gameplay_uart_bytes=0,no_unsolicited_oob=True,no_new_worker_timer=True,
    reliable_direct_and_relay=True,private_and_four_player_broadcast=True,unread_backpressure=True,
    read_retains_until_ack=True,any_source_selection_pinned=True,separate_oob_replay_and_hmac_domains=True,
    logs={name:dict(path='build/'+file,sha256=sha(root/'build'/file)) for name,(file,_) in logs.items()},
    oob_e2e=oob,relay_e2e=relay,direct_e2e=direct,pacing_e2e=pacing,
    target_compile=read('build/target-check/result.json'),avr_helper_probe=avr,
    full_build=dict(app_bytes=package['app_bytes'],image_delta_bytes=package['app_bytes']-baseline['app_bytes'],
        slot_remaining_bytes=package['slot_remaining_bytes'],extension_static_bytes=package['extension_static_bytes'],
        static_delta_bytes=package['extension_static_bytes']-baseline['extension_static_bytes'],
        app_sha256=package['app_sha256'],stock_commands_config_partitions_unchanged=True),
    room_build=dict(path='../uzenet-room/uzenet-room-server',sha256=sha(root.parent/'uzenet-room/uzenet-room-server'),
        source_sha256=sha(root/'server/un_room.inc')),
    scope='Portable production code with modeled loss and real loopback TLS/UDP; no ESP hardware or Internet NAT measurements',
    peak_stack_heap='Not measured on hardware; existing worker stack remains 2048 bytes',
    sfa2_rom_unchanged=True,game_chat_ui_integrated=False,serverless_lan_setup=False,
    hardware_tested=False,flashed=False,deployed=False)
manifest={}
for directory in ('firmware','include','src','client','tests','tools','server'):
    for p in (root/directory).rglob('*'):
        if p.is_file() and '__pycache__' not in p.parts:manifest[p.relative_to(root).as_posix()]=sha(p)
for name in ('README.md','DESIGN.md','PROTOCOL.md','HARDWARE_TEST.md'):manifest[name]=sha(root/name)
(root/'build/source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(root/'build/validation-report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report['full_build'],indent=2))
print('PASS: reliable OOB milestone source/image/configuration/test audit; no flash or deployment')
