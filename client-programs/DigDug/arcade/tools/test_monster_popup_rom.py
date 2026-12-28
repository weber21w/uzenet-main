#!/usr/bin/env python3
"""Check shared monster point-word state and timing against actual CPU0 code."""
from pathlib import Path
import ast,hashlib,json,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2];A=ROOT/'arcade'
module=ast.parse((A/'tools/test_score_popup_core.py').read_text())
base=next(ast.literal_eval(n.value) for n in module.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='C' for t in n.targets)).split('int main(')[0].replace('cpu0[16384],cpu1[8192]','cpu0[16384]')
c=base+r'''
static unsigned checks;
static void compare_popup(void){
 const unsigned addresses[]={0x98f6,0x98f7,0x98fe,0x98ff,0x9876};
 for(unsigned n=0;n<5;n++)if(arcade_popup[n]!=memory[addresses[n]]){
 fprintf(stderr,"popup byte%u C%u ROM%u\n",n,arcade_popup[n],memory[addresses[n]]);assert(0);}
 checks++;
}
int main(int argc,char**argv){
 assert(argc==3);char chip[16];for(unsigned i=0;i<4;i++){snprintf(chip,sizeof chip,"dd1a.%u",i+1);load(argv[1],chip,cpu0+i*4096,4096);}
 cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);unsigned seen=0;
 for(unsigned fygar=0;fygar<2;fygar++)for(unsigned dir=0;dir<8;dir+=2)for(unsigned y=0;y<256;y++)for(unsigned prior=0;prior<2;prior++){
  memset(memory,0,sizeof memory);memcpy(memory,cpu0,sizeof cpu0);
  ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
  unsigned slot=fygar?4:0,at=0x8525+slot*16;uint8_t*e=arcade_enemies+slot*E_SIZE;
  e[E_STATE]=16|fygar;e[E_FLAGS2]=0;e[E_CONTROL]=0;e[E_X]=49;e[E_Y]=y;e[E_SPRITE]=fygar?0x84:0x81;
  arcade_game_state[G_FLAGS]=0;arcade_game_state[G_DIR]=dir;arcade_game_state[G_ROCK_KILLS]=(slot+1)<<4;
  memory[0x8400]=0xf8;memory[0x840d]=1;memory[0x8410]=1;memory[0x85ae]=dir;word(0x87c8,at);
  memory[at]=16|fygar;memory[at+4]=49;memory[at+5]=y;memory[at+6]=e[E_SPRITE];
  if(prior){
   arcade_popup[0]=memory[0x98f6]=105;arcade_popup[1]=memory[0x98f7]=128;
   arcade_popup[2]=memory[0x98fe]=121;arcade_popup[3]=memory[0x98ff]=128;
   arcade_fruit[F_STATE]=F_POPUP;
  }
  call(0x0e9f,65535);ArcadePumpAdvance();compare_popup();unsigned code=arcade_popup[4];
  for(unsigned step=1;step<=22;step++){
   z80ex_set_reg(cpu,regHL,at);call(0x2339,65535);ArcadeEnemyUpdate(slot);compare_popup();
   if(step==9 && !prior && (y==8 || y==72 || y==136 || y==200) && !(seen&(1u<<(code-57)))){
    fprintf(f,"%s{\"code\":%u,\"tail_code\":%u,\"colour\":%u,\"points\":%lu,\"positions\":[%u,%u,%u,%u],\"flips\":[%u,%u]}",seen?",":"",code,memory[0x987e],memory[0x9877],(unsigned long)ArcadeScore()*10,arcade_popup[0],arcade_popup[1],arcade_popup[2],arcade_popup[3],memory[0x9976],memory[0x997e]);
    seen|=1u<<(code-57);
   }
  }
  assert(arcade_popup[0]==0 && arcade_popup[1]==0 && arcade_popup[2]==0 && arcade_popup[3]==0);
 }
 assert(seen==127);fputs("]\n",f);fclose(f);z80ex_destroy(cpu);
 printf("Native monster popup: PASS (%u state checkpoints; 4096 type/facing/Y/prior-fruit cases, pop delay, retained coordinates, clear)\n",checks);
}
'''
prefix=A/'default/test_tools/unpack/usr';out=A/'generated/monster-popup-rom.json'
with tempfile.TemporaryDirectory(prefix='digdug-monster-points-') as t:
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
out.write_text(json.dumps(dict(passed=True,native_calls=94208,state_checks=94208,cases=4096,scope='Upright P1; all byte Y values, both monster types/four facings, blank or prior-fruit shared coordinates; direct per-actor updates',rows=rows,cpu0_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest(),sprite_rom_sha256=hashlib.sha256(rom).hexdigest()),indent=2)+'\n')
