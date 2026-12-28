#!/usr/bin/env python3
"""Check round-clear coordinate gates against actual CPU0 code."""
from pathlib import Path
import ast,hashlib,json,subprocess,tempfile,argparse
ROOT=Path(__file__).resolve().parents[2];A=ROOT/'arcade'
module=ast.parse((A/'tools/test_score_popup_core.py').read_text())
base=next(ast.literal_eval(n.value) for n in module.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='C' for t in n.targets)).split('int main(')[0].replace('cpu0[16384],cpu1[8192]','cpu0[16384]')
c=base+r'''
static unsigned calls;
static unsigned gate(void){
 z80ex_set_reg(cpu,regPC,0x0949);z80ex_set_reg(cpu,regSP,0x8b7e);unsigned n=0;
 while(z80ex_get_reg(cpu,regPC)!=0x09e6 && z80ex_get_reg(cpu,regPC)!=0x0a27){assert(++n<10000);z80ex_step(cpu);}
 unsigned native=z80ex_get_reg(cpu,regPC)==0x0a27,port=ArcadeRoundClear(0);calls++;
 if(native!=port){fprintf(stderr,"gate differs: native%u port%u rockY%u sharedY%u flags%u\n",native,port,arcade_rock_popup[1],arcade_popup[1],arcade_fruit[F_STATE]);assert(0);}
 assert(!!(arcade_progress[P_FLAGS]&P_ROUND_WAIT)==native);
 assert(arcade_life[L_RESERVES]==memory[0x840a]);
 for(unsigned i=0;i<8;i++)assert(ArcadeEnemyControl(arcade_enemies+i*E_SIZE)==memory[0x8528+i*16]);
 return native;
}
static void setup(unsigned ry,unsigned sy,unsigned decoy){
 memset(memory,0,sizeof memory);memcpy(memory,cpu0,sizeof cpu0);
 ArcadeInitStage(1);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
 arcade_game_state[G_FLAGS]=0;arcade_life[L_RESERVES]=memory[0x840a]=2;memory[0x8400]=0xf8;memory[0x9822]=2;
 for(unsigned i=0;i<8;i++){arcade_enemies[i*E_SIZE+E_CONTROL]=memory[0x8528+i*16]=192;arcade_enemies[i*E_SIZE+E_SPRITE]=memory[0x852b+i*16]=0x32;}
 arcade_rock_popup[1]=memory[0x98f5]=ry;arcade_popup[1]=memory[0x98f7]=sy;
 if(decoy){ArcadeRockSet(1,0,0x88,0,0,0x32);arcade_fruit[F_STATE]=F_POPUP|F_MONSTER_POPUP;arcade_rock_popup[0]=73;arcade_popup[0]=105;arcade_popup[2]=121;arcade_popup[3]=memory[0x98ff]=128;memory[0x98f9]=128;}
}
int main(int argc,char**argv){
 assert(argc==3);char chip[16];for(unsigned i=0;i<4;i++){snprintf(chip,sizeof chip,"dd1a.%u",i+1);load(argv[1],chip,cpu0+i*4096,4096);}
 cpu=z80ex_create(rd,0,wr,0,pr,0,pw,0,ir,0);FILE*f=fopen(argv[2],"w");assert(f);fputs("[",f);unsigned saved=0;
 for(unsigned ry=0;ry<256;ry++)for(unsigned sy=0;sy<256;sy++)for(unsigned decoy=0;decoy<2;decoy++){
  setup(ry,sy,decoy);unsigned clear=gate();assert(clear==(!ry&&!sy));
  if((ry==0 && (sy==0 || sy==1 || sy==160)) || (ry==160 && sy==0)){
   fprintf(f,"%s{\"rock_y\":%u,\"shared_y\":%u,\"decoy\":%u,\"clear\":%s}",saved?",":"",ry,sy,decoy,clear?"true":"false");saved++;
  }
 }
 assert(saved==8 && calls==131072);
 for(unsigned killed=1;killed<=8;killed++){
  setup(0,0,0);ArcadeRockSet(1,160,0x88,0,4,0x32);
  for(unsigned n=0;n<8;n++){arcade_enemies[n*E_SIZE+E_STATE]=memory[0x8525+n*16]=n<killed?128:0;arcade_enemies[n*E_SIZE+E_CONTROL]=memory[0x8528+n*16]=n<killed?0:128;}
  memory[0x846d]=ArcadeRockX(1);memory[0x846e]=160;memory[0x846f]=0x88;memory[0x8471]=4;
  z80ex_set_reg(cpu,regHL,0x846d);call(0x1f75,65535);ArcadeRockStep(1);calls++;
  assert(arcade_rock_popup[1]==160 && !gate());
  ArcadeRockSet(2,144,0x88,0,0,0x32);memory[0x8475]=ArcadeRockX(2);memory[0x8476]=144;memory[0x8477]=0x88;memory[0x8479]=0;
  z80ex_set_reg(cpu,regHL,0x8475);call(0x1f75,65535);ArcadeRockStep(2);calls++;
  assert(!arcade_rock_popup[1] && !ArcadeRockY(1) && (ArcadeRockFlags(1)&128) && ArcadeRockTimer(1)==3);
  assert(gate());
 }
 fputs("]\n",f);fclose(f);z80ex_destroy(cpu);assert(calls==131104);
 printf("Native round-clear coordinates: PASS (131072 byte-pair/decoy cases; 8 overlapping-rock trajectories; 131104 CPU0 calls)\n");
}
'''
parser=argparse.ArgumentParser(description=__doc__);parser.add_argument('--progress-source',type=Path,default=A/'progress_core.c');parser.add_argument('--output',type=Path,default=A/'generated/round-clear-rom.json');args=parser.parse_args()
prefix=A/'default/test_tools/unpack/usr';out=args.output
with tempfile.TemporaryDirectory(prefix='digdug-round-clear-') as t:
 t=Path(t);src=t/'test.c';exe=t/'test';src.write_text(c)
 subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-I'+str(A),'-I'+str(prefix/'include'),str(src),*[str(args.progress_source if n=='progress_core.c' else A/n) for n in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
 subprocess.run([str(exe),str(ROOT/'assets/arcade'),str(out)],check=True)
rows=json.loads(out.read_text())
out.write_text(json.dumps(dict(passed=True,native_calls=131104,matrix_cases=131072,overlapping_rock_trajectories=8,scope='Upright P1 CPU0 round-clear entry; all prefix Y byte pairs, decoy flags/rocks/tail positions; one through eight kills with a second rock clearing the first popup',rows=rows,cpu0_sha256=hashlib.sha256(b''.join((ROOT/f'assets/arcade/dd1a.{n}').read_bytes() for n in range(1,5))).hexdigest()),indent=2)+'\n')
