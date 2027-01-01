"""Actual linked HUD rows versus the inherited per-pixel rules, before SPI output."""
import argparse,hashlib,json,re,sys
from pathlib import Path
from avr_spi_address import read_address
from avr_c_stack import CStack
from native_picture import asset_dir
from check_artifact_binding import identify
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--diagnostic',action='store_true',help='Check explicitly oversized internal artifacts; no distributable UZE claim');p.add_argument('--candidate',type=Path,default=asset_dir());p.add_argument('--baseline',type=Path,help='Optional historical per-pixel ROM for additional timing comparison');a=p.parse_args();paths={}
if a.baseline:paths['baseline']=a.baseline.resolve()
paths['candidate']=a.candidate.resolve()
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:paths[profile]/('MK'+suffix)
class CPU(CStack,avr.AVR):
 def io_read(self,p):return self.mem[32+p]
 def io_write(self,p,v):self.mem[32+p]=v
 def before_step(self):
  done=super().before_step()
  if not done and self.code[self.pc][1]=='icall':
   nxt=self.pc+self.code[self.pc][0];self.push((nxt//2)&255);self.push((nxt//2)>>8);self.calls.append(nxt);self.pc=self.word(30)*2;self.cycles+=3
   return super().before_step()
  return done

reports=[];costs={}
for name,out in paths.items():
 c=CPU(name);c.sym={v[-1].split('.lto_priv.')[0]:int(v[0],16)&65535 for l in (out/'MK.sym').read_text().splitlines() if len(v:=l.split()) in (3,4)}
 binding=identify(out,a.diagnostic);rom=(out/'MK.bin').read_bytes()
 c.flash[:len(rom)]=rom;c.breakpoints={c.sym[n] for n in ('SpiRamWriteFrom','WalkSpiBlit','WalkSpiBlitMirror','Read')};bank=(out/'MK.DAT').read_bytes();font_meta=json.load(open(out/'timer-bits.json'));font=bank[font_meta['offset']:font_meta['offset']+50];assert len(font)==50
 rows=[];classes={};blit_calls=blit_bytes=font_calls=0
 bar_meta=json.load(open(out/'hud-bars.json')) if (out/'hud-bars.json').exists() else None
 def row(line,health,stamina,timer,wins):
  c.mem[256:4352]=bytes(4096);c.r[:]=[0]*32;c.calls=[];c.stack=[];c.c=c.z=c.t=c.s=c.n=0;c.mem[0x5d:0x5f]=bytes([255,16])
  for n,v in (('line',line),('back',62),('hud_dirty',1),('effects_dirty',4),('draw_timer',timer),('hud_round',wins)):c.mem[c.sym[n]]=v
  c.mem[c.sym['hud_health']:c.sym['hud_health']+2]=bytes(health);c.mem[c.sym['draw_stamina']:c.sym['draw_stamina']+2]=bytes(stamina)
  # ACTOR_SPAN_BYTES111*2, two actors; the real enum is444. The historical
  # export's cache_offset field is stale, so it is intentionally not trusted.
  c.mem[c.sym['bounds']+444:c.sym['bounds']+494]=font
  c.mem[c.sym['__bss_end']:c.sym['__bss_end']+16]=bytes([165])*16
  global blit_calls,blit_bytes,font_calls
  before=c.cycles;pc=c.sym['Row']
  for _ in range(8):
   c.run(pc,-1)
   if c.pc==c.sym['SpiRamWriteFrom']:break
   if c.pc==c.sym['Read']:
    address=read_address(c,c.sym);dst=c.word(20);n=c.word(18)
    assert n==2 and font_meta['offset']<=address<=font_meta['offset']+49,'Font read left the glyph table'
    c.mem[dst:dst+n]=bank[address:address+n];font_calls+=1
    assert c.calls;c.pop();c.pop();pc=c.calls.pop();continue
   assert bar_meta and c.pc in (c.sym['WalkSpiBlit'],c.sym['WalkSpiBlitMirror'])
   address=(c.r[24]<<16)|c.word(22);dst=c.word(20);n=c.r[18];mirror=c.pc==c.sym['WalkSpiBlitMirror'];bar_start=c.sym['mk_row_scratch']
   player=int(dst!=bar_start+2);assert dst==bar_start+(47 if line<=9 else 66) if player else dst==bar_start+2
   wanted_fill=health[player]*62//100 if line<=9 else stamina[player]//2
   assert n==(31 if line<=9 else 12) and mirror==bool(player) and address==bar_meta['offset']+wanted_fill*31
   ink=bank[address:address+n]
   if mirror:ink=bytes(((b&15)<<4)|(b>>4) for b in reversed(ink))
   for j,b in enumerate(ink):
    d=c.mem[dst+j]
    if b&240:d=(d&15)|(b&240)
    if b&15:d=(d&240)|(b&15)
    c.mem[dst+j]=d
   blit_calls+=1;blit_bytes+=n;assert c.calls;c.pop();c.pop();pc=c.calls.pop()
  else:raise AssertionError('HUD row did not reach SPI output')
  cycles=c.cycles-before
  assert c.pc==c.sym['SpiRamWriteFrom'] and c.r[24]==62 and c.word(22)==line*80 and c.word(20)==c.sym['mk_row_scratch'] and c.word(18)==80
  assert c.mem[c.sym['__bss_end']:c.sym['__bss_end']+16]==bytes([165])*16
  got=c.mem[c.sym['mk_row_scratch']:c.sym['mk_row_scratch']+80];pixels=[15]*160
  if 2<=line<=9:
   for i in (0,1):
    left=94 if i else 4;filled=health[i]*62//100
    for j in range(64):
     border=line in (2,9) or j in (0,63);distance=62-j if i else j-1
     pixels[left-1+j]=1 if border else 2 if distance<filled else 0
   if 4<=line<=7:
    for i in (0,1):
     for win in range(min(2,(wins>>(i*2))&3)):
      x=90-win*3 if i else 68+win*3;pixels[x:x+2]=[2,2]
   for digit,n in enumerate((timer//10,timer%10)):
    bits=font_meta['glyphs'][n][line-2]
    for x in range(5):
     if bits&(16>>x):pixels[75+digit*6+x]=1
  elif 11<=line<=13:
   for i in (0,1):
    left=131 if i else 3;filled=stamina[i]//2
    for j in range(26):
     border=line!=12 or j in (0,25);distance=24-j if i else j-1
     pixels[left+j]=1 if border else 2 if distance<filled else 15
  wanted=bytes((pixels[x]<<4)|pixels[x+1] for x in range(0,160,2))
  assert got==wanted,(name,line,health,stamina,timer,wins,list(got),list(wanted))
  return cycles
 for health in range(101):
  for line in range(2,10):rows.append(('health',row(line,[health,100-health],[48,48],health%100,(health%3)|(((100-health)%3)<<2))))
 for stamina in range(49):
  for line in range(10,15):rows.append(('stamina',row(line,[100,100],[stamina,48-stamina],99,0)))
 for p0 in range(3):
  for p1 in range(3):
   for line in range(4,8):rows.append(('wins',row(line,[37,64],[48,48],19,p0|(p1<<2))))
 for kind in ('health','stamina','wins'):
  v=[cost for k,cost in rows if k==kind];classes[kind]=dict(cases=len(v),min_cycles=min(v),max_cycles=max(v),total_cycles=sum(v))
 assert (blit_calls,blit_bytes)==((1382,40980) if bar_meta else (0,0))
 costs[name]=[v for _,v in rows];reports.append(dict(build=name,binding=binding,cases=len(rows),classes=classes,intercepted_blitter_calls=blit_calls,intercepted_blitter_payload_bytes=blit_bytes,intercepted_font_read_calls=font_calls))
candidate=reports[-1]
r=dict(passed=True,**candidate['binding'],cases=candidate['cases'],classes=candidate['classes'],intercepted_blitter_calls=candidate['intercepted_blitter_calls'],intercepted_blitter_payload_bytes=candidate['intercepted_blitter_payload_bytes'],font_runtime_cache_offset=None if candidate['intercepted_font_read_calls'] else 444,intercepted_font_read_calls=candidate['intercepted_font_read_calls'],checker_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),scope='1089 actual linked HUD rows; all health0..100, stamina0..48, all100 timers, all round-win pairs, inherited per-pixel border/fill/mirroring and whole80-byte SPI publication. Prefix cycles exclude intercepted SPI blitters and font reads; their table addresses, lengths, destination, orientation and composition are checked. Full blitter timing and video/IRQ nesting require emulator checks.')
if a.baseline:
 assert len(costs['baseline'])==len(costs['candidate']);savings=[x-y for x,y in zip(costs['baseline'],costs['candidate'])]
 r.update(comparison=reports,min_cycles_saved=min(savings),max_cycles_saved=max(savings))
(a.candidate.resolve()/'hud-rows-avr-checks.json').write_text(json.dumps(r,indent=2)+'\n');print(r)
