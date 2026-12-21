"""Actual-cartridge checks for the compact init, shot allocator and error font."""
import itertools,json,re,struct
from emulator_calls import Calls,ROOT,OUT

folder=ROOT/'build/dragon-finish/support'
with Calls(OUT,folder) as c:
 c.call('SpiRamInitGetSize');c.api.command('WRITE_MEM IO 95 0')
 c.put('s240_enabled',0);c.put('s240_busy',1)
 def get(name,n=1):return int.from_bytes(c.api.memory('SRAM',c.sym[name],n),'little')
 init_cases=0
 for hero,count,transition,due,room in itertools.product(range(4),(1,2),(0,1),(0,1),(0,16)):
  other=bytearray([37]*37);struct.pack_into('<H',other,4,650);other[28]=(hero+1)&3
  c.write('SRAM',c.sym['other'],other)
  c.write('SPIRAM',97088,bytes(2048));c.write('SPIRAM',97088+0xc4,bytes([room]))
  c.write('SPIRAM',11817,b'\x09');c.write('SPIRAM',11823,b'\x07');c.write('SPIRAM',11832,b'\x01')
  for name,value,n in [('player_class',hero,1),('player_count',count,1),('player_transition',transition,1),
    ('arrival_health_due',due,1),('player_health',500,2),('player_treasure',31,2),('player_keys',3,1),
    ('player_bombs',2,1),('player_rank',2,1),('player_upgrades',5,1),('player_repellent',1,1),
    ('player_repellent_time',7,1),('player_effects',0xffffffff,4),('player_attack',199,1),
    ('player_x',18,1),('player_y',20,1),('player_enabled',1,1),('gauntlet_level',99 if hero==3 else 0,1)]:c.put(name,value,n)
  c.call('HeroHealth',[(24,hero,1),(22,0,1)]);regs=c.api.command('READ_REGS')['regs'];health=regs[24]|regs[25]<<8
  c.call('HeroHealth',[(24,(hero+1)&3,1),(22,0,1)]);regs=c.api.command('READ_REGS')['regs'];health2=regs[24]|regs[25]<<8
  c.call('MonstersInit')
  assert get('player_health',2)==(500-due if transition else health)
  assert get('player_px',2)==144 and get('player_py',2)==160
  assert get('player_keys')==(3 if transition else 0) and get('player_bombs')==(2 if transition else 0)
  assert get('player_treasure',2)==(31 if transition else 0) and get('player_rank')==(2 if transition else 0)
  assert get('player_effects',4)==(0xfffffffb if transition else 0)
  assert not get('player_attack') and not get('dragon_scene') and not get('player_transition') and not get('arrival_health_due')
  assert get('room_frames',2)==(1800 if room else 0) and get('monster_active')==9 and get('plate_present')==1
  result=c.api.memory('SRAM',c.sym['other'],37)
  if count==2:
   assert int.from_bytes(result[4:6],'little')==(650-due if transition else health2)
   assert result[:4]==struct.pack('<HH',144,160) and result[14:16]==bytes([18,20])
   assert all(result[i]==0 for i in (19,20,21,23,24,26,27))
  for offset in (4,0x6e,0x6f,0x86,0x87):assert c.api.memory('SPIRAM',97088+offset,1)==b'\0'
  if hero==3:assert c.api.memory('SPIRAM',97088+0x39,4)==bytes([128]*4)
  init_cases+=1
 shot_cases=0;shot_cycles=[]
 scratch=c.sym['s240_workspace']
 for mask,owner,direction,x,y in itertools.product(range(16),(0,127),(0,7),(0,63,255),(0,59,255)):
  shots=bytearray(36)
  for i in range(6):shots[i*6:i*6+6]=struct.pack('<HHBB',20+i,30+i,i,55 if i>=4 or mask&(1<<i) else 0)
  c.write('SPIRAM',120160,shots);c.write('SRAM',scratch,bytes([x,y,26,0,0,0,0,0]))
  result,cycles=c.call('EnemyShot',[(24,owner,1),(22,scratch,2),(20,direction,1)])
  free=next((i for i in range(3,-1,-1) if not mask&(1<<i)),None)
  if free is not None:shots[free*6:free*6+6]=struct.pack('<HHBB',x*8+8,y*8+8,direction,owner+1)
  assert result==int(free is not None) and c.api.memory('SPIRAM',120160,36)==shots
  shot_cases+=1;shot_cycles.append(cycles)
 # Compare the rendered text with the retained seven-row glyph definitions.
 source=(ROOT/'Gauntlet.c').read_text();source=source[source.index('error_font[26][7]'):]
 glyphs=[list(map(int,x.split(','))) for x in re.findall(r'\{([\d,]+)\}',source.split(';',1)[0])]
 assert len(glyphs)==26
 c.call('GameError',[(24,25,1)])
 message='ERR BOOTLOADER REQUIRED';left=(32-len(message))//2;expected=bytearray(256)
 for x,char in enumerate(message):
  if char!=' ':
   for y,row in enumerate(glyphs[ord(char)-65]):expected[y*32+left+x]=row<<3
 assert c.api.memory('SRAM',c.sym['s240_pair_lut'],256)==expected
 report=dict(passed=True,init_cases=init_cases,shot_cases=shot_cases,error_font=True,stack_guard=c.minimum_guard,shot_cycles=shot_cycles)
(folder/'report.json').write_text(json.dumps(report,indent=2)+'\n');print(report)

