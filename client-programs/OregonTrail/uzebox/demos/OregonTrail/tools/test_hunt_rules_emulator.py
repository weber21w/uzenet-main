#!/usr/bin/env python3
"""Actual packed AVR hunting ticks versus three continuous original hunts."""
import argparse,ctypes as C,hashlib,json,re,subprocess,time
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party,sample_party
from verify_hunt_spawn import Animal
from verify_hunt_hunter import Hunter
from verify_hunt_projectile import Shot
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--scenario',choices=['idle','armed','moving'],required=True);args=ap.parse_args();filename={'idle':'hunt_original.json','armed':'hunt_armed_original.json','moving':'hunt_moving_original.json'}[args.scenario];game=json.loads((ROOT/'tests/fixtures'/filename).read_text());rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['journey'];dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True);body=re.search(r'^([0-9a-f]+) <OregonHuntRun[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body;entry=int(body[1],16)//2;hunter=symbol(elf,'hunter');points=re.findall(r'^\s*([0-9a-f]+):[^\n]*lds\s+r20, 0x'+f'{hunter:04X}'+r'\b',body[0],re.M);assert len(points)==1;marker=int(points[0],16)//2;actors=symbol(elf,'animals');shot=symbol(elf,'projectile');kills=symbol(elf,'hunt_kills');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');inputs=dict(game.get('input_ticks',[(t,32)for t in game.get('fire_ticks',[])]));checked=0
 with Emulator(args.emulator,rom)as emu:
  p=sample_party();p.landmark=0;p.next_landmark=1;p.route=0;p.leg_remaining=102;p.month=p.leg_month=4;p.sound=0;p.items[2]=game['ticks'][0]['ammo'];p.phase=0;seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140)
  def keys(text):
   for ch in text:
    emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shift,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)));emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
  keys('8\r');emu.run(10);flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
  for addr in guards|{entry}:emu.command(f'BREAK SET {addr}')
  def run_to(target):
   for _ in range(500):
    emu.command('RUN_FRAMES 8')
    for _ in range(4000):
     if emu.command('GET_STATE')['paused']:break
     time.sleep(.001)
    else:raise AssertionError('hunt frame batch timeout')
    stop=emu.command('RUN_STATUS')
    if stop['break_hit']:assert stop['break_addr']==target,('unexpected hunt boundary/SPM',stop,target);return
   raise AssertionError(('hunt boundary not reached',target,checked))
  emu.write('SRAM',shift,b' ');emu.write('SRAM',key,b' ');run_to(entry);regs=emu.command('READ_REGS')['regs'];rngptr=(regs[14]|regs[15]<<8)&0xfff;resultptr=(regs[12]|regs[13]<<8)&0xfff
  # The only game-state injection after stage setup is this labeled initial
  # hunt seed. Subsequent writes supply logical accepted keys, never game state.
  emu.write('SRAM',rngptr,bytes.fromhex(game['seed']['state']));emu.command(f'BREAK CLEAR {entry}');emu.command(f'BREAK SET {marker}')
  for t in game['ticks']:
   run_to(marker);raw=bytes.fromhex(t['actor_state_edf7_ee3d']);u=lambda a,i=0:raw[a-0xedf7+i];word=lambda a,i=0:int.from_bytes(bytes((u(a,i),u(a+2,i))),'little',signed=True)
   try:
    assert emu.read('SRAM',rngptr,6).hex()==t['rng'],('RNG',emu.read('SRAM',rngptr,6).hex(),t['rng']);nums=emu.read('SRAM',resultptr,4);assert [int.from_bytes(nums[:2],'little'),int.from_bytes(nums[2:],'little'),emu.read('SRAM',kills,1)[0]]==[t['ammo'],t['score'],u(0xedfa)]
    h=Hunter.from_buffer_copy(emu.read('SRAM',hunter,C.sizeof(Hunter)));assert (h.x,h.y,h.aim,h.turns,h.turn,h.walking,h.period,h.poll_count,h.move_count,h.phase,h.escape)==(int.from_bytes(raw[6:8],'little'),int.from_bytes(raw[8:10],'little'),u(0xee05),u(0xee06),C.c_int8(u(0xee07)).value,int(bool(u(0xee08)&128)),u(0xee09),u(0xee0a),u(0xee0b),u(0xee0c),u(0xedf8)),('hunter',bytes(h).hex())
    a=(Animal*2).from_buffer_copy(emu.read('SRAM',actors,C.sizeof(Animal)*2))
    for i,x in enumerate(a):
     assert (bool(x.active),x.move_countdown if x.active else x.retry_countdown)==(u(0xee0d,i)<128,u(0xee2d,i)),('actor countdown',i)
     if x.active:assert (x.species,x.x,x.y,x.dx,x.dy,x.frame,x.move_period,x.flip)==(u(0xee0d,i),word(0xee0f,i),word(0xee13,i),word(0xee1f,i),word(0xee23,i),u(0xee29,i),u(0xee27,i),u(0xee2b,i)>>7),('actor',i)
    s=Shot.from_buffer_copy(emu.read('SRAM',shot,C.sizeof(Shot)));assert s.active==u(0xedf7)>>7
    if s.active:assert(s.x,s.y,s.direction)==(int.from_bytes(raw[0x41:0x43],'little',signed=True),int.from_bytes(raw[0x43:0x45],'little',signed=True),u(0xee3c))
   except AssertionError as e:raise AssertionError((args.scenario,t['tick'],e))from e
   # Same accepted key at the source poll, independently of display fields.
   emu.command('WRITE_REG 24 '+str(inputs.get(t['tick'],0)));emu.command(f'BREAK CLEAR {marker}');emu.command('STEP_INTO')
   for _ in range(1000):
    if emu.command('GET_STATE')['paused']:break
    time.sleep(.001)
   else:raise AssertionError('step timeout')
   emu.command(f'BREAK SET {marker}');checked+=1
   if checked%500==0:print(args.scenario,'matched',checked,'ticks',flush=True)
  emu.command(f'BREAK CLEAR {marker}');emu.flash_guard_addresses=guards;emu.wait(lambda:emu.read('SRAM',programs.party['journey']+Party.phase.offset,1)==b'\5',step=1,frames=100);assert emu.read('SRAM',rngptr,6).hex()==game['exit']['state'].lower();q=Party.from_buffer_copy(emu.read('SRAM',programs.party['journey'],C.sizeof(Party)));assert q.items[2]==game['ticks'][-1]['ammo']and q.hunt_raw_score==game['ticks'][-1]['score'];assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture=filename,fixture_sha256=hashlib.sha256((ROOT/'tests/fixtures'/filename).read_bytes()).hexdigest(),ticks=checked,bullets_left=q.items[2],raw_meat=q.hunt_raw_score,programming_or_spm_hits=0,flash_bytes_unchanged=65536,eeprom_bytes_unchanged=2048,scope='Actual packed AVR run: one initial hunt RNG seed, then only source accepted logical input events at the control boundary. No later gameplay/RNG corrections. Every pre-tick hunter/actor/shot/ammo/meat/kill/RNG state and final result match. Display-field key delivery, seed-clock phase and variable original raster timing are accepted platform approximations; this does not claim wall-clock input equivalence.');(ROOT/'tests/results'/('hunt_rules_emulator-'+args.scenario+'.json')).write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
