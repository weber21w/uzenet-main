"""Run linked pause/CRC kernels against independent menu and zlib oracles."""
from pathlib import Path
import hashlib,itertools,json,random,zlib
import sfa_avr_model as avr
R=Path(__file__).resolve().parents[1];O=R/'default'
avr.artifact=lambda profile,suffix:O/('Barbarian'+suffix)
sym={v[-1]:int(v[0],16)&65535 for line in (O/'Barbarian.sym').read_text().splitlines() if len(v:=line.split())==3}
cpu=avr.AVR('three');rom=(O/'BARBARIN.UZE').read_bytes();cpu.flash[:61440]=rom[512:61952]
rng=random.Random(0x50415553)
def oracle(state,a,b):
 mode=state[0]&127;owner=bool(state[0]&128);edge=[a&~state[1],b&~state[2]]
 result=[state[0],a,b,state[3]];blocked=True
 if not state[0]:
  if (edge[0]|edge[1])&32:result[0]=1 if edge[0]&32 else 129
  else:blocked=False
 elif mode==3:
  if not ([a,b][owner]&112):result[0]=0
 elif mode in (1,2):
  selected=3-mode if edge[owner]&3 else mode
  if edge[owner]&64:selected=3
  elif edge[owner]&48:selected=3 if selected==1 else 4
  result[0]=(128 if owner else 0)|selected
 return bytes(result),int(blocked)
def run(name):
 cpu.stack=[];cpu.calls=[];cpu.cycles=0;cpu.run(sym[name],-1)
 assert not cpu.stack and not cpu.calls and cpu.r[1]==0
 assert cpu.r[2:18]==saved[2:18] and cpu.r[28:30]==saved[28:30],'ABI'
keys=[sum(v for i,v in enumerate((1,2,16,32,64)) if bits>>i&1) for bits in range(32)]
fixtures=[]
for a,b in itertools.product(keys,repeat=2):
 for x,y in ((0,0),(127,127),(32,0),(0,32),(64,16)):fixtures.append((bytes((0,x,y,73)),a,b))
for state in (1,2,3,4,129,130,131,132):
 for key,previous in itertools.product(keys,repeat=2):
  a,b=(rng.choice(keys),key) if state&128 else (key,rng.choice(keys))
  x,y=(rng.choice(keys),previous) if state&128 else (previous,rng.choice(keys))
  fixtures.append((bytes((state,x,y,91)),a,b))
for state,a,b in fixtures:
 cpu.mem[:]=bytes([165])*65536;cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0
 at=sym['barbPauseState'];cpu.mem[at:at+4]=state
 cpu.mem[0x2000:0x2004]=bytes((a,0,b,0));cpu.setword(24,0x2000);saved=cpu.r[:]
 expected,blocked=oracle(state,a,b);run('PauseStep')
 assert cpu.mem[at:at+4]==expected and cpu.r[24]==blocked,(list(state),a,b,list(expected),list(cpu.mem[at:at+4]))
for i in range(1024):
 cpu.mem[:]=bytes(65536);cpu.r[:]=[rng.randrange(256) for _ in range(32)];cpu.r[1]=0;saved=cpu.r[:]
 core=bytes(rng.randrange(256) for _ in range(133));scene=rng.randrange(256);pause=bytes(rng.randrange(256) for _ in range(4))
 for name,data in (('barbPauseCore',core),('barbPauseScene',bytes([scene])),('barbPauseState',pause)):
  at=sym[name];cpu.mem[at:at+len(data)]=data
 run('BarbarianNetworkHash')
 got=cpu.word(22)|(cpu.word(24)<<16);assert got==zlib.crc32(core+bytes([scene])+pause[:3]),(i,got)
baseline=(R/'build/pause-before/BARBARIA.uze').read_bytes()[512:61952]
for name in ('audio_aux_delta','audio_aux_next'):
 at=sym[name];assert bytes(cpu.flash[at:at+360])==baseline[at:at+360],'Codec table changed'
# Every valid next-state/code remains inside those first 360 bytes forever.
table=cpu.flash[sym['audio_aux_next']:sym['audio_aux_next']+360]
assert all(v%2==0 and v<=178 for v in table)
assert sym['PauseStep']==sym['audio_aux_delta']+360
assert sym['BarbarianNetworkHash']==sym['audio_aux_next']+360
assert all(sym[n]%2==0 for n in ('MenuText','FrontendConnect','NetworkWaitFrame','PauseStep','BarbarianNetworkHash'))
report=dict(passed=True,rom_sha256=hashlib.sha256(rom).hexdigest(),pause_cases=len(fixtures),crc_cases=1024,
 abi_preserved=True,owner_edges=True,release_gate=True,crc_matches_zlib=True,display_state_excluded_from_hash=True,
 valid_codec_tables_unchanged=True,codec_states_cannot_enter_code_tails=True,code_word_aligned=True)
(R/'build/pause-asm-check.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8',newline='\n')
print(json.dumps(report,indent=2))
