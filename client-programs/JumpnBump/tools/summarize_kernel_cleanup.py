"""Validate the private-kernel cleanup and hand-written assembly measurements."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==60
assert all(sha(root/'default'/n)==digest for n in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
assert rom.read_bytes()[121*512:]==(base/'kernel60-reference59/JUMPNBMP.UZE').read_bytes()[121*512:]
unit=read('kernel60-unit/results.json');assert unit['passed'] and unit['cases']==102400
assert unit['production_sha256']==sha(root/'kernel/uart_tx.s')
assert unit['reference_sha256']==sha(base/'kernel60-reference59/support.s')
assert unit['instruction_boundary_consumes']>0
assert [d['mean'] for d in unit['timing']]==[15,22,19,25]
assert [d['io_writes'] for d in unit['startup']]==[25,25]
assert [d['cycles_to_video_init'] for d in unit['startup']]==[488,339]
private=read('kernel60-private-audit.json');assert private['passed'] and private['rom_sha256']==digest
assert private['archived_files']==306 and private['retained_private_files']==16 and private['shared_kernel_unchanged']
closure=json.loads((base/'kernel60-closure.log').read_text())
assert not closure['removed_files'] and len(closure['retained_files'])==16
checks={name:read('kernel60-'+name+'/results.json') for name in ['host','client']}
for name,data in checks.items():
 assert data['passed'] and data['complete'] and not data['late'] and not data['invalid_load_attempts']
 assert data['rom_sha256']==digest and data['pixel_oracle_attempts']==data['attempts']
 assert not data['network_pump_blocked_rasters'] and data['network_pump_calls']==data['network_pump_restore_checks']
 assert data['network_tx_bytes'] and data['network_rx_bytes']
 assert data['cuex']['uses_current_checkout']
 # The full-ROM fixture also compiles cu_ctr.c; the headless unit supplies
 # controller stubs. All source/header inputs common to both must match.
 assert all(data['cuex']['source_sha256'][name]==value for name,value in unit['cuex']['source_sha256'].items())
 assert data['coverage']['maximum_ram_tiles']<=36
assert checks['host']['attempts']==20000 and checks['client']['attempts']==2000
assert checks['host']['cuex']['source_sha256']==checks['client']['cuex']['source_sha256']
assert checks['client']['butterfly_drawn_updates']>500
delivery=checks['client']['network_delivery_audit']
assert delivery['offered_records']==delivery['accepted_after_drain']==8256 and not delivery['peer_queue_bytes_after_drain']
audit=read('assembly60-audit/results.json')
assert audit['passed'] and audit['candidate_rom_sha256']==digest and audit['linked_objects']==42 and not audit['production_c_compile_commands']
browser=read('respawn-browser.json');assert browser['passed'] and browser['rom_sha256']==digest
size=subprocess.check_output(['avr-size',root/'default/JumpnBump.elf'],text=True).splitlines()[-1].split()
flash=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2]);assert flash==61358 and sram==3871
release=read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py','kernel/spiram.s']:
 assert sha(root/name)==release['uzenet-master/client-programs/JumpnBump/'+name]
build=(base/'assembly60-build.log').read_text()
assert 'Mode 18 linked CALL timing validation: PASS' in build and 'PASS memory:' in build
sources=['kernel/startup.s','kernel/io_table.inc','kernel/uart_tx.s','assembly/support.s',
         'assembly/production.mk','default/Makefile','kernel-reference/PRUNED.json',
         'tests/avr_kernel_tx_test.c','tests/run_avr_kernel_tx.py','tools/prune_private_kernel.py',
         'tools/check_private_kernel.py','tools/audit_assembly_link.py']
report={'build':60,'rom_sha256':digest,'published':False,'public_build':57,
        'archived_upstream_files':306,'archived_source_bytes':3549353,'retained_private_files':16,
        'shared_kernel_unchanged':True,'native_link_objects':42,'project_c_compilations':0,
        'hand_written_changes':'Kernel startup streaming I/O-table loop and nonblocking 64-byte UART TX enqueue; included at original support-unit positions.',
        'uart_unit_cases':unit['cases'],'uart_timing':unit['timing'],
        'instruction_boundary_consumer_events':unit['instruction_boundary_consumes'],
        'startup_traces':unit['startup'],'startup_cycles_saved':149,
        'flash_bytes':flash,'flash_free_bytes':61440-flash,'flash_bytes_saved':14,'static_sram_bytes':sram,
        'sd_audio_bundle_unchanged':True,'bulk_spi_sources_unchanged':True,
        'render_updates':sum(d['attempts'] for d in checks.values()),'render_misses':0,
        'checks':{n:{k:d[k] for k in ['attempts','late','minimum_margin_cycles','butterfly_drawn_updates','profiled_stack_bytes']} for n,d in checks.items()},
        'client_delivery':delivery,'client_input_latency':checks['client']['input_latency'],
        'browser_respawn_transitions':browser['transitions'],
        'scope':'Emulated rendering deadlines and actual AVR kernel instruction tests. UART uses instruction-boundary simulated consumer events; full-ROM tests include actual emulated interrupts and SPI. No physical hardware certification. Worst margin across these host/client workloads remains 3928 cycles; source cleanup alone provides no timing gain. Scalar C references and existing AVR toolchain runtime libraries remain.',
        'known_online_issue':'Pre-existing E1 / invalid request 248 at live startup remains outside this change.',
        'source_sha256':{name:sha(root/name) for name in sources},'cuex':unit['cuex']}
(root/'tests/kernel_cleanup_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['cuex','source_sha256']},indent=2))
