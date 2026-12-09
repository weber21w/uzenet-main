"""Record the unified UART milestone after the required checks have passed."""
import hashlib,json
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def sha(p):return hashlib.sha256(p.read_bytes()).hexdigest()
def read(p):return json.loads((root/p).read_text())
package=read('build/package-report.json');baseline=read('build/compact-baseline-package.json')
assert package.get('pa7_flow_version',1)==1, 'Historical fixed-batch audit; use record_baud_validation.py for the current firmware'
for name,digest in package['source_sha256'].items():
    assert sha(root/name)==digest,'Stale firmware: '+name
assert sha(root/'build/dist/uzebox-pa7/esp-at-un.bin')==package['app_sha256']
assert package['partition_table_sha256']==baseline['partition_table_sha256']
assert package['command_families']==baseline['command_families']
assert package['command_families']['CONFIG_AT_SMARTCONFIG_COMMAND_SUPPORT']=='y'
assert package['compiler_optimization']=='-Os'
def config(path):
    return dict(line.split('=',1) for line in path.read_text().splitlines() if line.startswith('CONFIG_') and '=' in line)
old=config(root/'build/compact-baseline-sdkconfig');new=config(root/'upstream/esp-at/sdkconfig')
changed=[name for name in old.keys()|new.keys() if old.get(name)!=new.get(name)]
assert all('OPTIMIZATION_LEVEL_' in name for name in changed), 'Unexpected configuration changes: '+str(changed)
logs={
 'host':('compact-host.log','avr_game_probe.elf'),
 'sanitizers':('compact-sanitize.log','PASS: four-peer authenticated paths'),
 'target_compile':('compact-compile.log','PASS: ESP8266 compile checks'),
 'firmware':('compact-firmware.log','Firmware linked and application-only bundle verified'),
 'relay':('compact-relay-e2e.log','PASS: authenticated TLS tickets'),
 'direct':('compact-direct-e2e.log','PASS: authenticated simultaneous punching'),
 'room':('compact-room.log','PASS: passive !M masks'),
}
for name,(file,marker) in logs.items():
    value=(root/'build'/file).read_text()
    assert marker in value and 'Traceback' not in value and 'ERROR: AddressSanitizer' not in value and 'runtime error:' not in value,name
relay=read('build/relay-e2e.json');direct=read('build/direct-e2e.json')
assert len(relay['scenarios'])==6 and len(direct['scenarios'])==8
assert package['app_bytes']<=package['app_slot_bytes']
rom=root.parent.parent/'uzebox-master/demos/SFA2/default/SFA2.uze'
assert sha(rom)=='c2a881d645abcb132c6afad099ff14b9e3adf28c8f9344c1abb93d87806e249f'
report=dict(date='2026-10-19',status='passed',milestone='Unified compact UART game interface',
    uart_version=2,removed_uart_opcodes=[16,18,19],game_interface='TICK plus optional credit push, identical frame payload',
    sfa2_uart_request_payload_bytes=5,sfa2_uart_reply_payload_bytes=6,
    sfa2_unescaped_request_reply_bytes=[9,10],pa7_max_tail_bytes=17,
    logs={name:'build/'+file for name,(file,_) in logs.items()},
    host_scope='Production portable client/bridge with modeled UART/RTOS; ASan/UBSan on compact/push/direct/redundant paths',
    target_compile=read('build/target-check/result.json'),relay_e2e=relay,direct_e2e=direct,
    avr_helper_probe=read('build/game-client-size.json'),
    full_build=dict(app_bytes=package['app_bytes'],image_delta_with_size_optimization=package['app_bytes']-baseline['app_bytes'],
        compiler_optimization=package['compiler_optimization'],slot_remaining_bytes=package['slot_remaining_bytes'],
        extension_static_bytes=package['extension_static_bytes'],
        added_extension_static_bytes=package['extension_static_bytes']-baseline['extension_static_bytes'],
        app_sha256=package['app_sha256'],stock_command_families_unchanged=True,smartconfig_retained=True,
        partition_geometry_unchanged=True,source_fingerprints_verified=True),
    peak_stack='Not measured on hardware; existing 2048-byte worker stack retained',
    game_rom_unchanged=True,hardware_tested=False,flashed=False,deployed=False)
manifest={}
for directory in ('firmware','include','src','client','tests','tools','server'):
    for p in (root/directory).rglob('*'):
        if p.is_file() and '__pycache__' not in p.parts:manifest[p.relative_to(root).as_posix()]=sha(p)
for name in ('README.md','DESIGN.md','PROTOCOL.md','HARDWARE_TEST.md'):manifest[name]=sha(root/name)
(root/'build/source-manifest.json').write_text(json.dumps(manifest,indent=2)+'\n')
(root/'build/validation-report.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps(report['full_build'],indent=2))
