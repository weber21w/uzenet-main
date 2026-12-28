#!/usr/bin/env python3
"""Compare the optimized loader with its frozen predecessor for every valid score."""
from pathlib import Path
import argparse,ast,hashlib,json,subprocess,tempfile
ROOT=Path(__file__).resolve().parents[2];A=ROOT/'arcade'
p=argparse.ArgumentParser(description=__doc__);p.add_argument('--baseline-source',type=Path,default=A/'game-128k/evidence-iter93/sources/arcade/progress_core.c');a=p.parse_args()
m=ast.parse((A/'tools/test_score_popup_core.py').read_text());base=next(ast.literal_eval(n.value) for n in m.body if isinstance(n,ast.Assign) and any(isinstance(t,ast.Name) and t.id=='C' for t in n.targets)).split('int main(')[0]
baseline=a.baseline_source.read_text().split('void ArcadeLoadNextRound(void){',1)[1]
c=base+'\n#define G(n) arcade_game_state[n]\n#define P(n) arcade_progress[n]\nunsigned score_updates,life_updates;\nvoid BaselineLoad(void){'+baseline+r'''
static void seed(unsigned score,unsigned round){
 ArcadeInitStage(round);ArcadeEnemiesInit();ArcadeRocksInit();ArcadeCombatInit();ArcadeLifeInit();ArcadeProgressInit();ArcadeFruitInit();
 G(G_SCORE_LO)=score;G(G_SCORE_HI)=score>>8;G(G_DIFFICULTY)=(G(G_DIFFICULTY)&251u)|((score>>14)&4u);
 arcade_life[L_RESERVES]=score;arcade_life[L_TIMER]=99;arcade_life[L_CAUSE]=31;
 arcade_progress[P_FLAGS]=7|P_ROUND_WAIT|P_ROUND_LOAD;
 for(unsigned n=0;n<4;n++)G(G_TIME_0+n)=(score>>(n*3))^n;
 score_updates=life_updates=0;
}
static void snapshot(uint8_t*out){
#define COPY(a) memcpy(out,a,sizeof a);out+=sizeof a;
 COPY(arcade_game_state) COPY(arcade_enemies) COPY(arcade_rocks) COPY(arcade_inflate) COPY(arcade_popup) COPY(arcade_rock_popup) COPY(arcade_life) COPY(arcade_progress) COPY(arcade_fruit) COPY(vram)
#undef COPY
}
int main(void){
 uint8_t before[1198],after[1198];unsigned cases=0;
 for(unsigned n=0;n<100255;n++){
  unsigned score=n<100000?n:12345,round=n<100000?1+n%254:n-99999;
  seed(score,round);BaselineLoad();snapshot(before);unsigned old_score=score_updates,old_lives=life_updates;uint32_t high=ArcadeHighScore();
  seed(score,round);ArcadeLoadNextRound();snapshot(after);
  if(memcmp(before,after,sizeof before)){fprintf(stderr,"Loader differs score%u round%u\n",score,round);assert(0);}
  assert(high==ArcadeHighScore());
  if(round<255){assert(old_score==3 && score_updates==1 && old_lives==2 && life_updates==1);}
  else assert(!old_score && !score_updates && !old_lives && !life_updates);
  cases++;
 }
 assert(cases==100255);printf("Round loader equivalence: PASS (100000 valid scores, all255 round advances; 1198 state/HUD bytes and high score; HUD score3->1, lives2->1)\n");
}
'''
prefix=A/'default/test_tools/unpack/usr'
with tempfile.TemporaryDirectory(prefix='digdug-load-equivalence-') as t:
 t=Path(t);src=t/'test.c';src.write_text(c);exe=t/'test';life=t/'life_core.c'
 life.write_text((A/'life_core.c').read_text().replace('void ArcadeLifeScoreChanged(void){','void ArcadeLifeScoreChanged(void){extern unsigned score_updates;score_updates++;').replace('void ArcadeLifeLivesChanged(void){','void ArcadeLifeLivesChanged(void){extern unsigned life_updates;life_updates++;'))
 subprocess.run(['cc','-O2','-std=c99','-Wall','-Wextra','-Werror','-Wno-unused-function','-Wno-unused-variable','-fsanitize=undefined','-DDD_GAME_HOST','-DDD_GAME_COMBAT','-DDD_GAME_ROCKS','-DDD_GAME_LIFE','-DDD_GAME_PROGRESS','-DDD_GAME_FRUIT','-DDD_GAME_HUD','-I'+str(A),'-I'+str(prefix/'include'),str(src),*[str(life if n=='life_core.c' else A/n) for n in ('game_core.c','enemy_core.c','rock_core.c','combat_core.c','life_core.c','progress_core.c','fruit_core.c')],'-L'+str(prefix/'lib/x86_64-linux-gnu'),'-Wl,-rpath,'+str(prefix/'lib/x86_64-linux-gnu'),'-lz80ex','-o',str(exe)],check=True)
 subprocess.run([str(exe)],check=True)
sha=lambda p:hashlib.sha256(p.read_bytes()).hexdigest();out=A/'generated/round-load-equivalence.json'
out.write_text(json.dumps(dict(passed=True,valid_score_cases=100000,round_advance_cases=255,state_and_hud_bytes=1198,high_score_checked=True,score_hud_updates=[3,1],life_hud_updates=[2,1],baseline_source_sha256=sha(a.baseline_source),source_sha256=sha(A/'progress_core.c'),scope='Host UBsan; instrumented HUD entry counts, otherwise unchanged runtime cores; full valid score domain and supported round advances'),indent=2)+'\n')
