#!/usr/bin/env python3
"""Ahead-of-time hot BASIC blocks for the isolated timing probe, not gameplay.

Literal ROM instruction operands eliminate fetch/dispatch overhead. Every cold
target still uses the full interpreter. CHRGET's self-modified pointer remains
a runtime zero-page read. The original cycles and 6502 register semantics stay.
"""
import argparse,collections,csv,hashlib,io,json,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',type=Path,default=ROOT.parent/'MegaPackICOM/Shadowgate/default/pass52/vendor');ap.add_argument('--hot',type=int,default=300);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();folder=ROOT/'tests/build/tas-replay/raft-work-probe70';counts=collections.Counter();visited=set()
 with zipfile.ZipFile(folder/'snapshots.zip') as z:
  template=z.read('raft/0001_1070.bin')
  for name in z.namelist():
   if not name.startswith('raft_cpu/'):continue
   for row in csv.DictReader(io.StringIO(z.read(name).decode()),delimiter='\t'):
    pc=int(row['pc'],16);visited.add(pc);counts[pc]+=int(row['cycles'])*int(row['count'])
 def byte(a):return rom[a-0xc000] if a>=0xc000 else template[a]
 def decoded(pc):return MPU.disassemble[byte(pc)]
 def allowed(pc):return (pc>=0xd000 or 0xb1<=pc<=0xc8) and pc!=0xd805 and not 0xe05b<=pc<0xe07d and decoded(pc)[0] not in ('???','BRK','RTI')
 selected={pc for pc,n in counts.most_common(args.hot) if allowed(pc)}
 # Complete short runs around hot instructions, preserving direct block edges.
 for pc in list(selected):
  address=pc
  for _ in range(4):
   name,mode=decoded(address);address+=1 if mode in ('imp','acc') else 3 if mode in ('abs','abx','aby','ind') else 2
   if address not in visited or not allowed(address) or name in ('JMP','RTS'):break
   selected.add(address)
 selected.update(pc for pc in visited if 0xb1<=pc<=0xc8 and allowed(pc))
 def target(address):return 'goto jit_%04x;'%address if address in selected else 'RPC=0x%04xu;continue;'%address
 branches={'BCC':'!(PFLAGS&PFLAG_C)','BCS':'PFLAGS&PFLAG_C','BEQ':'!Z_FLAG','BNE':'Z_FLAG','BMI':'N_FLAG&128u','BPL':'!(N_FLAG&128u)','BVC':'!(PFLAGS&PFLAG_V)','BVS':'PFLAGS&PFLAG_V'}
 def literal(pc,offset):return 'zp_ram[0x%02x]'%(pc+offset) if pc<256 and pc+offset in (0xb8,0xb9) else '0x%02xu'%byte(pc+offset)
 blocks=[]
 for pc in sorted(selected):
  opcode=byte(pc);name,mode=decoded(pc);size=1 if mode in ('imp','acc') else 3 if mode in ('abs','abx','aby','ind') else 2;next_pc=pc+size;cycles=MPU.cycletime[opcode];code=[]
  if name in branches:
   offset=byte(pc+1);dest=(next_pc+(offset if offset<128 else offset-256))&65535
   code=[f'current_cycle+=2u;if({branches[name]}){{current_cycle+={1+int(next_pc>>8!=dest>>8)}u;{target(dest)}}}',target(next_pc)]
  else:
   code.append(f'current_cycle+={6 if name=="JMP" and mode=="ind" else cycles}u;')
   address=None;value=None
   lo=literal(pc,1) if size>1 else None;hi=literal(pc,2) if size>2 else None
   if mode=='imm':value=lo
   elif mode=='acc':value='RA'
   elif mode in ('zpg','zpx','zpy'):
    address=lo if mode=='zpg' else f'(u8)({lo}+R'+('X' if mode=='zpx' else 'Y')+')';value=f'zp_ram[{address}]'
   elif mode in ('abs','abx','aby','ind'):
    base=f'((u16){lo}|((u16){hi}<<8))'
    if name not in ('JSR','JMP') or mode!='abs':code.append(f'u16 jit_base={base};')
    address='jit_base'
    if mode in ('abx','aby'):
     index='RX' if mode=='abx' else 'RY';code.append(f'u16 jit_address=(u16)(jit_base+{index});');address='jit_address'
     if MPU.extracycles[opcode]:code.append(f'current_cycle+=((jit_base&255u)+{index}>255u);')
    value=f'read_byte({address})'
   elif mode in ('inx','iny'):
    zp=lo if mode=='iny' else f'(u8)({lo}+RX)';code.append(f'u8 jit_zp={zp};u16 jit_base=(u16)zp_ram[jit_zp]|((u16)zp_ram[(u8)(jit_zp+1u)]<<8);')
    address='jit_base'
    if mode=='iny':
     code.append('u16 jit_address=(u16)(jit_base+RY);');address='jit_address'
     if MPU.extracycles[opcode]:code.append('current_cycle+=((jit_base&255u)+RY>255u);')
    value=f'read_byte({address})'
   def write(value):return f'zp_ram[{address}]={value};' if mode in ('zpg','zpx','zpy') else f'write_byte({address},{value});'
   if name in ('LDA','LDX','LDY'):
    reg={'LDA':'RA','LDX':'RX','LDY':'RY'}[name];code.append(f'{reg}={value};N_FLAG=Z_FLAG={reg};')
   elif name in ('STA','STX','STY'):code.append(write({'STA':'RA','STX':'RX','STY':'RY'}[name]))
   elif name in ('TAX','TAY','TXA','TYA','TSX','TXS'):
    dest,src={'TAX':('RX','RA'),'TAY':('RY','RA'),'TXA':('RA','RX'),'TYA':('RA','RY'),'TSX':('RX','RSP'),'TXS':('RSP','RX')}[name];code.append(f'{dest}={src};'+('' if name=='TXS' else f'N_FLAG=Z_FLAG={dest};'))
   elif name in ('INX','DEX','INY','DEY'):
    reg='RX' if name[-1]=='X' else 'RY';code.append(f'{reg}'+('++;' if name.startswith('IN') else '--;')+f'N_FLAG=Z_FLAG={reg};')
   elif name in ('INC','DEC'):
    code.append(f'u8 jit_value=(u8)({value}'+('+' if name=='INC' else '-')+'1u);N_FLAG=Z_FLAG=jit_value;');code.append(write('jit_value'))
   elif name in ('AND','ORA','EOR'):
    code.append('RA'+{'AND':'&=','ORA':'|=','EOR':'^='}[name]+value+';N_FLAG=Z_FLAG=RA;')
   elif name in ('CMP','CPX','CPY'):
    reg={'CMP':'RA','CPX':'RX','CPY':'RY'}[name];code.append(f'u8 jit_value={value};N_FLAG=Z_FLAG=(u8)({reg}-jit_value);PFLAGS=(PFLAGS&~PFLAG_C)|({reg}>=jit_value);')
   elif name in ('ADC','SBC'):code.append(f'cpu_do_{name.lower()}_op(&RA,{value},&N_FLAG,&Z_FLAG,&PFLAGS);')
   elif name=='BIT':code.append(f'u8 jit_value={value};N_FLAG=jit_value;Z_FLAG=RA&jit_value;PFLAGS=(PFLAGS&~PFLAG_V)|(jit_value&PFLAG_V);')
   elif name in ('ASL','LSR','ROL','ROR'):
    code.append(f'u8 jit_value={value};'+('u8 jit_carry=PFLAGS&PFLAG_C;' if name in ('ROL','ROR') else ''))
    if name in ('ASL','ROL'):
     code.append('PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value>>7);jit_value=(u8)(jit_value<<1)'+('|jit_carry;' if name=='ROL' else ';'))
    else:code.append('PFLAGS=(PFLAGS&~PFLAG_C)|(jit_value&1u);jit_value=(jit_value>>1)'+('|(jit_carry?128u:0u);' if name=='ROR' else ';'))
    code.append('N_FLAG=Z_FLAG=jit_value;');code.append('RA=jit_value;' if mode=='acc' else write('jit_value'))
   elif name in ('CLC','SEC','CLD','SED','CLI','SEI','CLV'):
    flag={'CLC':'C','SEC':'C','CLD':'D','SED':'D','CLI':'I','SEI':'I','CLV':'V'}[name];code.append('PFLAGS'+('|=' if name in ('SEC','SED','SEI') else '&=(u8)~')+f'PFLAG_{flag};')
   elif name=='PHA':code.append('push_byte(RA);')
   elif name=='PLA':code.append('RA=pop_byte;N_FLAG=Z_FLAG=RA;')
   elif name=='PHP':code.append('PFLAGS=(PFLAGS&~PFLAG_N)|(N_FLAG&128u);PFLAGS=Z_FLAG?(PFLAGS&~PFLAG_Z):(PFLAGS|PFLAG_Z);push_byte(PFLAGS|0x30u);')
   elif name=='PLP':code.append('N_FLAG=PFLAGS=pop_byte&0xcfu;Z_FLAG=!(PFLAGS&PFLAG_Z);')
   elif name=='JSR':
    code.append(f'push_byte(0x{(pc+2)>>8:02x}u);push_byte(0x{(pc+2)&255:02x}u);');code.append(target(byte(pc+1)|byte(pc+2)<<8))
   elif name=='RTS':code.append('u8 jit_low=pop_byte;RPC=(u16)(jit_low|((u16)pop_byte<<8));RPC++;continue;')
   elif name=='JMP':
    code.append('RPC=read_byte(jit_base)|((u16)read_byte((u16)(jit_base+1u))<<8);continue;' if mode=='ind' else target(byte(pc+1)|byte(pc+2)<<8))
   elif name!='NOP':raise ValueError((hex(pc),name,mode))
   if name not in ('JSR','RTS','JMP'):code.append(target(next_pc))
  blocks.append(f'jit_{pc:04x}:{{ /* {name} {mode} */\n'+ '\n'.join(code)+'\n}')
 # Dispatch at block entries, allowing the C compiler to combine constant
 # cycles/flags inside a block. Any other cold entry executes normally until
 # its next compiled block; correctness does not depend on profile coverage.
 following={}
 for pc in selected:
  name,mode=decoded(pc);size=1 if mode in ('imp','acc') else 3 if mode in ('abs','abx','aby','ind') else 2
  following[pc+size]=(pc,name)
 entries={pc for pc in selected if pc not in following or following[pc][1] in ('JSR','JMP','RTS')}
 for pc in visited:
  name,mode=decoded(pc)
  if name in branches:
   off=byte(pc+1);dest=(pc+2+(off if off<128 else off-256))&65535
   if dest in selected:entries.add(dest)
  elif name in ('JSR','JMP') and mode=='abs':
   dest=byte(pc+1)|byte(pc+2)<<8
   if dest in selected:entries.add(dest)
 dispatch='switch(RPC){\n'+'\n'.join(f'case 0x{pc:04x}:goto jit_{pc:04x};' for pc in sorted(entries))+'\n}\n'
 out=ROOT/'data/generated/raft/clock_probe_jit';Path(str(out)+'_dispatch.inc').write_text(dispatch);Path(str(out)+'_blocks.inc').write_text('\n'.join(blocks)+'\n')
 Path(str(out)+'_manifest.json').write_text(json.dumps({'engineering_only':True,'original_rom_sha256':hashlib.sha256(rom).hexdigest(),'profile_snapshots_sha256':hashlib.sha256((folder/'snapshots.zip').read_bytes()).hexdigest(),'selected_instruction_pcs':len(selected),'dispatch_entries':len(entries),'profile_cycle_fraction':sum(counts[pc] for pc in selected)/sum(counts.values()),'cold_targets':'Full original interpreter fallback'},indent=2)+'\n');print('Probe AOT:',len(selected),'instruction PCs,',len(entries),'block entries')
if __name__=='__main__':main()
