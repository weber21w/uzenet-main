#!/usr/bin/env python3
"""Exercise quiet/loss missed landings, frozen glide and live Control-S."""
import argparse,ctypes as C,hashlib,json,subprocess,tempfile
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from party_wire import Party,Raft,sample_party
from compare_tas_gameplay import seed
from verify_party_raft import Loss
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);args=ap.parse_args()
 rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft'];address=programs.party['raft'];view_address=symbol(elf,'oregon_raft_view');raft_address=symbol(elf,'oregon_raft')
 work_address=symbol(elf,'work_state');key=symbol(elf,'bufferedKey');shift=symbol(elf,'bufferedKeyShifted');modifiers=symbol(elf,'modifiers');cases=[]
 with tempfile.TemporaryDirectory() as d:
  so=Path(d)/'rules.so';subprocess.run(['cc','-shared','-fPIC',*[str(ROOT/n) for n in ('raft_game.c','oregon_float.c','oregon_random.c')],'-o',str(so)],check=True)
  lib=C.CDLL(str(so));lib.OregonRaftTick.argtypes=[C.POINTER(Raft),C.POINTER(Party),C.c_int8];lib.OregonRaftApplyLoss.argtypes=[C.POINTER(Party),C.c_uint8,C.POINTER(Loss)]
  for stocked in (False,True):
   with Emulator(args.emulator,rom) as emu:
    seed(emu,sample_party());emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
    view=lambda:emu.read('SRAM',view_address,1)[0] if programs.active(emu,'raft') else 0
    read=lambda:Party.from_buffer_copy(emu.read('SRAM',address,C.sizeof(Party)))
    emu.wait(lambda:view()==1);emu.press(8);emu.wait(lambda:view()==3)
    def control_s():
     expected=read().sound^1
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1)
     emu.write('SRAM',modifiers,b'\2');emu.write('SRAM',shift,b'S');emu.write('SRAM',key,b's')
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1);emu.write('SRAM',modifiers,b'\0')
     # The VSYNC latch acknowledges the driver before foreground processing.
     emu.wait(lambda:read().sound==expected,step=1,frames=12)
    control_s();assert read().sound==0;control_s();assert read().sound==1;control_s();assert read().sound==0
    emu.press(8);emu.wait(lambda:view()==10);emu.press(8);emu.wait(lambda:view()==4,step=1)
    # Explicit source-boundary checkpoint to test the two terminal branches;
    # complete original FLOAT logical runs are independently checked natively.
    p=read();p.items[:]=[1]*7 if stocked else [0]*7;p.random_ready=1;p.random_state[:]=bytes.fromhex('7e344ba652')
    r=Raft.from_buffer_copy(emu.read('SRAM',raft_address,C.sizeof(Raft)));r.tick=225;r.position=16;r.direction=0;r.rock_active[:]=[0,0];r.visible=1
    expected=Party.from_buffer_copy(bytes(p));expected_r=Raft.from_buffer_copy(bytes(r));loss=Loss()
    lib.OregonRaftTick(C.byref(expected_r),C.byref(expected),0);lib.OregonRaftApplyLoss(C.byref(expected),2,C.byref(loss));has_loss=any(loss.items)
    assert has_loss==stocked
    work_flags=int.from_bytes(emu.read('SRAM',work_address,2),'little');emu.write('SRAM',address,bytes(p));emu.write('SRAM',raft_address,bytes(r));flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048)
    emu.wait(lambda:view() in (5,13),step=1,frames=100)
    assert (view()==5)==has_loss,'missed-landing dialog condition differs'
    after_flags=int.from_bytes(emu.read('SRAM',work_address,2),'little');assert after_flags&128==work_flags&128,'missed landing invented H1 allocation';assert bool(after_flags&256)==has_loss
    if has_loss:emu.screenshot(ROOT/'tests/results/raft_missed_loss.png');emu.press(8)
    positions=[]
    for _ in range(100):
     if view()==12:break
     if view()==13:
      q=Raft.from_buffer_copy(emu.read('SRAM',raft_address,C.sizeof(Raft)))
      if not positions or q.position!=positions[-1]:positions.append(q.position)
      assert q.tick==226 and list(q.rock_x)==list(expected_r.rock_x) and list(q.rock_y)==list(expected_r.rock_y)
     emu.run(1)
    else:raise AssertionError('glide did not reach Oregon')
    assert positions==[16,17],positions
    expected.phase=2;expected.landmark=expected.next_landmark=17;expected.leg_remaining=0
    assert bytes(read())==bytes(expected),(bytes(read()).hex(),bytes(expected).hex())
    assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
    cases.append({'stocked':stocked,'loss_dialog':has_loss,'glide_positions':positions,'full_party_and_rng_match':True,'source_H1_and_text_array_flags_match':True,'flash_and_eeprom_unchanged':True})
 report={'status':'PASS','rom_sha256':hashlib.sha256(rom.read_bytes()).hexdigest(),'sd_input_files':['OREGON85.UZE'],'live_control_s':True,'cases':cases,'scope':'Actual AVR terminal branches from labeled tick225 checkpoints; native original-replay and HGR fixtures provide separate reference evidence'}
 (ROOT/'tests/results/raft_missed_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
