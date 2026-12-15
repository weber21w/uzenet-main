"""Collect reproducible build-58 mixer and maximum-load deadline evidence."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def read(name):return json.loads((base/name).read_text())
rom=root/'default/JUMPNBMP.UZE';digest=sha(rom)
assert json.loads((root/'official-rom.json').read_text())['build']==58
reference=base/'assembly58-reference57'
assert sha(reference/'JUMPNBMP.UZE')=='47ea47d3f862e97a5665910ba9e27f7cfa14ce3b698360c182437096719af7aa'
assert rom.read_bytes()[121*512:]==(reference/'JUMPNBMP.UZE').read_bytes()[121*512:]
released_sources=read('release57/source-manifest.json')
for name in ['tools/build_spi_bulk.py','kernel/spiram.s']:
 assert sha(root/name)==released_sources['uzenet-master/client-programs/JumpnBump/'+name], 'SPI timing source changed: '+name
units=[read('assembly58-mix-unit/results.json'),read('assembly58-mix-unit-irq/results.json')]
for irq,d in zip([False,True],units):
 assert d['passed'] and d['cases']==5120 and d['interrupts']==irq
 assert d['pcm_pairs']==65536 and d['clocks'][3]==587776 and d['spi_reads']==587776
 assert d['production_sha256']==sha(root/'audio/jnb_mix.s')
 assert d['reference_sha256']=='9b0f1aba5fd4fb1fbf0845be2c1be8884f2d2ca863cc380d7f4825b891a3fd9e'
 assert d['minimum_read_delay']>=17 and d['minimum_write_period']>=17
 assert d['cuex']['uses_current_checkout']
before=read('assembly58-before-host-search/results.json')
after=read('assembly58-host-search/results.json')
target=[after,read('assembly58-host-seed7/results.json'),read('assembly58-client/results.json')]
for d in [before,*target]:
 assert d['passed'] and d['complete'] and not d['late'] and not d['invalid_load_attempts']
 assert d['coverage']['minimum_ram_tiles']==d['coverage']['maximum_ram_tiles']==36
 assert d['pixel_oracle_attempts']==d['attempts']
 assert d['profiled_stack_bytes']==138 and d['network_tx_bytes'] and d['network_rx_bytes']
 assert not d['network_pump_blocked_rasters'] and d['network_pump_calls']==d['network_pump_restore_checks']
 assert d['cuex']['uses_current_checkout']
 assert d['rom_sha256']==(sha(reference/'JUMPNBMP.UZE') if d is before else digest)
 assert all(d['cuex']['source_sha256'][n]==after['cuex']['source_sha256'][n] for n in after['cuex']['source_sha256'])
for d in units:
 assert all(v==after['cuex']['source_sha256'][n] for n,v in d['cuex']['source_sha256'].items())
assert before['attempts']==after['attempts']==20000 and before['seed']==after['seed']==1
size=subprocess.check_output(['avr-size',str(root/'default/JumpnBump.elf')],text=True).splitlines()[-1].split()
flash=int(size[0])+int(size[1]);sram=int(size[1])+int(size[2])
assert flash==61346 and sram==3871
symbols={a[2]:int(a[0],16) for line in subprocess.check_output(['avr-nm',str(root/'default/JumpnBump.elf')],text=True).splitlines() if len(a:=line.split())==3}
table=rom.read_bytes()[512+symbols['jnb_sfx_scale']:512+symbols['jnb_sfx_scale']+256]
assert table==bytes((((abs(n-128)*3)//4)*(1 if n>=128 else -1))&255 for n in range(256))
for name in ['motion-browser','respawn-browser','audio-playback']:
 d=read(name+'.json');assert d['passed'] and d['rom_sha256']==digest
audit=read('assembly58-audit/results.json');assert audit['passed'] and audit['candidate_rom_sha256']==digest
build=(base/'assembly58-build.log').read_text()
assert 'Mode 18 linked CALL timing validation: PASS' in build
assert 'PASS memory:' in build
assert all(sha(root/'default'/name)==digest for name in ['JumpnBump.uze','JumpnBump-uzenet.uze'])
def mixer_cycles(d):return next(p['cycles_per_attempt'] for p in d['exclusive_profile'] if p['symbol']=='JnbMixSfxSamples')
report={
 'build':58,'rom_sha256':digest,'published':False,'public_build':57,
 'flash_bytes':flash,'flash_free_bytes':61440-flash,'static_sram_bytes':sram,'profiled_stack_bytes':138,
 'change':'Replace exact per-sample signed multiply/divide by a 256-byte flash lookup in JnbMixSfxSamples. Keep receive-before-transmit order, clipping, PCM values and API unchanged. No additional SRAM or stack.',
 'sd_audio_bundle_unchanged':True,
 'unit_cases':10240,'pcm_pairs_per_irq_mode':65536,'samples_per_implementation_per_irq_mode':587776,
 'unit_cycles_no_irq':{'before':units[0]['clocks'][1],'after':units[0]['clocks'][0],
  'reduction_percent':100*(1-units[0]['clocks'][0]/units[0]['clocks'][1])},
 'unit_scope':'Real AVR instructions, actual emulated SPI RAM and timer; exact scalar C results, retained build-57 assembly, destination guards and full callee-saved/zero-register checks. Counts 0..255, 16 output alignments, bank crossing, with/without real timer ISR. Timed calls include a shared ABI wrapper.',
 'minimum_mixer_read_delay_cycles':min(d['minimum_read_delay'] for d in units),
 'minimum_mixer_write_period_cycles':min(d['minimum_write_period'] for d in units),
 'matched_host_attempts':20000,'host_misses_before':before['late'],'host_misses_after':after['late'],
 'host_minimum_margin_before':before['minimum_margin_cycles'],'host_minimum_margin_after':after['minimum_margin_cycles'],
 'host_exclusive_mixer_cycles_before':mixer_cycles(before),'host_exclusive_mixer_cycles_after':mixer_cycles(after),
 'target_updates':sum(d['attempts'] for d in target),'target_misses':sum(d['late'] for d in target),
 'checks':[{'path':n,'attempts':d['attempts'],'minimum_margin_cycles':d['minimum_margin_cycles'],'misses':d['late']}
  for n,d in zip(['tests/build/assembly58-host-search','tests/build/assembly58-host-seed7','tests/build/assembly58-client'],target)],
 'client_delivery':target[2]['network_delivery_audit'],'client_input_latency':target[2]['input_latency'],
 'cuex':after['cuex'],
 'harness_update':'Current CUEX separates peer RX readiness from MCU-owned UDRE/TXC. Add readiness callbacks and seed UDRE for the explicitly idle established-session fixture. TX/RX activity and accepted records remain mandatory; no validation was relaxed.',
 'scope':'Adversarial rendering with 36 distinct RAM tiles and normal music/SFX/network service, including pixel/HUD/edge oracles. Emulated deadlines; not physical hardware certification, displayed FPS, internet setup/loss simulation or an exhaustive proof over all game states.',
 'known_live_online_issue':'Build 57 publication retained the pre-existing E1/invalid request 248 at online startup. This optimization does not address that issue; successful live startup/late join is not established.'
}
(root/'tests/sfx_lookup_measurement.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:v for k,v in report.items() if k not in ['cuex','checks']},indent=2))
