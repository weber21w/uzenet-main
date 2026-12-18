"""Production-function checks for far-map traversal and combat corrections."""
from pathlib import Path
import os, subprocess
R=Path(__file__).resolve().parents[1]; O=R/'build/adpcm'
def extract(path,name):
 s=(R/path).read_text();a=s.index('void '+name+'(');a=s.rfind('\n',0,a)+1;b=s.index('{',a);d=1;i=b+1
 while d:
  d+=(s[i]=='{')-(s[i]=='}');i+=1
 return s[a:i]+'\n'
code=r'''
#include <stdint.h>
#include <stdbool.h>
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define WOLF3D_RENDER_BATCHING 1
#define MAP_SIZE 64
#define MAP_BUFFER_SIZE 16
#define DISPLAYWIDTH 128
#define CELL_SIZE 32
#define CELL_TO_WORLD(x) ((x)*32)
#define NEAR_PLANE 111
#define CAMERA_SCALE 1
#define MapRead_Horizontal 0
#define max(a,b) ((a)>(b)?(a):(b))
#define min(a,b) ((a)<(b)?(a):(b))
#define mabs(a) ((a)<0?-(a):(a))
typedef struct {int8_t bufferX,bufferZ;uint8_t m_streamBuffer[32];} Map;
struct {Map map; int difficulty,playerCount,remotePlayerActive; struct {int damageIndicator,hudHealthFlash;} renderer;} engine;
typedef struct {struct {int rotCos,rotSin,x,z;} view;uint8_t wbuffer[128];} Renderer;
uint8_t sBuffer[1024], seen[64][64];
void WolfAudio_service(void){}
void WolfMusic_serviceFrame(void){}
int Renderer_potentiallyVisible(int x,int z){return 1;}
void Map_streamData(Map*m,uint8_t*b,int dir,int x,int z,int len){
 assert(x>=0&&x+len<=64&&z>=0&&z<64);
 for(int i=0;i<len;i++){b[i*2]=(x+i)^z;b[i*2+1]=0;}
}
static void Renderer_drawTileCell(Renderer*r,int8_t x,int8_t z,uint8_t tile){
 assert(x>=0&&x<64&&z>=0&&z<64);assert(tile==(x^z));seen[z][x]++;
}
void Renderer_drawCell(Renderer*r,int8_t x,int8_t z){Renderer_drawTileCell(r,x,z,x^z);}
'''
code+=extract('Game/Renderer.c','Renderer_drawBufferedCells')
code+=r'''
enum {WeaponType_Knife,WeaponType_Pistol,WeaponType_MachineGun,WeaponType_ChainGun};
typedef struct {uint8_t hp,killer;int16_t x,z;struct {uint8_t type,ammo,frame,time;bool shooting;} weapon;} Player;
int shots;
void Player_shootWeapon(Player*p){if(!p->weapon.ammo){p->weapon.type=WeaponType_Knife;p->weapon.time=0;p->weapon.shooting=false;return;}--p->weapon.ammo;shots++;}
'''
code+=extract('Game/Player.c','Player_updateAutomaticGun')
code+=r'''
#define Difficulty_Baby 0
#define WOLF3D_DAMAGE_INDICATOR_FRAMES 5
#define WOLF3D_HUD_FLASH_FRAMES 5
#define DamageDirection_None 0
#define Sound_PlayerDeath 0
#define Sound_PlayerDamage 1
#define WARNING(...)
void Renderer_setDamageDirection(void*r,int d){}
int musicStops;
void Platform_stopMusic(void){musicStops++;}
void Platform_playSound(int s){}
'''
code+=extract('Game/Player.c','Player_damage')
code+=r'''
#define ActorType_Dog 1
#define ActorType_Boss 2
#define ActorType_FakeHitler 3
#define BossAttack_ChaingunRocket 1
#define BossAttack_Chaingun 2
#define WOLF3D_ENABLE_PROJECTILES 0
typedef struct {int type,x,z,spawnId;struct {int seesPlayer;} flags;} Actor;
Player victim;int randomValue,randomCalls;
Player* Actor_getNearestLivePlayer(Actor*a){return &victim;}
bool Actor_hasLineToPlayer(Actor*a,Player*p){return true;}
int Actor_getPlayerCellDistance(Actor*a,Player*p){return 1;}
int Actor_bossAttackKind(Actor*a){return 0;}
int getRandomNumber(void){return randomCalls++?randomValue:0;}
void Player_damageFrom(Player*p,uint8_t amount,int x,int z){Player_damage(p,amount);}
'''
code+=extract('Game/Actor.c','Actor_shootPlayer')


code+=r'''
int main(void){
 {Player p={0};engine.difficulty=1;engine.playerCount=2;engine.remotePlayerActive=1;
  p.hp=100;p.weapon.time=17;Player_damage(&p,100);
  assert(!p.hp && !p.weapon.time && !musicStops);
  engine.remotePlayerActive=0;p.hp=100;Player_damage(&p,100);
  assert(!p.hp && musicStops==1);
 }
 Renderer r={0};
 for(int dog=0;dog<2;dog++)for(int sample=0;sample<256;sample++){
  Actor a={0};a.type=dog?ActorType_Dog:0;
  victim.hp=100;engine.difficulty=1;randomCalls=0;randomValue=sample;
  Actor_shootPlayer(&a);assert(victim.hp==100-(sample>>(dog?4:2)));
 }
 for(int skill=0;skill<4;skill++)for(int amount=0;amount<256;amount++){
  Player p={0};p.hp=100;engine.difficulty=skill;
  Player_damage(&p,amount);
  int damage=skill==0?amount/4:amount;
  assert(p.hp==(damage>=100?0:100-damage));
 }
 for(int origin=0;origin<=48;origin+=8) for(int signs=0;signs<4;signs++){
  engine.map.bufferX=origin;engine.map.bufferZ=48-origin;
  r.view.rotCos=(signs&1)?100:-100;r.view.rotSin=(signs&2)?200:-200;
  memset(seen,0,sizeof(seen));memset(sBuffer,0xa5,sizeof(sBuffer));
  Renderer_drawBufferedCells(&r);
  for(int z=0;z<64;z++)for(int x=0;x<64;x++){
   int wanted=x>=max(0,origin-4)&&x<min(64,origin+20)&&z>=max(0,44-origin)&&z<min(64,68-origin);
   assert(seen[z][x]==wanted);
  }
  for(int i=0;i<512;i++)assert(sBuffer[i]==0xa5);
 }
 for(int gun=WeaponType_MachineGun;gun<=WeaponType_ChainGun;gun++)
 for(int cadence=1;cadence<=12;cadence++){
  Player p={0};p.weapon.type=gun;p.weapon.ammo=255;shots=0;
  Player_updateAutomaticGun(&p,true,2);
  for(int t=0;t<360;t+=cadence)Player_updateAutomaticGun(&p,true,min(cadence,360-t));
  int expected=gun==WeaponType_ChainGun?71:36;
  assert(shots==expected); /* initial shot + six seconds of sustained fire */
  Player_updateAutomaticGun(&p,false,6);assert(shots==expected&&!p.weapon.shooting);
  p.weapon.ammo=1;Player_updateAutomaticGun(&p,true,2);
  Player_updateAutomaticGun(&p,true,12);assert(p.weapon.type==WeaponType_Knife);
 }
 puts("PASS: extended traversal including map edges, scratch isolation, Baby/dog damage, machine gun 35 and chaingun 70 shots/6s at 5-60 updates/s, release and empty ammo");
}
'''
c=O/'test_gameplay.c';c.write_text(code)
cc=os.environ.get('HOST_CC','C:/MinGW/bin/gcc.exe');os.environ['PATH']=str(Path(cc).parent)+os.pathsep+os.environ['PATH']
exe=O/'test_gameplay.exe'
subprocess.run([cc,'-std=c99','-O2',str(c),'-o',str(exe)],check=True)
subprocess.run([str(exe)],check=True)

