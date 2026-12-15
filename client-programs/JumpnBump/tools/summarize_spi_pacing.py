"""Build 56: interrupt-safe 16-clock SPI writes, unchanged read instructions."""
from pathlib import Path
import csv,hashlib,json,statistics,subprocess
root=Path(__file__).resolve().parents[1];base=root/'tests/build'
sha='7bc9a87bf45f789bfa5e81e049bac137982b4c787f0818347144b69f166ba6c0'
old_sha='f902eb7b372e99d5080d58335708262286b1d84160d894b61e5f53dbf49d36e9'
digest=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
assert digest(root/'default/JUMPNBMP.UZE')==sha
clock=28636360
fields=['attempt','layout','camera_x','camera_y','world_align_x','world_align_y','image','case_index']
fields += [f'{f}{k}' for k in range(4) for f in ('x','y','image','flip')]
def read(folder):
 d=json.loads((base/folder/'results.json').read_text())
 with (base/folder/'attempts.csv').open() as f:rows=[{k:int(v) for k,v in x.items()} for x in csv.DictReader(f)]
 assert d['passed'] and d['complete'] and not d['late'] and not d['invalid_load_attempts']
 assert len(rows)==d['attempts']==d['pixel_oracle_attempts'] and d['boot_edge_cache_checked']
 assert all(r['ram_tiles']==36 and not r['overflow'] for r in rows)
 assert not d['network_pump_blocked_rasters'] and d['network_pump_calls']==d['network_pump_restore_checks']
 return d,rows
def cadence(rows):
 periods=[(y['start_cycle']-x['start_cycle'])&0xffffffff for x,y in zip(rows,rows[1:])]
 return clock/statistics.mean(periods)
summary={'build':56,'withdrawn':True,'hardware_suitable':False,'withdrawal_reason':'User confirmed that 16-clock pacing does not work on hardware. Emulator results are historical only; build 57 restores the previous 17-clock write/CS path.','rom_sha256':sha,'baseline_build':55,'baseline_rom_sha256':old_sha,'published':False,'public_build':32,'flash_bytes':61100,'flash_free_bytes':340,'static_sram_bytes':3871,
 'change':'Remove one padding NOP from the private bulk SPI write loop. Consecutive writes and final CS hold now reach 16 clocks; interrupts remain enabled and only lengthen transfers. Existing bulk read instruction bytes are unchanged. No new state, stack or SPI transactions.',
 'scope':'Canonical native-assembly production profile. Same assets/scene geometry, 36 distinct tiles, forced spring/HUD/cache changes, music/SFX, UART baud and per-attempt peer offers. Full service through final audio remains within the render guard.',
 'limits':'Emulated AVR/SPI with real timer ISRs and synthetic established UART sessions. Physical hardware, internet latency/loss, real setup/late join and end-to-end physics throughput remain unvalidated. Preparation cadence is not display FPS, and seeded sweeps are not exhaustive.',
 'comparisons':[]}
for mode,suffix in [('local_seed1','local'),('local_seed7','seed7'),('capacity','capacity'),('host','host'),('client','client'),('host_extended','host-search'),('host_seed7','host-seed7')]:
 a,old=read('assembly55-'+suffix);b,new=read('spi56-'+suffix)
 assert a['rom_sha256']==old_sha and b['rom_sha256']==sha and len(old)==len(new)
 assert all(all(x[k]==y[k] for k in fields) for x,y in zip(old,new))
 item={'mode':mode,'attempts':len(new),'before_path':'tests/build/assembly55-'+suffix,'after_path':'tests/build/spi56-'+suffix}
 for key in ['late','minimum_margin_cycles','maximum_elapsed_cycles','profiled_stack_bytes','profiled_stack_headroom','network_pump_calls','network_rx_bytes','network_tx_bytes','network_accepted_state_updates']:
  item[key]={'before':a[key],'after':b[key]}
 item['preparation_attempts_per_second']={'before':cadence(old),'after':cadence(new)}
 item['mean_elapsed_cycles']={'before':statistics.mean(r['elapsed_cycles'] for r in old),'after':statistics.mean(r['elapsed_cycles'] for r in new)}
 if mode=='client':
  item['delivery_audit']={}
  for side,d in [('before',a),('after',b)]:
   audit=d['network_delivery_audit'];assert audit['offered_records']==audit['accepted_after_drain']==8256 and not audit['peer_queue_bytes_after_drain']
   item['delivery_audit'][side]=audit
 summary['comparisons'].append(item)
assert sum(i['attempts'] for i in summary['comparisons'])==70000
units=[]
for banks in [2,64]:
 before=json.loads((base/f'spi56-unit{banks}-before/results.json').read_text())
 for irq in [False,True]:
  after=json.loads((base/f'spi56-unit{banks}{"-irq" if irq else ""}/results.json').read_text())
  assert after['passed'] and after['cases']==7304 and after['interrupts']==irq
  assert after['case_signature']==before['case_signature'] and after['static_sram_bytes']<3000
  assert after['minimum_read_delay']==17 and after['minimum_read_dummy_period']==18
  assert after['minimum_data_write_period']==after['minimum_final_hold']==16
  for k in ['read_bytes','write_bytes','wire_writes','wire_reads']:assert after[k]==before[k]
  if not irq:
   assert after['read_cs_cycles']==before['read_cs_cycles']
   assert before['write_cs_cycles']-after['write_cs_cycles']==after['write_bytes']
  folder=base/f'spi56-unit{banks}{"-irq" if irq else ""}'
  units.append({'baseline':before,'candidate':after,'candidate_native_model_sha256':digest(folder/'runner.c'),'candidate_test_elf_sha256':digest(folder/'test.elf'),'candidate_generated_spi_source_sha256':digest(folder/'spiram.s')})
summary['spi_units']=units;summary['candidate_spi_cases']=sum(u['candidate']['cases'] for u in units)
summary['baseline_spi_cases']=14608
summary['write_cs_cycle_reduction_percent']=(1-units[0]['candidate']['write_cs_cycles']/units[0]['baseline']['write_cs_cycles'])*100
summary['spi_unit_scope']='All lengths 1..512 at four bank-boundary addresses, representative lengths through 2304 at every destination alignment, all 64 bank values and register/guard checks. 128 KiB and 4 MiB chips, IRQ-off and real Timer1-overflow IRQ variants. Checks actual wire bytes/counts, CS timing, WCOL, surrounding RAM/AVR memory and strict preserved registers including Z and argument pairs. Nonzero-length API unchanged. Minima are observed, not exhaustive interrupt-arrival proof.'
out=base/'assembly56-audit'
for label,obj in [('before',base/'spi56-reference55/spiram.o'),('after',root/'default/spiram.o')]:
 subprocess.run(['avr-objcopy','-O','binary','--only-section=.text.SpiRamReadInto',str(obj),str(out/(label+'-reader.bin'))],check=True)
assert len((out/'before-reader.bin').read_bytes())>40
assert (out/'before-reader.bin').read_bytes()==(out/'after-reader.bin').read_bytes()
summary['read_object_section_byte_identical']=True
summary['unchanged_reader_object_section_sha256']=digest(out/'after-reader.bin')
summary['rejected_experiment']='Read-ahead pipelining passed the IRQ-off byte test but failed the actual game edge-pointer oracle at attempt 4 and the IRQ unit at case 830. An ISR between OUT-next and IN-previous can overwrite the receive latch. That candidate (ROM ab49d581ac6a1d0143dca6484dc968156e0daae176988b828ac66a3fd9f4cd79) was discarded; its read code is absent from the retained ROM. Original read-before-write order remains. An earlier attempt to read at 16 clocks also returned stale data and was rejected.'
assert 'case 830' in (base/'spi56-rejected/irq-rejection.log').read_text()
assert 'attempt 4' in (base/'spi56-rejected/host-native.log').read_text()
audit=json.loads((out/'results.json').read_text());assert audit['passed'] and audit['candidate_rom_sha256']==sha and audit['production_c_compile_commands']==0
summary['production_link_audit']=audit
summary['input_latency']={};events=[]
for side,folder in [('before','assembly55-client'),('after','spi56-client')]:
 with (base/folder/'attempts.csv.input.csv').open() as f:rows=[{k:int(v) for k,v in r.items()} for r in csv.DictReader(f)]
 assert len(rows)==123;events.append(rows)
 summary['input_latency'][side]={'events':123,'endpoints':{k:{'mean_ms':statistics.mean(r[k] for r in rows)*1000/clock,'maximum_ms':max(r[k] for r in rows)*1000/clock} for k in ['complete_queued_cycles','first_uart_cycles','pad_uart_complete_cycles','frame_uart_complete_cycles']}}
assert all(all(x[k]==y[k] for k in ['event','raw','compact']) for x,y in zip(*events))
for name in ['motion-browser','respawn-browser']:
 d=json.loads((base/(name+'.json')).read_text());assert d['passed'] and d['rom_sha256']==sha
live=json.loads((base/'live-release.json').read_text());assert live['rom_sha256']==sha and not live['passed']
summary['live_room_limitation']='Pre-existing E1/invalid request at real solo startup persists. No live startup or late-join success claimed; public remains build 32.'
summary['validation']={'scene_checks':70000,'deadline_misses':0,'candidate_spi_cases':29216,'baseline_spi_cases':14608,'controls_respawn_passed':True,'respawn_transitions':json.loads((base/'respawn-browser.json').read_text())['transitions'],'live_room_passed':False}
sources=['tools/build_spi_bulk.py','tools/audit_assembly_link.py','tests/run_avr_spi_bulk.py','tests/avr_spi_bulk_test.c','tests/avr_spi_bulk_abi.S','kernel/spiram.s','default/Makefile','official-rom.json']
summary['source_sha256']={p:digest(root/p) for p in sources}
shared=(root/'../../../uzebox-master/kernel/spiram.s').resolve()
assert digest(shared)==digest(root/'kernel/spiram.s')
summary['shared_and_private_spi_source_unchanged_sha256']=digest(shared)
symbols={a[2]:int(a[0],16) for line in subprocess.check_output(['avr-nm',str(root/'default/JumpnBump.elf')],text=True).splitlines() if len(a:=line.split())==3}
assert all(symbols[n]==1 for n in ['JnbBytePacedSpiBulk','M18AssemblyFrame','JnbAssemblyPrep','JnbControllers8Bit'])
path=root/'tests/spi_pacing_measurement.json';path.write_text(json.dumps(summary,indent=2)+'\n')
print('PASS 70000 matched render checks, 29216 candidate SPI cases, unchanged read instructions, native-only link:',path)
for i in summary['comparisons']:print(i['mode'],i['minimum_margin_cycles'],i['preparation_attempts_per_second']['after'])
