"""Audit the ESP-managed simulation pacing milestone; never flash/deploy."""
import hashlib, json, re
from datetime import datetime, timezone
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads((root/p).read_text())
package=read('build/package-report.json');baseline=read('build/pace-baseline-package.json')
for name,digest in package['source_sha256'].items():
    assert sha(root/name)==digest,'Stale firmware source: '+name
assert sha(root/'build/dist/uzebox-pa7/esp-at-un.bin')==package['app_sha256']
for key in ('sdkconfig_sha256','partition_table_sha256','command_families','compiler_optimization','flash_settings','app_slot_bytes'):
    assert package[key]==baseline[key],'Unexpected configuration change: '+key
assert package['command_families']['CONFIG_AT_SMARTCONFIG_COMMAND_SUPPORT']=='y'
assert package['uart_protocol_version']==3 and package['udp_profiles']==[4,5]
assert package['simulation_pacing_implemented'] and package['pacing_extra_uart_bytes']==0
assert package['active_worker_ms']==1 and package['pa7_flow_version']==2
assert package['pa7_baud_limits']==baseline['pa7_baud_limits']
logs={
    'host':('pace-host.log','avr_game_probe.elf'),
    'sanitizers':('pace-sanitize.log','PASS: stalled AVR, networking alive, resume'),
    'target_compile':('pace-compile.log','PASS: ESP8266 compile checks'),
    'firmware':('pace-firmware.log','Firmware linked and application-only bundle verified'),
    'final_relink':('pace-relink.log','PASS: packaged'),
    'relay':('pace-relay-e2e.log','PASS: authenticated TLS tickets'),
    'direct':('pace-direct-e2e.log','PASS: authenticated simultaneous punching'),
    'pacing':('pace-e2e.log','PASS: live Room pacing relay/direct'),
    'room':('pace-room.log','PASS: passive !M masks'),
    'room_build':('pace-room-build.log','uzenet-room-server'),
}
for name,(file,marker) in logs.items():
    log=(root/'build'/file).read_text()
    assert marker in log and not any(s in log for s in ('Traceback','ERROR: AddressSanitizer','runtime error:','AssertionError')),name
host=(root/'build/pace-host.log').read_text()
assert '1608 entry/escaped pause boundaries across 24 baud cases' in host
simulations=re.findall(r'PASS: (.+), (\d+) ms, completed (\d+)/(\d+), waits (\d+)/(\d+), max lead (\d+), history bound (\d+)',host)
assert len(simulations)==4
relay=read('build/relay-e2e.json');direct=read('build/direct-e2e.json');pacing=read('build/pacing-e2e.json')
assert len(relay['scenarios'])==6 and len(direct['scenarios'])==8 and len(pacing['scenarios'])==2
assert all(min(s['frames'])>=600 for s in pacing['scenarios'])
rom=root.parent.parent/'uzebox-master/demos/SFA2/default/SFA2.uze'
assert sha(rom)=='c2a881d645abcb132c6afad099ff14b9e3adf28c8f9344c1abb93d87806e249f'
avr=read('build/game-client-size.json')
assert package['app_bytes']<=package['app_slot_bytes']
report=dict(timestamp=datetime.now(timezone.utc).isoformat(),status='passed',
    milestone='ESP-managed simulation pacing',uart_version=3,udp_profiles=[4,5],flow_version=2,
    extra_uart_bytes=0,run_flag=128,actual_mask=15,read_opcode=21,
    no_new_avr_setting=True,no_extra_worker_wakeups=True,
    policy=dict(probe_interval_ms=100,filtered_lead_frames=2,minimum_samples=4,
        correction_cooldown_ms=250,hard_lead_frames=24,input_lead_frames=8,
        stale_progress_ms=1000,missing_partner_timeout_ms=10000,
        period='learned from local acknowledged simulation progress; initial 17 ms'),
    logs={name:dict(path='build/'+file,sha256=sha(root/'build'/file)) for name,(file,_) in logs.items()},
    simulations=[dict(name=s[0],duration_ms=int(s[1]),completed=list(map(int,s[2:4])),
        nonadvance_refreshes=list(map(int,s[4:6])),max_lead=int(s[6]),hard_limit=int(s[7])) for s in simulations],
    simulation_scope='Production pacing and UDP client, modeled delays/loss/independent clocks; not hardware',
    pacing_e2e=pacing,relay_e2e=relay,direct_e2e=direct,
    target_compile=read('build/target-check/result.json'),avr_helper_probe=avr,
    avr_probe_delta_flash_bytes=avr['flash_bytes']-648,
    avr_probe_delta_scope='Expanded optional helper probe includes READ and response validation/RUN check',
    full_build=dict(app_bytes=package['app_bytes'],image_delta_bytes=package['app_bytes']-baseline['app_bytes'],
        slot_remaining_bytes=package['slot_remaining_bytes'],extension_static_bytes=package['extension_static_bytes'],
        static_delta_bytes=package['extension_static_bytes']-baseline['extension_static_bytes'],
        app_sha256=package['app_sha256'],stock_commands_config_partitions_unchanged=True),
    room_build=dict(path='../uzenet-room/uzenet-room-server',
        sha256=sha(root.parent/'uzenet-room/uzenet-room-server'),source_sha256=sha(root/'server/un_room.inc')),
    peak_stack_heap='Not measured on hardware; worker stack remains 2048 bytes',
    game_rom_unchanged=True,game_client_integrated=False,hardware_tested=False,flashed=False,deployed=False)
manifest={}
for directory in ('firmware','include','src','client','tests','tools','server'):
    for p in (root/directory).rglob('*'):
        if p.is_file() and '__pycache__' not in p.parts:manifest[p.relative_to(root).as_posix()]=sha(p)
for name in ('README.md','DESIGN.md','PROTOCOL.md','HARDWARE_TEST.md'):manifest[name]=sha(root/name)
(root/'build/source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(root/'build/validation-report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report['full_build'],indent=2))
