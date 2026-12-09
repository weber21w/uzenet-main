#!/usr/bin/env python3
from pathlib import Path
import json
import sys

API=Path(__file__).resolve().parent.parent
ROOT=API.parent
sys.path.insert(0,str(API))
import enroll_protocol

c=json.loads((API/'provisioning_contract.json').read_text())
assert c['contract_id']=='UZENET-PROVISIONING-V2'
assert c['esp_at_version']=='2.3.0.0'
assert c['firmware_dependency_magic']=='UZFW2'
assert c['firmware_dependency_header_bytes']==512 and c['firmware_slot_bytes']==4*1024*1024
assert c['firmware_dependency_bytes']==512+4*1024*1024
assert c['uze_dependency_offset']==61952 and c['active_uze_bytes']==4256768
assert c['update_stage_offset']==4256768 and c['update_journal_offset']==8513536
assert c['fixed_uze_bytes']==8514048
assert c['wire_version']==enroll_protocol.VERSION==2
assert c['request_prefix']==enroll_protocol.REQUEST_PREFIX=='UZENROLL2 '
assert c['response_magic'].encode('ascii')==enroll_protocol.MAGIC==b'UZE2'
assert c['response_header_bytes']==enroll_protocol.HEADER.size==10
assert c['max_certificate_bytes']==enroll_protocol.MAX_CERT==4096
assert c['primary_port']==34568 and c['rotation_port']==34569 and c['runtime_port']==34567
assert c['enrollment_tls_mode']==2 and c['runtime_tls_mode']==3
assert c['client_pki_index']==0 and c['enrollment_ca_index']==0 and c['runtime_ca_index']==1
assert (c['client_ca_partition'],c['client_cert_partition'],c['client_key_partition'])==('client_ca','client_cert','client_key')
assert c['sntp_enabled'] is True and c['sntp_timezone']==0
assert c['link_ping']==0x37 and c['link_pong']==0x38
assert (ROOT/'PROVISIONING_PROTOCOL_V2.md').is_file()
print('PASS: frozen ESP-AT v2.3 SAVETRANSLINK provisioning V2 server contract')
