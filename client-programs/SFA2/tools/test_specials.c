#include "../fifo_display/game.h"
#include "../fifo_display/special_moves.h"
#include <assert.h>
#include <stdio.h>
static void step(unsigned c,unsigned input){GameStep(c?0:input,c?input:0);}
int main(void){
    FILE *f=fopen("build/recovered-combat/special-vectors.txt","r");assert(f);
    unsigned id,ahp,hp,combo,r1,r2,guard,want,count=0;
    while(fscanf(f,"%u %u %u %u %u %u %u %u",&id,&ahp,&hp,&combo,&r1,&r2,&guard,&want)==8){
        unsigned actual=SpecialDamage(SpecialImpactId(id),ahp,hp,combo,r1,r2,guard);
        assert(actual==want);count++;
    }
    fclose(f);assert(count==112);
    const unsigned kicks[]={G_A,G_X,G_R};
    /* Complete QCB during a normal's cancel window while hitstop is active. */
    GameReset();game.fighter[0].state=G_PUNCH;game.fighter[0].age=4;
    game.hitstop=3;
    GameStep(G_DOWN,0);GameStep(G_DOWN|G_LEFT,0);GameStep(G_LEFT|G_R,0);
    assert(game.pending_special[0]==(G_TATSU|(2<<5)));
    GameStep(0,0);assert(game.fighter[0].state==G_TATSU&&game.special_strength[0]==2);
    for(unsigned c=0;c<2;c++)for(unsigned face=0;face<2;face++)for(unsigned strength=0;strength<3;strength++)for(unsigned release=0;release<2;release++){
        GameReset();game.fighter[c].x=180;game.fighter[c^1].x=face?110:250;
        unsigned back=face?G_RIGHT:G_LEFT,button=kicks[strength];
        if(release)for(unsigned t=0;t<80;t++)step(c,button);
        step(c,G_DOWN|(release?button:0));step(c,G_DOWN|back|(release?button:0));step(c,back|(release?0:button));
        assert(game.fighter[c].state==G_TATSU&&game.special_strength[c]==strength);
    }
    /* Ken HP Shoryuken must retain the grounded opponent for contacts 1/2,
     * then launch with contact 3. No repositioning after the initial spacing. */
    for(unsigned face=0;face<2;face++){
        GameReset();game.fighter[1].x=180;game.fighter[0].x=face?155:205;
        unsigned forward=face?G_LEFT:G_RIGHT;
        step(1,forward);step(1,G_DOWN);step(1,G_DOWN|forward|G_L);
        unsigned contacts=0,last=144;
        for(unsigned t=0;t<180;t++){
            if(game.fighter[0].hp!=last){
                contacts++;last=game.fighter[0].hp;
                assert((game.fighter[1].hit_done&127)==contacts);
                assert(game.fighter[0].state==(contacts<3?G_HIT:G_FALL));
            }
            step(1,0);
        }
        assert(contacts==3);
    }
    for(unsigned c=0;c<2;c++)for(unsigned strength=0;strength<3;strength++)for(unsigned face=0;face<2;face++){
        GameReset();game.fighter[c].x=180;game.fighter[c^1].x=face?155:205;
        unsigned back=face?G_RIGHT:G_LEFT;
        step(c,G_DOWN);step(c,G_DOWN|back);step(c,back|kicks[strength]);
        unsigned contacts=0,last=144;
        for(unsigned t=0;t<180;t++){
            if(game.fighter[c^1].hp!=last){contacts++;last=game.fighter[c^1].hp;}
            step(c,0);
        }
        if(contacts!=(c?strength+1:1))fprintf(stderr,"Tatsumaki %u/%u/%u contacts %u\n",c,strength,face,contacts);
        assert(contacts==(c?strength+1:1));
    }
    /* Subpixel accumulation: each 64 steps travels 100/125/150 display pixels. */
    for(unsigned c=0;c<2;c++)for(unsigned strength=0;strength<3;strength++)for(unsigned face=0;face<2;face++){
        GameReset();game.fighter[0].state=game.fighter[1].state=G_RISE;
        game.fighter[0].age=game.fighter[1].age=255;
        game.projectile[c]=(Projectile){200,1,face,255};game.shot_strength[c]=strength;
        for(unsigned t=0;t<64;t++)GameStep(0,0);
        assert(game.projectile[c].active&&game.projectile[c].x==200+(face?-1:1)*(100+25*(int)strength));
    }
    assert(SpecialImpactId(ShotFrame(0,2,1).impact).impact.reaction==12);
    assert(SpecialImpactId(ShotFrame(0,2,10).impact).impact.reaction==18);
    puts("PASS: 112 original special damage/chip vectors, mirrored QCB press/release strengths, hitstop cancel, Tatsumaki contact fixtures, three-hit Ken HP uppercut, projectile speeds and early HP knockdown");
}
