"""Validate the exact-size-check/inclusive-bound assembly collector optimization."""
from pathlib import Path
import csv,hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def rows(name):
    with (base/name/'attempts.csv').open() as source:
        return [{k:int(v) for k,v in record.items()} for record in csv.DictReader(source)]
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==62
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121*512:]==(base/'collect62-reference61/JUMPNBMP.UZE').read_bytes()[121*512:]
source_sha=sha(root/'videoModeRcProAm/m18_collect.s')
units={name:read(folder+'/results.json') for name,folder in [('rectangular','collect62-unit'),('opaque','collect62-opaque')]}
for name,data in units.items():
    assert data['passed'] and data['production_sha256']==source_sha and data['cuex']['uses_current_checkout']
assert units['rectangular']['cases']==335649 and units['opaque']['cases']==578441
profiles=[read(name+'/results.json') for name in ['source61-profile','collect62-profile']]
profile_rows=[rows(name) for name in ['source61-profile','collect62-profile']]
geometry=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
geometry += [f'{field}{k}' for k in range(4) for field in ['x','y','image','flip']]
def matched(a,b):
    assert len(a)==len(b)
    assert all(x[key]==y[key] for x,y in zip(a,b) for key in geometry),'Geometry mismatch'
matched(*profile_rows);assert len(profile_rows[0])==512
assert profiles[0]['rom_sha256']==sha(base/'collect62-reference61/JUMPNBMP.UZE') and profiles[1]['rom_sha256']==digest
assert profiles[0]['cuex']['source_sha256']==profiles[1]['cuex']['source_sha256']
cost=[next(d['cycles_per_attempt'] for d in p['exclusive_profile'] if d['symbol']=='M18CollectSpriteColumns') for p in profiles]
assert cost[1]<cost[0]
checks={name:read('collect62-'+name+'/results.json') for name in ['host','client']}
before={name:read('source61-'+name+'/results.json') for name in checks}
for name,data in checks.items():
    assert data['passed'] and data['complete'] and not data['late'] and not data['invalid_load_attempts']
    assert data['rom_sha256']==digest and data['pixel_oracle_attempts']==data['attempts']
    assert not data['network_pump_blocked_rasters'] and data['network_pump_calls']==data['network_pump_restore_checks']
    assert data['network_tx_bytes'] and data['network_rx_bytes'] and data['cuex']['uses_current_checkout']
    assert data['cuex']['source_sha256']==profiles[1]['cuex']['source_sha256']==before[name]['cuex']['source_sha256']
    for unit in units.values():
        assert all(data['cuex']['source_sha256'][n]==v for n,v in unit['cuex']['source_sha256'].items())
    assert data['coverage']['maximum_ram_tiles']<=36
assert checks['host']['attempts']==20000 and checks['client']['attempts']==2000
matched(rows('source61-host'),rows('collect62-host'))
assert checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit']
assert delivery['offered_records']==delivery['accepted_after_drain']==8256 and not delivery['peer_queue_bytes_after_drain']
audit=read('assembly62-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==42 and not audit['production_c_compile_commands']
private=read('kernel62-private-audit.json');assert private['passed'] and private['rom_sha256']==digest
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
flash=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2]);assert flash==61302 and sram==3871
release=read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py','kernel/spiram.s']:
    assert sha(root/name)==release['uzenet-master/client-programs/JumpnBump/'+name]
build=(base/'assembly62-build.log').read_text()
assert 'PASS source-row alignment:' in build and 'PASS memory:' in build and 'Mode 18 linked CALL timing validation: PASS' in build
sources=['videoModeRcProAm/m18_collect.s','videoModeRcProAm/m18_collect_ref.inc','tests/avr_collect_test.c',
         'tests/avr_collect_abi.S','tests/run_avr_collect.py','tests/run_avr_opaque_collect.py','tools/audit_assembly_link.py']
report={'build':62,'rom_sha256':digest,'published':False,'public_build':57,
        'change':'Check both byte dimensions with ((width-1)|(height-1))<16, preserving all 1..16 shapes. Keep those biased dimensions in registers and add them directly for inclusive clipping endpoints. Null/invalid descriptor handling, signed 16-bit wrap, output sorting, overflow, register ABI and both collector modes remain unchanged.',
        'unit_cases':sum(d['cases'] for d in units.values()),'unit_counts':{n:d['cases'] for n,d in units.items()},
        'unit_scope':'335649 real-AVR rectangular cases versus retained C reference: all 16-bit X/Y values, all 65536 width/height pairs with both valid and null pointers, views/counts, signed edge coordinates, random shapes, full buffers and ABI. 578441 optional opaque collector cases versus independent native pixel coverage.',
        'profile_updates':512,'collector_cycles_per_update_before':cost[0],'collector_cycles_per_update_after':cost[1],
        'collector_cycles_saved_per_update':cost[0]-cost[1],'collector_percent_fewer_cycles':100*(cost[0]-cost[1])/cost[0],
        'profile_guard_mean_cycles_before':sum(r['elapsed_cycles'] for r in profile_rows[0])/512,
        'profile_guard_mean_cycles_after':sum(r['elapsed_cycles'] for r in profile_rows[1])/512,
        'render_updates':sum(d['attempts'] for d in checks.values()),'render_misses':0,
        'checks':{n:{'attempts':d['attempts'],'late':d['late'],
                     'minimum_margin_before':before[n]['minimum_margin_cycles'],'minimum_margin_after':d['minimum_margin_cycles'],
                     'butterfly_drawn_updates':d['butterfly_drawn_updates'],'profiled_stack_bytes':d['profiled_stack_bytes']} for n,d in checks.items()},
        'flash_bytes':flash,'flash_free_bytes':61440-flash,'flash_bytes_saved':20,'static_sram_bytes':sram,
        'sd_audio_bundle_unchanged':True,'bulk_spi_sources_unchanged':True,'native_link_objects':42,
        'client_delivery':delivery,'client_input_latency':checks['client']['input_latency'],
        'scope':'Matched current-CUEX profiles and emulated rendering deadlines; independent original-pixel/HUD/hot-head/edge-pointer checks. Maximum 36-cell host load plus mixed-load client. No physical hardware certification, displayed-FPS claim, exhaustive arrival-phase proof, or real internet startup/late-join claim. Existing E1/invalid request 248 remains outside this change.',
        'source_sha256':{name:sha(root/name) for name in sources},'cuex':profiles[1]['cuex']}
(root/'tests/collect_bounds_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['cuex','source_sha256']},indent=2))
