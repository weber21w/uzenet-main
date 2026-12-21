"""Exercise production motion and view replay without world-side effects (WSL)."""
from pathlib import Path
import subprocess
import tempfile
from test_uzenet import write_stubs, FIRMWARE, ROOT


def main():
    with tempfile.TemporaryDirectory(prefix='cotd_prediction_') as folder:
        tmp = Path(folder)
        write_stubs(tmp)
        with (tmp/'avr/pgmspace.h').open('a') as f:
            f.write('\n#define pgm_read_word(p) (*(const unsigned short *)(p))\n')
        with (tmp/'uzebox.h').open('a') as f:
            f.write('\nstruct PatchStruct { int unused; };\n')
        (tmp/'test.c').write_text(r'''
#include <assert.h>
#include <stdio.h>
#include "Player.c"
#include "UzeNet.c"
#include "LUT.h"
Player Game_players[2]; uint8_t Game_localPlayerId;
Stats Game_stats; Camera Renderer_camera;
static unsigned effects; static CellType cell;
static Entity enemy;
static int has_enemy;
Player *Game_GetLocalPlayer(void){return &Game_players[Game_localPlayerId];}
Player *Game_GetRemotePlayer(void){return &Game_players[Game_localPlayerId^1];}
bool Game_IsMultiplayer(void){return true;}
bool Game_PlayerIsActive(uint8_t seat){(void)seat;return true;}
uint16_t Game_GetVisualRandom(void){return 0;}
void Game_ShowMessage(const char *s){(void)s; effects++;}
void Sound_Play(uint8_t s){(void)s; effects++;}
void Sound_PlayAt(uint8_t s,int16_t x,int16_t y){(void)s;(void)x;(void)y;effects++;}
void ParticleSystemManager_CreateExplosion(int16_t x,int16_t y,bool white){(void)x;(void)y;(void)white;effects++;}
Projectile *ProjectileManager_FireProjectile(Entity *p,int16_t x,int16_t y,uint8_t angle){
    (void)p;(void)x;(void)y;(void)angle;effects++;return NULL;
}
CellType Map_GetCellSafe(uint8_t x,uint8_t y){(void)x;(void)y;return cell;}
void Map_SetCell(uint8_t x,uint8_t y,CellType c){(void)x;(void)y;(void)c;effects++;}
bool Map_IsBlocked(uint8_t x,uint8_t y){return x==0 || y==0 || x>=5 || y>=5;}
Enemy *EnemyManager_GetOverlappingEnemyEntity(const Entity *e){
    return has_enemy && Entity_IsOverlappingPoint(e,enemy.x,enemy.y) ? (Enemy *)&enemy : NULL;
}
static void reset_player(Player *p){
    memset(p,0,sizeof(*p));p->entity.x=640;p->entity.y=640;p->hp=50;p->mana=100;
}
static void same_motion(const Player *a,const Player *b){
    assert(a->entity.x==b->entity.x && a->entity.y==b->entity.y);
    assert(a->angle==b->angle && a->angleFraction==b->angleFraction);
    assert(a->velocityX==b->velocityX && a->velocityY==b->velocityY);
    assert(a->angularVelocity==b->angularVelocity);
}
int main(void){
    unsigned cases=0;
    for(unsigned seat=0;seat<2;seat++){
        Game_localPlayerId=seat;
        for(unsigned input=0;input<256;input++)for(int turn=-32;turn<=32;turn+=8){
            reset_player(Game_GetLocalPlayer()); reset_player(Game_GetRemotePlayer());
            Game_GetRemotePlayer()->entity.x=1000;
            Game_GetLocalPlayer()->angle=input;
            Player view=*Game_GetLocalPlayer();cell=CELL_EMPTY;
            for(unsigned step=0;step<12;step++){
                effects=0;
                Player_PredictMotion(&view,input,turn);
                assert(effects==0 && view.hp==50 && view.mana==100);
                Player_Tick(Game_GetLocalPlayer(),input,turn);
                same_motion(&view,Game_GetLocalPlayer());cases++;
            }
        }
        // Walls, stationary enemies and the other player block the view.
        for(unsigned obstacle=0;obstacle<3;obstacle++){
            reset_player(Game_GetLocalPlayer());reset_player(Game_GetRemotePlayer());
            Game_GetRemotePlayer()->entity.x=obstacle==1?900:2000;
            enemy.x=900;enemy.y=640;has_enemy=obstacle==2;
            Player view=*Game_GetLocalPlayer();
            for(unsigned step=0;step<80;step++){
                Player_PredictMotion(&view,INPUT_UP,0);
                assert(view.entity.x+PLAYER_COLLISION_SIZE<1280);
                if(obstacle)assert(view.entity.x<900);
            }
            has_enemy=0;
        }
    }
    // Every interactive cell, plus firing, must remain untouched by prediction.
    for(cell=CELL_POTION;cell<=CELL_SIGN;cell++){
        Player view;reset_player(&view);Game_stats=(Stats){0};effects=0;
        for(unsigned i=0;i<16;i++)Player_PredictMotion(&view,INPUT_UP|INPUT_B,1);
        assert(effects==0 && view.hp==50 && view.mana==100);
        assert(!Game_stats.coinsCollected && !Game_stats.chestsOpened);
    }
    cell=CELL_EMPTY;Game_localPlayerId=0;reset_player(Game_GetLocalPlayer());
    reset_player(Game_GetRemotePlayer());Game_GetRemotePlayer()->entity.x=2000;
    Player confirmed=*Game_GetLocalPlayer();
    // Replay all supported negotiated delays, including neutral startup slots.
    for(unsigned delay=1;delay<=8;delay++){
        memset(&net,0,sizeof(net));net.state=CNET_PLAY;
        net.view.delay=net.view.count=delay;
        net.view.head=8; // Cross the physical end of the ring.
        for(unsigned n=0;n<delay;n++){
            unsigned at=(8+n)%9;
            net.view.inputs[at]=n&1?INPUT_UP:INPUT_RIGHT;
            net.view.turns[at]=(int)n-3;
        }
        net.view.liveInput=INPUT_STRAFE_LEFT;net.view.liveTurn=7;
        Player expected=confirmed;
        for(unsigned n=0;n<delay;n++){
            unsigned at=(8+n)%9;
            Player_PredictMotion(&expected,net.view.inputs[at],net.view.turns[at]);
        }
        Player_PredictMotion(&expected,INPUT_STRAFE_LEFT,7);
        effects=0;const Player *view=UzeNet_PredictView(&confirmed);
        same_motion(view,&expected);assert(!memcmp(&confirmed,Game_GetLocalPlayer(),sizeof confirmed));
        assert(effects==0);
        Player once=*view;
        for(unsigned n=0;n<100;n++)same_motion(UzeNet_PredictView(&confirmed),&once);
        // Advance confirmed motion and retire its exact queue slot: no jump in
        // the replayed view when the acknowledged input takes effect.
        Player_PredictMotion(&confirmed,net.view.inputs[net.view.head],net.view.turns[net.view.head]);
        net.view.head=(net.view.head+1)%9;net.view.count--;
        same_motion(UzeNet_PredictView(&confirmed),&once);
        confirmed=*Game_GetLocalPlayer();
    }
    // Mouse motion accumulates while unsent, but does not integrate again on
    // repeated renders; transport controls cannot become a mouse delta.
    net.view.liveInput=0;net.view.liveTurn=25;
    assert(UzeNet_BufferLocalTurn(0,7)==32);
    assert(UzeNet_BufferLocalTurn(0,127)==127);
    assert(UzeNet_BufferLocalTurn(0,-128)==-103);
    net.view.liveInput=255;net.view.liveTurn=-128;
    assert(UzeNet_BufferLocalTurn(0,0)==0);
    Player view=confirmed;Player_PredictMotion(&view,255,-128);same_motion(&view,&confirmed);
    net.state=CNET_BARRIER;assert(UzeNet_PredictView(&confirmed)==&confirmed);
    printf("PASS: %u matched motion steps, both seats, collision barriers, no gameplay effects, delay 1..8 replay, neutral/repeated inputs, bounded stalls and mouse buffering\n",cases);
}
''')
        command=['gcc','-std=gnu99','-O2','-Wall','-Wextra','-Wno-unused-parameter',
                 '-ffunction-sections','-fdata-sections','-Wl,--gc-sections',
                 '-DWITH_UZENET=1','-DNETWORK_WORKSPACE_DEFINE','-DNETWORK_WORKSPACE_SIZE=160',
                 f'-I{tmp}',f'-I{ROOT}',f'-I{FIRMWARE/"client"}',f'-I{FIRMWARE/"include"}',
                 str(tmp/'test.c'),str(ROOT/'Entity.c'),'-o',str(tmp/'test')]
        subprocess.run(command,check=True)
        subprocess.run([str(tmp/'test')],check=True)
        # Compile the actual foreground decoder separately: inline AVR drawing
        # assembly elsewhere in Screen.c is unrelated to controller decoding.
        source=(ROOT/'Screen.c').read_text()
        decoder=source[source.index('uint8_t Input_FromJoypad'):source.index('uint8_t Input_Get(')]
        (tmp/'mouse.c').write_text(r'''
#include <assert.h>
#include "Screen.h"
#include "SuperMouse.h"
#define BTN_LEFT 64
#define BTN_RIGHT 128
#define BTN_UP 16
#define BTN_DOWN 32
#define BTN_A 256
#define BTN_B 1
static u16 joypad1_status_lo,joypad2_status_lo,joypad1_status_hi,joypad2_status_hi;
static uint8_t Input_controlMode=INPUT_CONTROL_SUPER_MOUSE;
static uint8_t Input_mouseSensitivity=4;
'''+decoder+r'''
int main(void){
    int8_t turn;u16 joy;
    joypad1_status_lo=SUPER_MOUSE_SIGNATURE|SUPER_MOUSE_LEFT_BUTTON;
    joypad1_status_hi=4;
    assert(Input_ReadLocalGameplay(&joy,&turn)==INPUT_B && turn==4);
    assert(Input_ReadLocalGameplay(&joy,&turn)==INPUT_B && turn==0);
    joypad1_status_hi=0x84;
    assert(Input_ReadLocalGameplay(&joy,&turn)==INPUT_B && turn==-4);
    joypad1_status_lo=0;joypad2_status_lo=SUPER_MOUSE_SIGNATURE;
    joypad2_status_hi=1;
    Input_ReadLocalGameplay(&joy,&turn);assert(turn==1);
    Input_ReadLocalGameplay(&joy,&turn);assert(turn==0);
}
''')
        subprocess.run(['gcc','-std=gnu99','-O2','-DWITH_SUPER_MOUSE=1',f'-I{tmp}',f'-I{ROOT}',
                        str(tmp/'mouse.c'),str(ROOT/'SuperMouse.c'),'-o',str(tmp/'mouse')],check=True)
        subprocess.run([str(tmp/'mouse')],check=True)
        print('PASS: physical mouse deltas consumed once on either port; buttons survive retries')


if __name__=='__main__':main()
