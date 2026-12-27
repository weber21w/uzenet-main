#!/usr/bin/env python3
"""Read actual score-page numeric draw calls and terminal saved scores on AVR."""
import argparse,binascii,ctypes as C,gzip,hashlib,json,re,subprocess,time
from PIL import Image
from pathlib import Path
from emulator_session import Emulator,ReleasePrograms,symbol
from compare_tas_gameplay import seed
from party_wire import Party,sample_party
from build_runtime_blob import extract_array
ROOT=Path(__file__).resolve().parents[1]

def main():
 ap=argparse.ArgumentParser();ap.add_argument('--emulator',required=True);ap.add_argument('--style-output',type=Path);ap.add_argument('--occupation',action='append',type=int,choices=(1,2,3));args=ap.parse_args();rom=ROOT/'default/OREGON85.UZE';programs=ReleasePrograms(ROOT);elf=programs.elf['raft'];dis=subprocess.check_output(['avr-objdump','-d',str(elf)],text=True);body=re.search(r'^\w+ <number[^>]*>:\n.*?(?=\n\n)',dis,re.M|re.S);assert body
 marker=int(body[0].split()[0],16)//2;view_addr=symbol(elf,'oregon_raft_view');score_view=symbol(programs.elf['menu'],'oregon_score_view');fixture=ROOT/'tests/fixtures/score_rules_original.json.gz';f=json.loads(gzip.decompress(fixture.read_bytes()));cases=[];captured_styles={}
 def stop(emu):
  emu.command('RUN_FRAMES 8')
  for _ in range(2000):
   if emu.command('GET_STATE')['paused']:return emu.command('RUN_STATUS')
   time.sleep(.002)
  raise AssertionError('debugger did not pause')
 def step(emu):
  emu.command('STEP_INTO')
  for _ in range(1000):
   if emu.command('GET_STATE')['paused']:return
   time.sleep(.001)
  raise AssertionError('debugger did not step')
 for occupation in args.occupation or (1,2,3):
  e=next(e for e in f['cases']if (e['original']if occupation==1 else e['input']['occupation']==occupation and e['input']['half_ox']and e['input']['population']==5 and e['input']['health']==(70 if occupation==2 else 0)and e['input']['money']==100));q=e['input']
  with Emulator(args.emulator,rom)as emu:
   p=sample_party();p.occupation=occupation;p.items[:]=q['items'];p.money=q['money'];p.health=q['health'];p.health_frac=q['health_frac'];p.alive=(1<<q['population'])-1;p.simulation_flags=int(q['half_ox']);p.landmark=p.next_landmark=17;p.leg_remaining=0;p.sound=0;seed(emu,p);emu.wait(lambda:programs.active(emu,'journey',consumed=True));emu.run(140);emu.press(8)
   view=lambda:emu.read('SRAM',view_addr,1)[0]if programs.active(emu,'raft')else 0
   def style_capture(name):
    if args.style_output and occupation==1:
     args.style_output.mkdir(parents=True,exist_ok=True);emu.run(8)
     for _ in range(3 if name=='win_top_ten'else 1):
      emu.screenshot(args.style_output/(name+'.png'))
      assert Image.open(args.style_output/(name+'.png')).convert('RGB').getbbox(),('black style capture',name)
      if name=='win_top_ten':emu.run(1)
     (args.style_output/(name+'.hgr')).write_bytes(emu.read('SPIRAM',0,7680))
     captured_styles[name]={suffix:hashlib.sha256((args.style_output/(name+'.'+suffix)).read_bytes()).hexdigest()for suffix in ('png','hgr')}
   emu.wait(lambda:programs.active(emu,'raft')and view()==12);style_capture('arrival');emu.press(8);emu.wait(lambda:view()==6);style_capture('congratulations')
   before=emu.read('SRAM',programs.party['raft'],C.sizeof(Party));flash=emu.read('FLASH',0,65536);eeprom=emu.read('EEPROM',0,2048);guards={0xf030//2}|{i//2 for i in range(0xf000,0x10000,2)if flash[i:i+2]in(b'\xe8\x95',b'\xf8\x95')}
   phases=[]
   for scale in ((1,)if occupation==1 else(1,occupation)):
    expected_view=7 if scale==occupation else 17
    expected_points=e['final_points']if scale==occupation else e['base_points']
    expected_total=e['score']if scale==occupation else e['base_total']
    for addr in guards|{marker}:emu.command(f'BREAK SET {addr}')
    # Fresh joypad confirmation starts each reveal. The idle check below
    # verifies the next gate waits. No party/occupation mutation is needed.
    if scale>1:
     emu.write('SRAM',symbol(elf,'bufferedKeyShifted'),b' ');emu.write('SRAM',symbol(elf,'bufferedKey'),b' ')
    else:emu.command('SET_INPUT 0 8 1')
    drawn={};total=None
    for _ in range(100):
     hit=stop(emu)
     if not hit['break_hit']:
      if view()==expected_view:break
      continue
     assert hit['break_addr']==marker,('programming/SPM during score display',hit)
     regs=emu.command('READ_REGS')['regs'];x,y=regs[24],regs[22]
     value=sum(regs[18+j]<<(8*j)for j in range(4))
     if x==35 and 30<=y<=93 and (y-30)%9==0:
      i=(y-30)//9;assert i not in drawn;drawn[i]=value;assert value==expected_points[i],(occupation,scale,i,value,expected_points[i])
     elif x==35 and y==111:total=value;assert value==expected_total
     elif not(30<=y<=93 and (y-30)%9==0 and x in(3,4)):raise AssertionError(('unexpected score number',x,y,value))
     assert emu.read('SRAM',programs.party['raft'],C.sizeof(Party))==before
     emu.command(f'BREAK CLEAR {marker}');step(emu);emu.command(f'BREAK SET {marker}')
    else:raise AssertionError('score page did not finish')
    assert [drawn[i]for i in range(8)]==expected_points and sum(drawn.values())==total
    emu.command(f'BREAK CLEAR {marker}');emu.command('CLEAR_INPUT 0');emu.run(24)
    assert view()==expected_view
    assert emu.read('SRAM',programs.party['raft'],C.sizeof(Party))==before
    assert emu.read('FLASH',0,65536)==flash and emu.read('EEPROM',0,2048)==eeprom
    if scale==occupation:style_capture('score')
    hgr=emu.read('SPIRAM',0,7680)
    phase_dir=ROOT/'tests/results/score_reveal';phase_dir.mkdir(exist_ok=True)
    phase_name=f'occupation{occupation}-scale{scale}';(phase_dir/(phase_name+'.hgr')).write_bytes(hgr)
    emu.screenshot(phase_dir/(phase_name+'.png'))
    font=extract_array(ROOT/'data/generated/font/mecc_font.inc','mecc_font_rows')
    advance=extract_array(ROOT/'data/generated/font/mecc_font.inc','mecc_font_advance')
    def mono(col,y,text):
     for n,ch in enumerate(text):
      glyph=font[(ord(ch)-32)*8:(ord(ch)-31)*8]
      assert all(hgr[(y+gy)*40+col+n]&127==v&127 for gy,v in enumerate(glyph)),('numeric pixels',occupation,col,y,text)
    def proportional(x,y,text):
     for ch in text:
      span=advance[ord(ch)-32]+1;glyph=font[(ord(ch)-32)*8:(ord(ch)-31)*8]
      for gy,v in enumerate(glyph):
       for dx in range(span):
        px=x+dx;assert px<245,('label overlaps points',text,x)
        assert bool(hgr[(y+gy)*40+px//7]&(1<<(px%7)))==bool(v&(1<<dx)),('description pixels',occupation,text,ch,gy,dx)
      x+=span
    packet=e['packet'];quantities=[packet[0],1,packet[9],sum(packet[10:13]),packet[8],packet[4]+256*packet[5],packet[6]+256*packet[7],0]
    health=('good','fair','poor','very poor')[packet[16]]
    descriptions=[('person'if quantities[0]==1 else'people')+' in '+health+' health','wagon',
     'ox'if quantities[2]==1 else'oxen','spare wagon part'+(''if quantities[3]==1 else's'),
     ('set'if quantities[4]==1 else'sets')+' of clothing','bullet'+(''if quantities[5]==1 else's'),'pounds of food','cash']
    cash='$'+str(packet[13]+256*packet[14])+'.'+f'{packet[17]:02d}'
    for i in range(8):
     y=30+i*9;mono(35,y,str(expected_points[i]));mono(3,y,cash if i==7 else str(quantities[i]));proportional(105 if i==7 else 56,y,descriptions[i])
    mono(35,111,str(expected_total))
    if occupation>1:
     # Fixed expected layout at the 34-cell score-dialog width. Farmer's
     # first line ends at "your"; the existing renderer moves the whole next
     # word to line two at that boundary.
     lines=(['For going as a carpenter, your','points are doubled.']if occupation==2
            else['For going as a farmer, your','points are tripled.'])
     for i,line in enumerate(lines):mono(3,137+i*10,line)
    phases.append(dict(scale=scale,view=expected_view,category_points=[drawn[i]for i in range(8)],total=total,exact_quantity_description_point_pixels=True,occupation_explanation_exact=occupation>1,waits_for_fresh_confirmation=True,confirmation_input='keyboard_space'if scale>1 else'joypad_start'))
    emu.command('BREAK CLEAR ALL')
   # Terminal return may use the existing chapter handoff. Confirm the menu
   # recomputes/persists the same score and original rating after name entry.
   emu.press(8);sv=lambda:emu.read('SRAM',score_view,1)[0]if programs.active(emu,'menu',consumed=True)else 0;emu.wait(lambda:sv()==1);key=symbol(programs.elf['menu'],'bufferedKey');shifted=symbol(programs.elf['menu'],'bufferedKeyShifted')
   def keys(text):
    for ch in text:
     emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.write('SRAM',shifted,bytes((ord(ch),)));emu.write('SRAM',key,bytes((ord(ch),)));emu.wait(lambda:emu.read('SRAM',key,1)==b'\0',step=1,frames=300);emu.run(8)
   style_capture('win_top_ten')
   name=('RULE BANKER','RULE CARPENTER','RULE FARMER')[occupation-1];keys(name+'\r');emu.wait(lambda:sv()==2);keys('N');emu.wait(lambda:sv()==0)
   saved=emu.read('EEPROM',0x610,218);assert saved[:4]==b'HS\x01\x0a'and binascii.crc_hqx(saved[8:],0xffff)==int.from_bytes(saved[4:6],'little');records=[saved[8+i*21:8+(i+1)*21]for i in range(10)];record=next(r for r in records if r[:16].split(b'\0')[0].decode()==name);assert int.from_bytes(record[16:20],'little')==e['score']and record[20]==e['rating'];assert emu.read('SRAM',programs.party['menu'],C.sizeof(Party))==before
   if args.style_output and occupation==1:
    keys('3\r');emu.run(160);style_capture('main_top_ten_after_win')
   cases.append(dict(occupation=occupation,half_ox=q['half_ox'],actual_numeric_draw_values=[drawn[i]for i in range(8)],reveal_phases=phases,confirmation_gates=len(phases),quantity_and_description_pixels_exact=True,quantity_labels=descriptions,cash_label=cash,total=total,rating=e['rating'],sum_matches_total=True,full_party_rng_unchanged=True,score_display_flash_eeprom_unchanged=True,score_display_programming_or_spm_hits=0,terminal_name=name,confirmed_score_persisted=True));print(json.dumps(cases[-1]),flush=True)
 report=dict(status='PASS',rom_sha256=hashlib.sha256(rom.read_bytes()).hexdigest(),fixture_sha256=hashlib.sha256(fixture.read_bytes()).hexdigest(),score_pages=len(cases),numeric_category_draws=sum(len(c['reveal_phases'])*8 for c in cases),exact_source_totals=True,original_ratings=[e['rating']for e in cases],cases=cases,style_capture_files=captured_styles,scope='Actual AVR numeric arguments plus exact base/final quantity/description/point and occupation-explanation glyph pixels for the listed occupations and source-rule fixture values; read-only display and terminal menu recomputation/persistence. Initial overland-arrival checkpoints are labeled seeds; does not claim whole-route or layout/timing equivalence.')
 (ROOT/'tests/results/score_rules_emulator.json').write_text(json.dumps(report,indent=2)+'\n');print(json.dumps(report,indent=2))
if __name__=='__main__':main()
