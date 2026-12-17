#!/usr/bin/env python3
"""Original-ROM weather/RND and stored RE arithmetic over boundary entries."""
import argparse,hashlib,json,random,re,sys,zipfile
from pathlib import Path
ROOT=Path(__file__).resolve().parents[1]
def main():
 ap=argparse.ArgumentParser();ap.add_argument('--py65-root',required=True,type=Path);args=ap.parse_args();sys.path.insert(0,str(args.py65_root))
 from py65.devices.mpu6502 import MPU
 from applesoft_float import encode,decode
 rom=(ROOT/'tests/build/tas-replay/AppleIIe.rom').read_bytes();m=MPU();m.memory[0xc000:]=rom
 assert hashlib.sha256(rom).hexdigest()=='aab38a03ca8deabbb2f868733148c2efd6f655a59cd9c5d058ef3e0b7aa86a1a'
 with zipfile.ZipFile(ROOT/'tests/build/tas-replay/full/snapshots.zip')as z:m.memory[:512]=z.read('ram/03840.bin')[:512]
 def call(pc,a=0,x=0,y=0):
  m.pc=pc;m.a=a;m.x=x;m.y=y;m.sp=255;m.stPushWord(0x1ff)
  for _ in range(20000):
   if m.pc==0x200:return
   m.step()
  raise AssertionError(hex(m.pc))
 def store():call(0xeb2b,0,0x20,3);return bytes(m.memory[0x320:0x325])
 def operation(a,b,address,integer=False):
  m.memory[0x300:0x305]=b;m.memory[0x310:0x315]=a;call(0xeaf9,0,0,3);call(address,0x10,0,3)
  if integer:call(0xec23);return int(decode(store()))
  return store()
 literals={}
 for text in ('.007','.01','.02','.03','.04','.05','.06','.15','.003'):
  raw=text.encode();m.memory[0x300:0x301+len(raw)]=raw+b'\0';m.memory[0xb8:0xba]=[255,2];call(0xb1);call(0xec4a,m.a);literals[text]=store()
 def literal(value):return literals.get(str(value),literals.get(str(value).removeprefix('0'),encode(value)))
 def health_threshold(health):
  m.memory[0x300:0x305]=encode(1500);m.memory[0x310:0x315]=health;call(0xeaf9,0,0,3);call(0xea66,0x10,0,3)
  m.memory[0x310:0x315]=literals['.01'];call(0xe7be,0x10,0,3);return store()
 def draw():
  m.memory[0x300:0x305]=encode(1);call(0xeaf9,0,0,3);call(0xefae);return bytes(m.memory[0xc9:0xce])
 climate=[int(x) for x in re.findall(r'\d+', (ROOT/'data/generated/daily/climate.inc').read_text().split('={',1)[1])]
 seeds=json.loads((ROOT/'tests/fixtures/random_original.json').read_text())['positive_oracle_cases'];gen=random.Random(3160);cases=[]
 for index in range(480):
  region=index%5;month=(index//5)%12+1;landmark=[0,3,6,11,14][region];temperature=gen.randrange(6);weather=gen.randrange(10);wet=gen.randrange(2);leg_month=gen.randrange(1,13);food=gen.randrange(2)
  health=encode(gen.randrange(1<<32)*139/(1<<32));water=encode([.0999999999,.1,.1000000001,.5][index%4]);snow=encode([29.99999999,30,30.00000001,0][index%4])
  base=[literal(x) for x in (0,.007,0,.01,0,.05,.15,.06,.04,.02,.05,.04,.01,.02,.5)]
  base[0]=encode(decode(snow)>30);base[3]=health_threshold(health)
  base[5]=encode(.05 if not food else 0);base[6]=operation(encode(weather>7),encode(.15 if temperature<2 else 0),0xe7be)
  if region>2:base[8]=operation(literals['.04'],literals['.03'],0xe7be)
  else:base[10]=encode(0)
  if not 4<leg_month<10:base[11]=encode(0)
  base[14]=encode(.5 if decode(water)<decode(encode(.1)) else 0)
  seed=seeds[index][0];m.memory[0xc9:0xce]=bytes.fromhex(seed);out_temp=temperature;out_weather=weather;out_wet=wet
  if decode(draw())<.5:
   out_temp=(climate[region*24+(month-1)*2]-50+operation(draw(),encode(41),0xe97f,True)+10)//20
   qp=operation(literals['.003'],encode(climate[region*24+(month-1)*2+1]-30),0xe97f)
   out_wet=int(decode(draw())<decode(qp));out_weather=out_temp
  if out_wet:out_weather=(8 if decode(draw())<decode(encode(.3)) else 6)+(out_temp<2)
  cases.append({'seed':seed,'landmark':landmark,'month':month,'temperature':temperature,'weather':weather,'precip':wet,'leg_month':leg_month,'food':food,'health':health.hex(),'water':water.hex(),'snow':snow.hex(),'thresholds':[b.hex() for b in base],'after':[out_weather,out_temp,out_wet],'rng_after':bytes(m.memory[0xc9:0xce]).hex()})
 report={'rom_sha256':hashlib.sha256(rom).hexdigest(),'cases':cases,'literal_bytes':{k:v.hex()for k,v in literals.items()},'scope':'Original CHRGET/FIN literal bytes and unrounded H/1500 FAC before addition; Applesoft ROM RND/FAC/INT primitives in OREGON3160/3205/3206 expression order; synthetic climate/health/water boundary entries, not extra full TAS runs'}
 (ROOT/'tests/fixtures/weather_event_original.json').write_text(json.dumps(report,separators=(',',':'))+'\n');print('Original weather/event math:',len(cases),'entries')
if __name__=='__main__':main()
