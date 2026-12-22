"""Audit and archive build 147: one more tile without narrowing live state."""
import argparse, hashlib, json, re, shutil, subprocess, textwrap
from pathlib import Path
from types import SimpleNamespace
from joust_ram_layout import RamLayout
from native_background_init_codegen import rows, DISCARDED_ROWS

ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--emulator',type=Path,required=True);p.add_argument('--shared-kernel',type=Path,required=True);a=p.parse_args()
n=ROOT/'default/native';base=n/'iteration276-build146';dest=n/'iteration277-build147'
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
read=lambda p:json.loads(p.read_text())
old=read(n/'iteration276-verification.json')
assert {str(p.relative_to(base)) for p in base.rglob('*') if p.is_file()}==set(old['evidence_sha256'])
for rel,want in old['evidence_sha256'].items():assert sha(base/rel)==want,rel
for rel,want in old['shared_kernel_hashes_unchanged'].items():assert sha(a.shared_kernel/rel)==want,rel
for rel in ('kernel/uzeboxCore.c','kernel/uzeboxVideoEngine.c','kernel/videoMode13/videoMode13.c','joust_net.c','src/ram.c','src/platform_stub.c','src/view_tilesprites.c','joust_prediction.c'):
 assert sha(ROOT/rel)==sha(base/'source'/rel),rel
assert (ROOT/'include/joust7800_native146_ram_layout.h').read_text().replace('NATIVE146_RAM_LAYOUT_H','NATIVE_RAM_LAYOUT_H')==(base/'source/include/joust7800_native_ram_layout.h').read_text()
previous=RamLayout(True,revision=146);layout=RamLayout(True)
addresses=lambda m:{b+i for b,count,_ in m.regions for i in range(count)}
removed={b+i for b in DISCARDED_ROWS for i in range(4)}
assert len(removed)==16 and previous.size==988 and layout.size==972
assert addresses(previous)-addresses(layout)==removed and not addresses(layout)-addresses(previous)
assert layout.flags_offset==940 and layout.wave_offset==971 and layout.offset(0x2659)==878
assert len(rows())==29 and not removed & {b+i for b,_,*v in rows() for i in range(4)}
# Check indirect display destinations independently from their original tables.
tables=(ROOT/'src/tables.c').read_text()
def table(name):
 body=re.search(r'const u8 '+name+r'\[[^]]+\] JOUST_FLASH = \{(.*?)\};',tables,re.S)[1]
 return [int(v,16) for v in re.findall(r'0x([0-9A-Fa-f]+)',body)]
for stem,span in [('SpawnPlatformDLObject',6),('ES_LavaSparkleAnimationPtr',4)]:
 addresses_used=[lo|(hi<<8) for lo,hi in zip(table(stem+'LoLUT'),table(stem+'HiLUT'))]
 assert not removed & {b+i for b in addresses_used for i in range(span)}
assert (ROOT/'tools/native_background_init_avr.S').read_text().replace('JOUST_BACKGROUND_INIT_COUNT','33')==(base/'source/tools/native_background_init_avr.S').read_text()
def provenance(source,baseline):
 block=source[source.index('        inputs=[ROOT/'):source.index('        for source in inputs:')]
 ctx=dict(ROOT=ROOT,args=SimpleNamespace(kernel=ROOT/'kernel',uzenet_firmware=ROOT/'firmware-client'));exec(textwrap.dedent(block),ctx)
 inputs=ctx['inputs']
 if baseline:inputs=[p for p in inputs if (base/'source'/p.relative_to(ROOT)).exists()]
 h=hashlib.sha256(b'Joust v1 development source provenance\0')
 for path in inputs:
  h.update((base/'source'/path.relative_to(ROOT) if baseline else path).read_bytes().replace(b'\r\n',b'\n'))
 h.update((ROOT/'default/audio-complete/JOUST.SFX').read_bytes());h.update(str((184,38)).encode())
 return h.hexdigest(),inputs
assert provenance((base/'source/tools/build_native.py').read_text(),True)[0]==(base/'network-source-sha256.txt').read_text().strip()
digest,inputs=provenance((ROOT/'tools/build_native.py').read_text(),False)
assert digest==(n/'network-source-sha256.txt').read_text().strip()
changed=[str(p.relative_to(ROOT)) for p in inputs if not (base/'source'/p.relative_to(ROOT)).exists() or p.read_bytes()!=(base/'source'/p.relative_to(ROOT)).read_bytes()]
assert set(changed)==set('include/joust7800_native146_ram_layout.h include/joust7800_native_ram_layout.h tools/build_native.py tools/native_background_init_avr.S tools/native_background_init_codegen.py'.split()),changed
rom=ROOT/'default/JOUST78.UZE';image=rom.read_bytes();rom_sha=sha(rom)
assert len(image)==187904 and image[61952:]==(base/'JOUST78.UZE').read_bytes()[61952:]
program=0;offset=0
for line in (n/'JOUST78.hex').read_text().splitlines():
 r=bytes.fromhex(line[1:]);count=r[0];address=int.from_bytes(r[1:3],'big')
 if r[3]==4:offset=int.from_bytes(r[4:6],'big')<<16
 if r[3]==0:assert image[512+offset+address:512+offset+address+count]==r[4:4+count];program+=count
assert program==61272 and all(v==255 for v in image[512+program:61952])
assert all(s in (n/'sram_budget.txt').read_text() for s in ('Fixed SRAM: 1935','RAM tiles: 62','Stack space: 177','Required stack reserve: 176'))
assert '147' in (n/'kernel/joust_network_compat.h').read_text()
def nm(path,sizes=False):
 return {v[-1]:int(v[1 if sizes else 0],16) for line in subprocess.check_output(['avr-nm',*(['-S'] if sizes else ['-n']),str(path)],text=True).splitlines() if len(v:=line.split())==(4 if sizes else 3)}
elf=n/'JOUST78.elf';symbols=nm(elf);sizes=nm(elf,True);old_sizes=nm(base/'JOUST78.elf',True)
assert sizes['ram']==972 and sizes['WaitVsync']==30 and sizes['UartReadChar']==38 and sizes['JoustBackgroundInitRows']==174
assert symbols['_end']==0x80104f and symbols['sprites']==symbols['ram_tiles']+62*32-152
def dis(name):return subprocess.check_output(['avr-objdump','-d',f'--start-address={symbols[name]}',f'--stop-address={symbols[name]+sizes[name]}',str(elf)],text=True)
assert len(re.findall('rcall',dis('WaitVsync')))==2
for name in ('JoustNet_Pump','JoustNet_Stop'):assert re.search(r'rcall.*<UartReadChar>',dis(name))
emulator=a.emulator.resolve();git=lambda *args:subprocess.check_output(['git','-C',str(emulator),*args],text=True).strip()
assert not git('status','--porcelain')
assert git('ls-remote','origin','HEAD').split()[0]==git('rev-parse','HEAD')==old['emulator']['commit']
assert sha(emulator/'cuzebox')==old['emulator']['binary_sha256']
def get(data,sym,name,count):return bytes(data[((sym[name]&4095)+i)&4095] for i in range(count))
def fixture(path,prefix,count_name,count):
 s=nm(path);data=path.with_suffix('.sram').read_bytes();assert len(data)==4096
 assert get(data,s,prefix+'_result',1)==b'\xa5' and get(data,s,prefix+'_error',1)==b'\0'
 assert int.from_bytes(get(data,s,count_name,2),'little')==count
 return s,data
map_unit=read(n/'map147-unit/result.json');assert map_unit['live_addresses']==972 and map_unit['removed_addresses']==66
maps=list((n/'map147-unit').glob('*.elf'));assert len(maps)==67
for path in maps:
 s,data=fixture(path,'map','map_cases',972 if path.stem=='live' else 0)
 assert get(data,s,'storage',974)==bytes([105])*974
bg=read(n/'background147-unit/background-init147-assembly.json');assert bg['cases']==1024
for part in range(4):
 s,data=fixture(n/f'background147-unit/bg{part}.elf','bg','bg_case',(part+1)*256)
 assert get(data,s,'bg_zero',1)==b'\0' and get(data,s,'CpuCarryFlag',1)==b'\xff'
 c=part*256+255;expected=bytearray()
 for i in range(974):
  v=c
  if c>=256:v+=i*73
  if c>=512:v^=(i>>8)*137
  if c>=768:v^=i>>1
  expected.append(v&255)
 for _,off,*values in rows():expected[1+off:1+off+4]=bytes(values)
 for name,addr in [('BirdPaletteAndWidthLUT',0x186),('RiderPaletteAndWidthLUT',0x2421)]:
  off=1+layout.offset(addr);expected[off:off+10]=bytes(table(name))
 expected[1+layout.offset(0x97)]=0
 assert get(data,s,'storage',974)==get(data,s,'after',974)==expected
joins={}
for kind,count in [('request',15872),('reply',10832)]:
 joins[kind]=read(n/f'join_{kind}147-assembly.json');assert joins[kind]['cases']==count
 s,data=fixture(n/f'join_{kind}_check.elf','join_'+kind,'join_'+kind+'_case',count)
 assert get(data,s,'game',980)==get(data,s,'expected_game',980)
paired=read(n/'room147/result.json');attract=read(n/'attract147/result.json');audio=read(n/'audio147/result.json');no_spi=read(n/'audio147-no-spi/result.json');parity=read(n/'ram147-parity/result.json')
assert paired['rom_sha256']==attract['rom_sha256']==parity['rom_sha256']==rom_sha
assert paired['matched_states']>=120 and paired['prediction_shared_state_unchanged'] and paired['back_quit_menu'] and paired['host_progress_preserved']
assert all(all(row) for row in paired['both_seat_reentry']) and all(paired['quit']) and all(paired['prediction_steps']) and all(paired['prediction_moving_steps']) and paired['uart_errors']==0
assert attract['two_ai_players'] and attract['wave']==20 and attract['peak_birds']>=8
assert all(attract[k] for k in ('both_players_move','p2_button_exits','timed_exit','normal_game_starts_wave1','sd_untouched','eeprom_untouched'))
assert audio['True']['backend']==1 and audio['False']['backend']==2 and audio['synth_effects_checked']==19
assert no_spi['True']['backend']==no_spi['False']['backend']==2 and no_spi['synth_effects_checked']==19
assert no_spi['True']['status']==3 and no_spi['False']['status']==1
assert all(no_spi[k]['audio_enabled'] and no_spi[k]['fallback_game_started'] for k in ('True','False'))
assert parity['updates']==384 and parity['fixtures']==96 and parity['mismatches']==0 and parity['full_surviving_physical_game_ram_compared']
assert parity['baseline_ram_bytes']==988 and parity['current_ram_bytes']==972
probes=[attract,*paired['stack_probes'],audio['True'],audio['False'],no_spi['True'],no_spi['False'],parity['stack_probes'][-1]]
for q in probes:
 assert q['stack_guard']==16 and q['stack_available']==177 and q['untouched_stack']>=16 and q['peak_stack']+q['untouched_stack']==177
assert parity['stack_probes'][0]['stack_guard']==16 and parity['stack_probes'][0]['stack_available']==193
cases='chat maxpool normal crowded dense offsets large battle landing hazards tenbirds groundbirds spawn menu priority score title attract'.split();metrics=[]
for folder,backend,names in ((n,'video',cases),(Path('/tmp/joust147-synth'),'synth',['maxpool'])):
 log=Path('/tmp/joust147-'+backend+'.log').read_text()
 for name in names:
  s=(folder/(name+'_video_check.txt')).read_text()
  assert 'bad_sync_frames=0 compositor_overruns=0' in s and 'pace_misses=0' in s and 'logic-field image-hold failures=0' in s
  assert name+' source-sprite reference: 0 mismatches' in log
  metrics.append(dict(scene=name,backend=backend,fields=int(re.search(r'frames=(\d+) bad_sync',s)[1]),prepare=int(re.search(r'prepare cycles max=(\d+)',s)[1]),compositor=int(re.search(r'elapsed_cycles=\d+\.\.(\d+)',s)[1]),stack=int(re.search(r'stack high-water=(\d+)',s)[1]),guard=int(re.search(r'untouched_guard=(\d+)',s)[1])))
 assert '62 additional sprite cells; all slots 0..61 referenced' in log
assert sum(m['fields'] for m in metrics)==9220 and min(m['guard'] for m in metrics)>=16
assert Path('/tmp/joust147-offline/JOUST78.elf').exists() and '62 RAM tiles' in Path('/tmp/joust147-offline.log').read_text()
packaging=read(n/'packaging147-result.json');assert packaging['rom_sha256']==rom_sha and packaging['byte_identical_to_legacy_packaging'] and packaging['packrom_dependency'] and not packaging['separate_runtime_data_required']
assert (n/'JOUST-DATA.bin').read_bytes()==image[61952:] and 'dependency=native/JOUST-DATA.bin' in (n/'gameinfo.properties').read_text()
peak=max([m['stack'] for m in metrics]+[q['peak_stack'] for q in probes]);untouched=min([m['guard'] for m in metrics]+[q['untouched_stack'] for q in probes]);assert peak==145 and untouched==32
assert not dest.exists(),dest
dest.mkdir()
def copy(path,rel):
 target=dest/rel;target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(path,target)
for path in (rom,elf,n/'JOUST78.hex',n/'JOUST78.map',n/'size.txt',n/'sram_budget.txt',n/'video_config.h',n/'network-source-sha256.txt',n/'maxpool_preview.png',n/'attract_preview.png',n/'packrom.log',n/'gameinfo.properties',n/'JOUST-DATA.bin',n/'packaging147-result.json'):copy(path,path.name)
for name in ('build','video','attract','room','synth','audio','bg','join-request','join-reply','map','parity','no-spi','offline','packaging'):copy(Path('/tmp/joust147-'+name+'.log'),name+'.log')
copy(n/'iteration276-verification.json','baseline146-verification.json');copy(base/'cuex-build.log','cuex-build.log')
for folder in ('room147','attract147','audio147','audio147-no-spi','ram147-parity'):
 copy(n/folder/'result.json',folder+'-result.json')
 for scopes in (n/folder).glob('*/synth-scopes.json'):copy(scopes,folder+'-'+scopes.parent.name+'-synth-scopes.json')
copy(n/'ram147-parity/states.bin','parity-input-states.bin')
for folder in ('background147-unit','map147-unit'):
 for path in (n/folder).iterdir():
  if path.is_file():copy(path,Path(folder)/path.name)
for kind in ('request','reply'):
 for suffix in ('.elf','.hex','.sram'):copy(n/('join_'+kind+'_check'+suffix),'join_'+kind+'_check'+suffix)
 for name in ('join_'+kind+'147-assembly.json','join_'+kind+'_reference.c'):copy(n/name,name)
for folder,prefix in ((n,'kernel'),(Path('/tmp/joust147-synth'),'synth-kernel')):
 for path in (folder/'kernel').rglob('*'):
  if path.is_file():copy(path,Path(prefix)/path.relative_to(folder/'kernel'))
for name in cases:copy(n/(name+'_video_check.txt'),Path('video')/(name+'_video_check.txt'))
copy(Path('/tmp/joust147-synth/maxpool_video_check.txt'),'synth-maxpool-video.txt')
for path in sorted(set(inputs)|{ROOT/'AGENTS.md',ROOT/'HANDOFF.md',ROOT/'README.md',ROOT/'default/Makefile',*ROOT.glob('tools/*147*.py'),*ROOT.glob('tests/*147*.c'),ROOT/'tools/joust_ram_layout.py',ROOT/'docs/iteration_277_62_ram_tiles.md',ROOT/'docs/reference/native147_removed_ram.json',ROOT/'tests/native_video_headless.c',ROOT/'docs/reference/native_background_init.c.txt',ROOT/'tests/native_net_join_request145_avr.c',ROOT/'tests/native_net_join_reply145_avr.c'}):copy(path,Path('source')/path.relative_to(ROOT))
copy(ROOT/'default/audio-complete/JOUST.SFX','audio/JOUST.SFX')
limit=read(n/'score_value123-service-limitation.json');assert not limit['authenticated_scores_verified']
copy(n/'score_value123-service-limitation.json','score-service-limitation.json')
assert not any(p.suffix.lower() in ('.key','.crt','.pem','.p12','.pfx','.zip') for p in dest.rglob('*') if p.is_file())
report=dict(build=147,published=False,rom_sha256=rom_sha,program_bytes=program,flash_free=61440-program,flash_saved_this_build=old['program_bytes']-program,ram_tiles=62,fixed_sram=1935,stack_available=177,required_stack_reserve=176,required_test_guard=16,game_state_bytes=972,room_payload_bytes=975,room_wire_bytes=976,room_padding_bytes=1,room_chunks=61,ram_saved_this_build=16,all_timer_and_flag_widths_unchanged=True,peak_stack=peak,minimum_untouched_stack=untouched,emulator=old['emulator'],baseline146_archive_verified=True,baseline146_sha256=old['rom_sha256'],source_provenance_verified=True,changed_production_inputs=changed,symbol_changes={k:(old_sizes[k],sizes[k]) for k in sizes.keys()&old_sizes.keys() if old_sizes[k]!=sizes[k]},map_unit=map_unit,background_unit=bg,join_units=joins,packaging=packaging,private_kernel_unchanged=True,shared_kernel_hashes_unchanged=old['shared_kernel_hashes_unchanged'],shared_firmware_edited=False,paired=paired,attract=attract,audio=audio,no_spi_audio=no_spi,native_parity=parity,metrics=metrics,video_fields=sum(m['fields'] for m in metrics),worst_prepare=max(m['prepare'] for m in metrics),worst_compositor=max(m['compositor'] for m in metrics),full_pool_source_pixel_verified=True,appended_audio_and_scores_unchanged=True,offline_build_passed=True,score_service_limitation=limit,live_tls_current_build_not_retested=True,hardware_tested=False)
report['evidence_sha256']={str(p.relative_to(dest)):sha(p) for p in sorted(dest.rglob('*')) if p.is_file()}
(n/'iteration277-verification.json').write_text(json.dumps(report,indent=2)+'\n')
print(json.dumps({k:report[k] for k in ('rom_sha256','flash_free','video_fields','worst_prepare','worst_compositor','peak_stack','minimum_untouched_stack')},indent=2))
