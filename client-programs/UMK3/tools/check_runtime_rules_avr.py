"""Every migrated byte matches the previous ROM; linked getters read the cache."""
import argparse,hashlib,json,re,sys
from pathlib import Path
from native_picture import asset_dir
from check_model_rules import seed,image
from avr_c_stack import CStack
ROOT=Path(__file__).resolve().parents[1]
p=argparse.ArgumentParser();p.add_argument('--reference',type=Path,default=ROOT/'build/native-net-candidate');args=p.parse_args()
OUT=asset_dir();old=args.reference
raw=(OUT/'UMK3.UZE').read_bytes();rom=(OUT/'MK.bin').read_bytes();assert raw[512:512+len(rom)]==rom
prior=(old/'MK.bin').read_bytes();old_uze=(old/'UMK3.UZE').read_bytes();assert old_uze[512:512+len(prior)]==prior
sym={a[-1].split('.lto_priv.')[0]:int(a[0],16)&65535 for l in (OUT/'MK.sym').read_text().splitlines() if len(a:=l.split()) in (3,4)}
old_sym={re.sub(r'\.\d+$','',a[-1].split('.lto_priv.')[0]):(int(a[0],16),int(a[1],16)) for l in (old/'MK.sym').read_text().splitlines() if len(a:=l.split())==4}
meta=json.loads((OUT/'runtime-rules.json').read_text());data=image(str(OUT.resolve()));tables=[]
names={'fighters':'fighter_traits','cpu_plans':'plans','world_speeds':'speeds','cpu_buttons':'buttons','roster':'port_roster','pair_rules':'psx_pair_rules'}
for name,r in meta['tables'].items():
    symbol=names.get(name,name);address,size=old_sym[symbol];actual=data[r['offset']:r['offset']+r['bytes']]
    expected=bytearray(prior[address:address+size])
    if name=='fighters':
        # The old per-picture Run divisor is now expanded offline. Its byte
        # holds the native voice group; every other migrated byte is retained.
        from source_run import audio,RUN_VOICE_BASE
        groups=audio()['groups']
        for n in range(8):expected[n*11+5]=RUN_VOICE_BASE+groups[expected[n*11]]
    assert size==r['bytes'] and actual==expected,('migrated immutable bytes differ',name,actual.hex(),expected.hex())
    tables.append(dict(table=name,bytes=size,reference_symbol=symbol))
sys.path.insert(0,str(ROOT.parent/'MortalKombat/tools'))
import audio_avr_model as avr
avr.artifact=lambda profile,suffix:OUT/('MK'+suffix)
class CPU(CStack,avr.AVR):
    def io_read(self,p):return self.mem[32+p]
    def io_write(self,p,v):self.mem[32+p]=v
cpu=CPU('rules');cpu.flash[:len(rom)]=rom;cases=0
for fighter in range(1,9):
 for player in (0,1):
  for field in range(11):
    cpu.mem[256:4096]=bytes(3840);seed(cpu,sym,OUT);cpu.mem[sym['mk_fighter']+player]=fighter
    cpu.mem[0x5d:0x5f]=bytes([255,16]);cpu.r[:]=[0]*32;cpu.calls=[];cpu.stack=[];cpu.c=cpu.z=cpu.t=cpu.s=0
    cpu.r[24]=player;cpu.r[22]=field;cpu.run(sym['FighterByte'],-1)
    expected=data[meta['tables']['fighters']['offset']+(fighter-1)*11+field]
    assert cpu.r[24]==expected,('linked cached fighter trait',fighter,player,field,cpu.r[24],expected)
    cases+=1
report=dict(passed=True,uze_sha256=hashlib.sha256(raw).hexdigest(),reference_uze_sha256=hashlib.sha256(old_uze).hexdigest(),cache_bytes=len(data),tables=tables,getter_cases=cases,
    intentional_run_voice_fields=8,scope='Storage migration plus eight explicit source-derived run-voice replacements; reference hashes do not establish gameplay parity. Real boot checks validate loading the embedded cache.')
(OUT/'runtime-rules-avr-checks.json').write_text(json.dumps(report,indent=2)+'\n');print(report)
