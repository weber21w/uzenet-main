"""Validate the aligned-source inner-loop optimization and matched cycle results."""
from pathlib import Path
import csv,hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
def rows(name):
    with (base/name/'attempts.csv').open() as source:
        return [{k:int(v) for k,v in record.items()} for record in csv.DictReader(source)]
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==61
assert all(sha(root/'default'/n)==digest for n in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121*512:]==(base/'asm61-reference60/JUMPNBMP.UZE').read_bytes()[121*512:]
source_sha=sha(root/'videoModeRcProAm/m18_blit.s')
units={name:read(folder+'/results.json') for name,folder in [
    ('row','material-row-aligned-byte-scratch-source'),('strip','material-rows-aligned-byte-source')]}
for name,data in units.items():
    assert data['passed'] and data['source_byte_step'] and data['production_sha256']==source_sha
    assert data['cuex']['uses_current_checkout']
assert units['row']['cases']==221185 and units['strip']['cases']==333185
assert units['row']['source_page_start_pixels'] and units['row']['source_page_end_pixels']
fallback=read('source61-fallback.json')
assert fallback['passed'] and fallback['production_sha256']==source_sha
assert fallback['optimization_disabled_instructions_and_relocations_byte_identical']
assert fallback['reference_sha256']==sha(base/'asm61-reference60/m18_blit.s')
profiles=[read(name+'/results.json') for name in ['asm61-reference60-profile','source61-profile']]
profile_rows=[rows(name) for name in ['asm61-reference60-profile','source61-profile']]
geometry=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
geometry += [f'{field}{k}' for k in range(4) for field in ['x','y','image','flip']]
def matched(a,b):
    assert len(a)==len(b)
    assert all(x[key]==y[key] for x,y in zip(a,b) for key in geometry),'Geometry mismatch'
matched(*profile_rows)
assert len(profile_rows[0])==512
assert profiles[0]['rom_sha256']==sha(base/'asm61-reference60/JUMPNBMP.UZE')
assert profiles[1]['rom_sha256']==digest
assert profiles[0]['cuex']['source_sha256']==profiles[1]['cuex']['source_sha256']
symbol='M18BlitMaterialRowScratchMask'
cost=[next(d['cycles_per_attempt'] for d in p['exclusive_profile'] if d['symbol']==symbol) for p in profiles]
assert cost[1]<cost[0]
checks={name:read('source61-'+name+'/results.json') for name in ['host','client']}
for name,data in checks.items():
    assert data['passed'] and data['complete'] and not data['late'] and not data['invalid_load_attempts']
    assert data['rom_sha256']==digest and data['pixel_oracle_attempts']==data['attempts']
    assert not data['network_pump_blocked_rasters'] and data['network_pump_calls']==data['network_pump_restore_checks']
    assert data['network_tx_bytes'] and data['network_rx_bytes'] and data['cuex']['uses_current_checkout']
    assert data['cuex']['source_sha256']==profiles[1]['cuex']['source_sha256']
    for unit in units.values():
        assert all(data['cuex']['source_sha256'][n]==v for n,v in unit['cuex']['source_sha256'].items())
    assert data['coverage']['maximum_ram_tiles']<=36
assert checks['host']['attempts']==20000 and checks['client']['attempts']==2000
matched(rows('kernel60-host'),rows('source61-host'))
before={name:read('kernel60-'+name+'/results.json') for name in checks}
assert all(d['cuex']['source_sha256']==checks[n]['cuex']['source_sha256'] for n,d in before.items())
assert checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit']
assert delivery['offered_records']==delivery['accepted_after_drain']==8256 and not delivery['peer_queue_bytes_after_drain']
audit=read('assembly61-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==42 and not audit['production_c_compile_commands']
private=read('kernel61-private-audit.json');assert private['passed'] and private['rom_sha256']==digest
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
flash=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2]);assert flash==61322 and sram==3871
release=read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py','kernel/spiram.s']:
    assert sha(root/name)==release['uzenet-master/client-programs/JumpnBump/'+name]
build=(base/'assembly61-build.log').read_text()
assert 'PASS source-row alignment:' in build and 'PASS memory:' in build and 'Mode 18 linked CALL timing validation: PASS' in build
sources=['videoModeRcProAm/m18_blit.s','assembly/game.s','assembly/BASELINE.json','default/Makefile',
         'data/mode18_sprites.inc','tools/build_assets.py','tests/validate_source_row_alignment.py',
         'tests/run_avr_material_row.py','tests/run_avr_material_rows.py','tests/check_source_byte_step_fallback.py',
         'tests/avr_material_row_test.c','tests/avr_material_rows_test.c','tools/audit_assembly_link.py']
report={'build':61,'rom_sha256':digest,'published':False,'public_build':57,
        'change':'Align the nine rabbit material frames to 16 bytes; use one-byte source-pointer INC/DEC inside their clipped 16-byte rows, including discarded tile segments. High bytes are reloaded between rows. General span routines are unchanged.',
        'contract':'M18_BYTE_STEP_SOURCE_ROWS defaults to the canonical game-only sprite profile. Linked alignment and 9x256 asset extent are checked on every normal build. Generic row stepping with the option off reproduces build-60 instructions and relocations.',
        'unit_cases':sum(d['cases'] for d in units.values()),'unit_counts':{n:d['cases'] for n,d in units.items()},
        'profile_updates':512,'row_blitter_cycles_per_update_before':cost[0],'row_blitter_cycles_per_update_after':cost[1],
        'row_blitter_cycles_saved_per_update':cost[0]-cost[1],'row_blitter_percent_fewer_cycles':100*(cost[0]-cost[1])/cost[0],
        'profile_guard_mean_cycles_before':sum(r['elapsed_cycles'] for r in profile_rows[0])/512,
        'profile_guard_mean_cycles_after':sum(r['elapsed_cycles'] for r in profile_rows[1])/512,
        'render_updates':sum(d['attempts'] for d in checks.values()),'render_misses':0,
        'checks':{n:{'attempts':d['attempts'],'late':d['late'],
                     'minimum_margin_before':before[n]['minimum_margin_cycles'],'minimum_margin_after':d['minimum_margin_cycles'],
                     'butterfly_drawn_updates':d['butterfly_drawn_updates'],'profiled_stack_bytes':d['profiled_stack_bytes']} for n,d in checks.items()},
        'flash_bytes':flash,'flash_free_bytes':61440-flash,'flash_bytes_saved':36,'static_sram_bytes':sram,
        'sd_audio_bundle_unchanged':True,'bulk_spi_sources_unchanged':True,'native_link_objects':42,
        'client_delivery':delivery,'client_input_latency':checks['client']['input_latency'],
        'scope':'Matched current-CUEX instruction profiles and emulated rendering deadlines, independent original pixels/HUD/hot heads/edge pointers, maximum 36-cell host load and mixed-load client. This does not certify physical hardware, displayed FPS, all possible arrival phases, or real internet startup/late join. Existing E1/invalid request 248 issue remains outside this change.',
        'source_sha256':{name:sha(root/name) for name in sources},'cuex':profiles[1]['cuex']}
(root/'tests/source_row_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['cuex','source_sha256']},indent=2))
