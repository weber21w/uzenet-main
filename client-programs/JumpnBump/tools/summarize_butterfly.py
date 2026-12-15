"""Validate and summarize the optional last-drawn butterfly release candidate."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==59
assert (base/'butterfly59-reference58/JUMPNBMP.UZE').read_bytes()[121*512:]==rom.read_bytes()[121*512:]
unit=read('butterfly59-unit/results.json');assert unit['passed'] and unit['cases']==42752
assert unit['production_sha256']==sha(root/'gameplay/jnb_butterfly.s')
checks={name:read('butterfly59-'+name+'/results.json') for name in ['host','decor-search','client']}
core=unit['cuex']['source_sha256']
for name,d in checks.items():
 assert d['passed'] and d['complete'] and not d['late'] and not d['invalid_load_attempts']
 assert d['rom_sha256']==digest and d['pixel_oracle_attempts']==d['attempts']
 assert not d['network_pump_blocked_rasters'] and d['network_pump_calls']==d['network_pump_restore_checks']
 assert d['network_tx_bytes']>0 and d['network_rx_bytes']>0
 assert d['cuex']['uses_current_checkout'] and all(d['cuex']['source_sha256'][n]==v for n,v in core.items())
 assert d['coverage']['maximum_ram_tiles']<=36
assert checks['host']['attempts']==20000 and not checks['host']['butterfly_drawn_updates']
assert checks['decor-search']['attempts']==4000 and checks['decor-search']['butterfly_drawn_updates']>1000
assert checks['client']['attempts']==2000 and checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit']
assert delivery['accepted_after_drain']==delivery['offered_records'] and not delivery['peer_queue_bytes_after_drain']
for name in ['butterfly59-browser','respawn-browser']:
 d=read(name+'.json');assert d['passed'] and d['rom_sha256']==digest
audit=read('assembly59-audit/results.json');assert audit['passed'] and audit['candidate_rom_sha256']==digest
assert audit['linked_objects']==42 and audit['production_c_compile_commands']==0
size=subprocess.check_output(['avr-size',str(root/'default/JumpnBump.elf')],text=True).splitlines()[-1].split()
flash=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2]);assert flash==61372 and sram==3871
assert all(sha(root/'default'/n)==digest for n in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
released=read('release57/source-manifest.json')
for n in ['tools/build_spi_bulk.py','kernel/spiram.s']:
 assert sha(root/n)==released['uzenet-master/client-programs/JumpnBump/'+n]
build=(base/'assembly59-build.log').read_text()
assert 'Mode 18 linked CALL timing validation: PASS' in build and 'PASS memory:' in build
report={
 'build':59,'rom_sha256':digest,'published':False,'public_build':57,
 'butterflies':1,'artwork':'Original yellow butterfly, sprites.png tiles 156..161, six 8x8 frames, lossless RGB332. Shared shapes and both original palettes occupy 144 flash bytes; this release draws yellow only.',
 'behavior':'Cosmetic world-space triangular drift, x=64..191 and y=112..119. Draw after rabbits and foreground; never enters HUD or the two special left edge cells. No network messages or simulation changes.',
 'admission':'Skip when primary tile pool is full, offscreen/edge-clipped, fewer than 16 estimated scanlines remain, or all required new cells do not fit. Preflight the entire 8x8 footprint before mutation. Reuse existing cells. Optional drops do not set sprite overflow.',
 'ram_tiles':36,'whole_butterfly_maximum_new_tiles':4,'sd_audio_bundle_unchanged':True,
 'flash_bytes':flash,'flash_free_bytes':61440-flash,'static_sram_bytes':sram,
 'maximum_observed_stack':max(d['profiled_stack_bytes'] for d in checks.values()),
 'minimum_observed_stack_headroom':min(d['profiled_stack_headroom'] for d in checks.values()),
 'space_recovery':'Canonical primary slots retain the fast 16x16 rabbit path and reject unsupported descriptor shapes. General compositor remains in reference/other profiles. HUD specializes its sole gameplay caller to arena map zero, replacing 390 bytes by 144 and using bounded decimal subtraction. All 256 scores, cache hits and hidden-HUD behavior pass.',
 'unit_cases':unit['cases'],'unit_butterfly_cases':41984,'unit_hud_cases':768,
 'unit_drawn_cases':unit['drawn'],'unit_capacity_skips':unit['capacity_skips'],'unit_reused_cells':unit['reused_cells'],
 'unit_scope':'Actual AVR maintained assembly and full ABI/zero-register checks. Native independent original-pixel, sparse-stream and complete tile-buffer oracle. All 256 motion phases, pool sizes 0..36, overlapping/missing cells, clipping and low-time admission. Unit background helper models memory; full-ROM deadline tests use actual emulated SPI.',
 'render_updates':sum(d['attempts'] for d in checks.values()),'render_misses':sum(d['late'] for d in checks.values()),
 'drawn_render_updates':sum(d['butterfly_drawn_updates'] for d in checks.values()),
 'checks':{n:{k:d[k] for k in ['attempts','late','minimum_margin_cycles','butterfly_drawn_updates','profiled_stack_bytes']} for n,d in checks.items()},
 'client_delivery':delivery,'client_input_latency':checks['client']['input_latency'],
 'native_link_objects':42,'cuex':checks['host']['cuex'],
 'scope':'Emulated renderer deadlines, pixels, HUD, hot heads, edge pointers and UART traffic. Not physical hardware certification, a displayed-FPS claim, or an exhaustive proof over all possible states. Public browser remains the existing jnb10 runtime.',
 'known_online_issue':'Pre-existing E1 / invalid request 248 at live startup is not addressed; successful live startup and late join are not established.'
}
(root/'tests/butterfly_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k!='cuex'},indent=2))
