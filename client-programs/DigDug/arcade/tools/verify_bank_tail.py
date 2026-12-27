#!/usr/bin/env python3
"""Check title/fruit tables in bank tails against the prior linked ELF."""
import argparse,hashlib,json,subprocess,tempfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[2]
p=argparse.ArgumentParser(description=__doc__)
p.add_argument('--elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k.elf')
p.add_argument('--baseline-elf',type=Path,default=ROOT/'arcade/game-128k/DIGDUG-arcade-128k-iter91.elf');a=p.parse_args()
def read(elf):
 entries={}
 for line in subprocess.check_output(['avr-nm','-S',str(elf)],text=True).splitlines():
  parts=line.split()
  if len(parts)==4:
   name=parts[3];assert name not in entries,('duplicate linked symbol',name)
   entries[name]=(int(parts[0],16),int(parts[1],16))
  elif len(parts)==3:entries[parts[2]]=(int(parts[0],16),0)
 with tempfile.TemporaryDirectory() as t:
  path=Path(t)/'flash.bin';subprocess.run(['avr-objcopy','-O','binary','-R','.eeprom',str(elf),str(path)],check=True);data=path.read_bytes()
 return entries,data
old,previous=read(a.baseline_elf);symbols,flash=read(a.elf)
groups={
 'arcade_game_tiles':('arcade_round_tunnels','arcade_round_label'),
 'arcade_title_tiles':('arcade_round_rocks','arcade_round_monsters','arcade_fire_probability'),
 'arcade_tutorial_tiles':('arcade_tile_codes','arcade_fruit_table','arcade_center_shaft','arcade_hud_labels','arcade_deflate_times'),
}
checks=[];total=0
for bank,tables in groups.items():
 base,size=symbols[bank];prior,old_size=old[bank];assert base%512==256 and size==old_size
 assert flash[base:base+size]==previous[prior:prior+size],bank
 occupied=set()
 for name in tables:
  at,length=symbols[name];before,old_length=old[name]
  assert length==old_length and base-256<=at and at+length<=base,(name,at,length,base)
  assert flash[at:at+length]==previous[before:before+length],name
  cells=set(range(at,at+length));assert not cells&occupied;occupied|=cells
  checks.append(dict(name=name,bank=bank,address=at,bytes=length,sha256=hashlib.sha256(flash[at:at+length]).hexdigest()));total+=length
 assert all(flash[n]==0 for n in set(range(base-256,base))-occupied),bank
# Sprite bitmaps/frame maps must remain identical as well as bank backgrounds.
for name in ('sprite_tiles','bonus_sprite_tiles','sprite_frames','sprite_frame_flags'):
 at,n=symbols[name];before,m=old[name];assert n==m and flash[at:at+n]==previous[before:before+m],name
assert total==757 and len(checks)==10
for name in ('ram_tiles','palette','vram','__data_start','__data_end','__bss_start','__bss_end'):
 assert symbols[name]==old[name],('SRAM layout changed',name)
# Newly reused tail bytes lie after each bitmap's declared extent and before
# the next bank prefix. They must match the prior executable exactly.
tail_checks=[];tail_bytes=0;tail_capacity=0
for bank,name in [('arcade_game_tiles','arcade_fruit_score_quads'),('arcade_title_tiles','arcade_title_runs')]:
 base,size=symbols[bank];begin=base+size;capacity=(-(256+size))%512;limit=begin+capacity
 at,n=symbols[name];before,m=old[name]
 assert n==m and begin<=at and at+n<=limit,(name,at,n,begin,limit)
 assert flash[at:at+n]==previous[before:before+m],name
 assert all(flash[i]==0 for i in set(range(begin,limit))-set(range(at,at+n)))
 tail_checks.append(dict(name=name,bank=bank,address=at,bytes=n,capacity=capacity,sha256=hashlib.sha256(flash[at:at+n]).hexdigest()))
 tail_bytes+=n;tail_capacity+=capacity
assert tail_bytes==440 and tail_capacity==672
# Every statically allocated SRAM symbol, including new rock-popup state,
# retains its baseline address and size.
assert {k:v for k,v in symbols.items() if 0x800100<=v[0]<0x810000}=={k:v for k,v in old.items() if 0x800100<=v[0]<0x810000}
assert len(previous)-len(flash)==512
def function_sizes(elf):
 result={}
 for line in subprocess.check_output(['avr-readelf','-s',str(elf)],text=True).splitlines():
  parts=line.split()
  if len(parts)==8 and parts[3]=='FUNC' and parts[6]!='UND':result[parts[7]]=int(parts[2])
 return result
functions=function_sizes(a.elf);assert functions==function_sizes(a.baseline_elf)
result=dict(passed=True,elf_sha256=hashlib.sha256(a.elf.read_bytes()).hexdigest(),baseline_elf_sha256=hashlib.sha256(a.baseline_elf.read_bytes()).hexdigest(),reused_padding_bytes=total,reserved_prefix_bytes=768,remaining_zero_padding_bytes=11,tables=checks,background_and_sprite_bytes_unchanged=True,application_bytes=len(flash),application_bytes_saved=len(previous)-len(flash),static_sram_unchanged=True)
result.update(function_sizes_unchanged=True,function_count=len(functions))
result.update(tail_tables=tail_checks,reused_tail_bytes=tail_bytes,tail_capacity_bytes=tail_capacity,remaining_zero_tail_bytes=tail_capacity-tail_bytes)
(a.elf.parent/'bank-tail-layout.json').write_text(json.dumps(result,indent=2)+'\n')
print(f'Bank tail layout: PASS (440 newly reused bytes, 232 remaining zero tail bytes; all graphics, 12 packed tables, SRAM and {len(functions)} function sizes unchanged; 512 application bytes saved)')
