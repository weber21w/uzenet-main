#!/usr/bin/env python3
from pathlib import Path
import json,re
ROOT=Path(__file__).resolve().parent.parent
c=json.loads((ROOT/'provisioning_contract.json').read_text())
assert c['contract_id']=='UZENET-PROVISIONING-V2'
assert c['esp_at_version']=='2.3.0.0'
assert c['firmware_dependency_magic']=='UZFW2'
assert c['firmware_flavor']=='uzenet' and c['uart_game_protocol']==4
assert c['firmware_marker']=='UZNETFW4' and c['firmware_marker_offset']==104
assert c['firmware_dependency_header_bytes']==512 and c['firmware_slot_bytes']==4*1024*1024
assert c['firmware_dependency_bytes']==512+4*1024*1024
assert c['uze_dependency_offset']==61952 and c['active_uze_bytes']==4256768
assert c['update_stage_offset']==4256768 and c['update_journal_offset']==8513536
assert c['fixed_uze_bytes']==8514048
assert c['minimum_flash_bytes']==1048576 and c['default_image_minimum_flash_bytes']==2097152
assert c['one_m_image_marker']=='UZFW1M01' and c['one_m_image_marker_offset']==208
assert c['one_m_image_dependency_offset']==512+2*1024*1024 and c['one_m_image_bytes']==1024*1024
h=(ROOT/'uzenet_enroll.h').read_text(); enroll=(ROOT/'uzenet_enroll.c').read_text(); assoc=(ROOT/'uzenet_assoc.c').read_text(); ca=(ROOT/'uzenet_ca.c').read_text()+(ROOT/'uzenet_ca.h').read_text(); cert=(ROOT/'uzenet_cert.c').read_text()+(ROOT/'uzenet_cert.h').read_text()
def dec(name):
    m=re.search(rf'#define\s+{re.escape(name)}\s+(0x[0-9A-Fa-f]+|\d+)u?',h); assert m,name; return int(m.group(1),0)
assert dec('UZENET_ENROLL_PORT')==c['primary_port']==34568
assert dec('UZENET_ENROLL_ROTATION_PORT')==c['rotation_port']==34569
assert dec('UZENET_ENROLL_STAGE_BANK')==c['spi_stage_bank']==1
assert dec('UZENET_ENROLL_STAGE_BASE')==c['spi_stage_base']==0xE000
assert dec('UZENET_ENROLL_STAGE_MAX')==c['spi_stage_max']==4608
assert dec('UZENET_ENROLL_HEADER_BYTES')==c['response_header_bytes']==10
assert 'UZENROLL2 ' in enroll
assert "p->header[0]!='U'" in enroll and "p->header[3]!='2'" in enroll and "p->header[4]!=2u" in enroll
assert f'AT+CIPSSLCCONF={c["enrollment_tls_mode"]},0,{c["enrollment_ca_index"]}' in enroll
assert f'AT+CIPSSLCCONF={c["runtime_tls_mode"]},{c["client_pki_index"]},{c["runtime_ca_index"]}' in assoc
assert f'AT+CIPRECONNINTV={c["reconnect_interval_100ms"]}' in assoc
assert c['sntp_enabled'] is True and c['sntp_timezone']==0
assert f'AT+CIPSNTPCFG=1,{c["sntp_timezone"]}' in assoc
assert f'AT+UART_DEF={c["persistent_uart_baud"]},8,1,0,0' in assoc
assert f'AT+SAVETRANSLINK=1,\\"%s\\",%u,\\"{c["saved_link_type"]}\\"' in assoc
assert '0x37u' in assoc and '0x38u' in assoc
for part,src in ((c['client_ca_partition'],ca),(c['client_cert_partition'],cert),(c['client_key_partition'],cert)):
    assert f'"{part}"' in src
combined='\n'.join(p.read_text(errors='ignore') for p in ROOT.glob('*.c'))
for obsolete in ('AT+UZENET','UZENROLL1 ','UZE1','EspAt17ClientCaAddr','EspAt17ClientCertAddr'):
    assert obsolete not in combined, obsolete
assert (ROOT/'PROVISIONING_PROTOCOL_V2.md').is_file()
assert not (ROOT/'PROVISIONING_PROTOCOL_V1.md').exists()
print('PASS: frozen ESP-AT v2.3 SAVETRANSLINK provisioning V2 UNTool contract')
