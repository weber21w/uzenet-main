"""Audit the linked v4 milestone against the prior packaged image."""
from pathlib import Path
import hashlib,json
root=Path(__file__).resolve().parents[1];out=root/'build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
current=read(out/'package-report.json');base=read(out/'minimal-baseline-package.json')
checks=read(out/'minimal-checks.json');client=read(out/'minimal-client-size.json')
target=read(out/'target-check/result.json');sockets=read(out/'endpoint-e2e.json')
for name,check in checks.items():
    assert check['status']=='passed',name
    assert sha(root/check['log'])==check['sha256'],name
for report in (current,client):
    for name,digest in report['source_sha256'].items():assert sha(root/name)==digest,name
for field in ('command_families','partition_table_sha256','partitions','flash_settings','sdkconfig_sha256','esp_at_commit','sdk_commit'):
    assert current[field]==base[field],field
for name in ('un_client','un_direct','un_relay','un_pace','un_oob'):
    path='src/'+name+'.c';assert current['source_sha256'][path]==base['source_sha256'][path],path
assert target['status']==sockets['status']=='passed'
assert current['uart_protocol_version']==4 and current['esp_prediction_implemented']
assert not current['at_un_command_implemented'] and not current['game_rollback_implemented']
assert sha(out/'dist/uzebox-pa7/esp-at-un.bin')==current['app_sha256']
rom=root.parent.parent/'uzebox-master/demos/SFA2/default/SFA2.uze'
assert sha(rom)=='c2a881d645abcb132c6afad099ff14b9e3adf28c8f9344c1abb93d87806e249f'
report=dict(status='passed',uart_version=4,checks=checks,
    flash_bytes=client['flash_bytes'],static_sram_bytes=client['static_sram_bytes'],
    avr_flash_saved=1570-client['flash_bytes'],avr_static_sram_saved=128-client['static_sram_bytes'],
    avr_transport_state_bytes=client['transport_state_bytes'],
    esp_application_bytes=current['app_bytes'],esp_flash_delta=current['app_bytes']-base['app_bytes'],
    esp_slot_remaining_bytes=current['slot_remaining_bytes'],
    esp_extension_static_bytes=current['extension_static_bytes'],
    esp_static_delta=current['extension_static_bytes']-base['extension_static_bytes'],
    esp_endpoint_state_bytes=current['extension_static_symbols']['un_endpoint'],
    stock_at_config_and_partitions_unchanged=True,udp_backend_unchanged=True,
    firmware_sha256=current['app_sha256'],game_rom_sha256=sha(rom),game_rom_unchanged=True,
    esp_prediction=True,game_snapshots_or_rollback_integrated=False,
    physical_hardware_tested=False,flashed=False,deployed=False,
    exclusions=['AVR UART register initialization','SFA2 ISR integration and deadlines',
                'real game snapshot/replay validation','peak stack/heap','Internet NAT/Wi-Fi measurement'])
(out/'minimal-validation.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ('checks','exclusions')},indent=2))
