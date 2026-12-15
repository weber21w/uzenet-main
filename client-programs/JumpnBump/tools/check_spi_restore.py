"""Build 57 restores the full build-55 program, apart from release metadata."""
from pathlib import Path
import hashlib,json,subprocess
root=Path(__file__).resolve().parents[1];out=root/'tests/build/spi57-restore';out.mkdir(parents=True,exist_ok=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest()
def symbols(p):
 return {a[2]:int(a[0],16) for line in subprocess.check_output(['avr-nm',str(p)],text=True).splitlines() if len(a:=line.split())==3}
old=root/'tests/build/spi56-reference55';current=root/'default'
assert sha(old/'JUMPNBMP.UZE')=='f902eb7b372e99d5080d58335708262286b1d84160d894b61e5f53dbf49d36e9'
flash=[];syms=[]
for name,folder in [('before',old),('after',current)]:
 elf=folder/'JumpnBump.elf';binary=out/(name+'.bin')
 subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(binary)],check=True)
 flash.append(binary.read_bytes());syms.append(symbols(elf))
assert len(flash[0])==len(flash[1])
address=syms[0]['jnb_release_metadata'];assert address==syms[1]['jnb_release_metadata']
assert flash[0][address:address+16]==flash[1][address:address+16]==b'UZROMID1JNBBOT01'
assert int.from_bytes(flash[0][address+16:address+20],'little')==55
assert int.from_bytes(flash[1][address+16:address+20],'little')==57
adjusted=bytearray(flash[1]);adjusted[address+16:address+20]=flash[0][address+16:address+20]
assert bytes(adjusted)==flash[0], 'Executable or data differs from the previous 17-cycle build'
old_rom=(old/'JUMPNBMP.UZE').read_bytes();new_rom=(current/'JUMPNBMP.UZE').read_bytes()
assert new_rom[512:512+len(flash[1])]==flash[1]
assert old_rom[512+len(flash[0]):]==new_rom[512+len(flash[1]):], 'SD/audio bundle changed'
assert 'JnbBytePacedSpiBulk' not in syms[1]
unit=[]
for banks in [2,64]:
 for irq in [False,True]:
  name=f'spi57-unit{banks}{"-irq" if irq else ""}'
  d=json.loads((root/'tests/build'/name/'results.json').read_text())
  assert d['passed'] and d['cases']==7304 and d['minimum_data_write_period']==17 and d['minimum_final_hold']>=17
  assert d['minimum_read_delay']==17 and d['interrupts']==irq
  unit.append({'path':'tests/build/'+name,**d})
assert '17-clock hardware floor' in (root/'tests/build/spi57-reject16.log').read_text()
audit=json.loads((root/'tests/build/assembly57-audit/results.json').read_text())
assert audit['passed'] and audit['production_c_compile_commands']==0 and audit['candidate_rom_sha256']==sha(current/'JUMPNBMP.UZE')
report={'build':57,'rom_sha256':sha(current/'JUMPNBMP.UZE'),'withdraws_build':56,'minimum_spi_write_spacing_clocks':17,'minimum_spi_final_hold_clocks':17,'program_byte_identical_to_build55_except_release_metadata':True,'sd_audio_bundle_byte_identical_to_build55':True,'flash_bytes':len(flash[1]),'static_sram_bytes':3871,'candidate_spi_cases':29216,'spi_units':unit,'sixteen_clock_variant_rejected_by_regression_guard':True,'production_link_audit':audit,'published':False,'public_build':32,'validation_scope':'Instruction/data equivalence to build 55, linked timing/memory checks, actual AVR/SPI byte/ABI/guard tests including real Timer1 ISRs. This is emulator validation, not physical hardware certification. Build-56 emulator speed claims do not establish hardware suitability.'}
(root/'tests/spi_hardware_restore.json').write_text(json.dumps(report,indent=2)+'\n')
print('PASS full build-55 executable/data and SD bundle restored (release identity updated), 29216 SPI cases, enforced 17-clock hardware floor:',report['rom_sha256'])
