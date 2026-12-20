"""Exercise production campaign routing across all 60 floors and secret exits."""
from pathlib import Path
import os, subprocess
R=Path(__file__).resolve().parents[1]; O=R/'build/adpcm'
def extract(file,name):
    s=(R/file).read_text(); start=s.rfind('\n',0,s.index(name+'('))+1
    brace=s.index('{',start); end=brace+1; depth=1
    while depth:
        depth+=(s[end]=='{')-(s[end]=='}'); end+=1
    return s[start:end]+'\n'
code='''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#define WOLF3D_FLASH_LEVEL_COUNT 60
#define WOLF3D_PAK_LEVEL_COUNT 60
#define WOLF3D_LEVELS_PER_EPISODE 10
#define WOLF3D_EPISODE_FINAL_LEVEL_SLOT 8
#define WOLF3D_EPISODE_SECRET_LEVEL_SLOT 9
#define WOLF3D_EPISODE_SECRET_RETURN_SLOT 1
#define Tile_SecretExit 1
#define GameState_Menu 1
struct {struct {int8_t currentLevel;} map;uint8_t exitTile,gameState;int menu;} engine;
int Menu_YouWin,started,won;
void Engine_startLevel(bool reset){assert(!reset);started++;}
void Menu_switchMenu(int *menu,int win){won++;}
'''
code+=extract('Game/Engine.c','Engine_isFinalLevel')
for name in ['Menu_episodeBase','Menu_secretLevelFor','Menu_secretReturnLevelFor','Menu_isSecretLevel','Menu_nextLevel']:
    code+=extract('Game/Menu.c',name)
code+='''
int main(void){
 for(int level=0;level<60;level++){
  assert(Engine_isFinalLevel(level)==(level==58));
  started=won=0;engine.exitTile=0;engine.map.currentLevel=level;
  Menu_nextLevel();
  if(level==58){assert(won==1&&!started);}
  else {
   int next=level%10==9?level-8:level%10==8?level+2:level+1;
   assert(started==1&&!won&&engine.map.currentLevel==next);
  }
  started=won=0;engine.exitTile=Tile_SecretExit;engine.map.currentLevel=level;
  Menu_nextLevel();assert(started==1&&!won&&engine.map.currentLevel==level-level%10+9);
 }
 puts("PASS: all 60 campaign floors, episode transitions, final victory, secret entrances and returns");
}
'''
c=O/'test_progression.c';c.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=O/'test_progression.exe'
subprocess.run([cc,'-std=c99','-O2',str(c),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)
