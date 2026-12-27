#!/usr/bin/env python3
"""Check separate rock point-word state and timing against actual CPU0 code."""
from pathlib import Path
import ast,hashlib,json,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2];A=ROOT/'arcade'
module=ast.parse((A/'tools/test_score_popup_core.py').read_text())
base=next(ast.literal_eval(n.value) for n in module.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='C' for t in n.targets)).split('int main(')[0].replace('cpu0[16384],cpu1[8192]','cpu0[16384]')
c=base+r'''
static unsigned checks;
static unsigned native_points(void){unsigned score=0,m=1;for(unsigned n=0;n<3;n++){unsigned b=memory[0x8414+n];score+=((b>>4)*10+(b&15))*m;m*=100;}return score;}
static void compare_popup(void){
 assert(arcade_rock_popup[0]==memory[0x98f4] && arcade_rock_popup[1]==memory[0x98f5] && arcade_rock_popup[2]==memory[0x9874]);
 assert(memory[0x98f8]==(arcade_rock_popup[1]?((arcade_rock_popup[0]+16)&255):0));
 assert(memory[0x98f9]==arcade_rock_popup[1]);assert(native_points()==ArcadeScore()*10);
 const unsigned shared[]={0x98f6,0x98f7,0x98fe,0x98ff,0x9876};
 for(unsigned n=0;n<5;n++)assert(arcade_popup[n]==memory[shared[n]]);
 checks++;
}
int main(int argc,char**argv){
 assert(argc==3);char chip[16];for(unsigned i=0;i<4;i++){snprintf(chip,sizeof chip,"dd1a.%u",i+1);load(argv[1],chip,cpu0+i*4096,4096);}
 cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);unsigned seen=0,cases=0;
 for(unsigned slot=1;slot<=6;slot++)for(unsigned count=0;count<=8;count++)for(unsigned y=8;y<=240;y+=8)for(unsigned prior=0;prior<2;prior++){
  memset(memory,0,sizeof memory);memcpy(memory,cpu0,sizeof cpu0);
  ArcadeInitStage(1);
  ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
  unsigned at=0x8465+slot*8;ArcadeRockSet(slot,y,0x8d,255,4,0x32);
  memory[at]=ArcadeRockX(slot);memory[at+1]=y;memory[at+2]=0x8d;memory[at+3]=255;memory[at+4]=4;memory[0x8400]=0xf8;
  for(unsigned n=0;n<8;n++){uint8_t*e=arcade_enemies+n*E_SIZE;e[E_STATE]=memory[0x8525+n*16]=n<count?128:0;}
  if(prior){
   arcade_popup[0]=memory[0x98f6]=49;arcade_popup[1]=memory[0x98f7]=71;
   arcade_popup[2]=memory[0x98fe]=65;arcade_popup[3]=memory[0x98ff]=71;arcade_popup[4]=memory[0x9876]=57;
   arcade_rock_popup[2]=memory[0x9874]=70;memory[0x9878]=71;
   arcade_rock_popup[0]=memory[0x98f4]=105;arcade_rock_popup[1]=memory[0x98f5]=128;memory[0x98f8]=121;memory[0x98f9]=128;}
  for(unsigned step=0;step<5;step++){
   z80ex_set_reg(cpu,regHL,at);call(0x1f75,65535);ArcadeRockStep(slot);compare_popup();
   if(step==0 && y==128 && count && !(seen&(1u<<(count-1)))){
    fprintf(f,"%s{\"code\":%u,\"tail_code\":%u,\"colour\":%u,\"points\":%lu,\"positions\":[%u,%u,%u,%u],\"flips\":[%u,%u]}",seen?",":"",memory[0x9874],memory[0x9878],memory[0x9875],(unsigned long)native_points(),memory[0x98f4],memory[0x98f5],memory[0x98f8],memory[0x98f9],memory[0x9974],memory[0x9978]);seen|=1u<<(count-1);
   }
  }
  assert(!arcade_rock_popup[0] && !arcade_rock_popup[1]);cases++;
 }
 assert(seen==255 && cases==3240 && checks==16200);fputs("]\n",f);fclose(f);z80ex_destroy(cpu);
 printf("Native rock popup: PASS (%u state checkpoints; %u slot/kill-count/Y/prior-word cases, award and expiry)\n",checks,cases);
}
'''
prefix=A/'default/test_tools/unpack/usr';out=A/'generated/rock-popup-rom.json'
with tempfile.TemporaryDirectory(prefix='digdug-rock-points-') as t:
 t=Path(t);src=t/'test.c';exe=t/'test';src.write_text(c)
 subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-I'+str(A),'-I'+str(prefix/'include'),str(src),*[str(A/n) for n in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
 subprocess.run([str(exe),str(ROOT/'assets/arcade'),str(out)],check=True)
rows=json.loads(out.read_text());rom=b''.join((ROOT/f'assets/arcade/dd1.{n}').read_bytes() for n in (15,14,13,12))
for row in rows:
 pixels=[]
 for slot,code in enumerate((row['code'],row['tail_code'])):
  for y in range(16):
   for x in range(16):
    at=16*(y//8)+32*(1-x//8)+7-x%8+8*((y%8)//4);byte=rom[code*64+at];bit=3-y%4;pen=((byte>>bit)&1)|(((byte>>(bit+4))&1)<<1)
    if pen:pixels.append([row['positions'][slot*2]-17+x,row['positions'][slot*2+1]+16+y,pen])
 row['pixels']=pixels
out.write_text(json.dumps(dict(passed=True,native_calls=16200,state_checks=16200,cases=3240,scope='Upright P1; six rock slots, zero to eight kills, all supported rock Y rows, blank or prior rock words; direct per-rock updates',rows=rows,cpu0_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest(),sprite_rom_sha256=hashlib.sha256(rom).hexdigest()),indent=2)+'\n')
