#include <stdio.h>
#include <stdlib.h>
#include "../atari/combat.h"
#define CHECK(x) do{if(!(x)){fprintf(stderr,"FAIL line %d: %s\n",__LINE__,#x);exit(1);}checks++;}while(0)
static CBattle b;static Unit u[C_UNITS];static unsigned char world[1024];static unsigned checks;
static void setup(void){unsigned i;memset(u,0,sizeof(u));memset(world,0,sizeof(world));for(i=0;i<C_UNITS;i++){u[i].x=i<7?i*2:24+(i-7)*2;u[i].y=i<7?25:31;}u[3].type=PIKEMAN;u[4].type=ARCHER;u[5].type=KNIGHT;u[6].type=RAM;u[7].team=u[8].team=u[9].team=u[10].team=1;u[7].type=PIKEMAN;u[8].type=ARCHER;u[9].type=KNIGHT;u[10].type=RAM;cInit(&b,u);}
int main(void){unsigned i,n;unsigned char x,y;
    setup();CHECK(sizeof(Unit)==8);CHECK(sizeof(CBattle)==114);CHECK(b.hp[3]==20 && b.hp[4]==14 && b.hp[5]==28 && b.hp[6]==40);
    CHECK(!cAttack(&b,u,0,7));CHECK(!cAttack(&b,u,3,4));CHECK(!cAttack(&b,u,3,128));CHECK(!cAttack(&b,u,255,7));CHECK(!cAttack(&b,u,3,127));CHECK(!cAttack(&b,u,3,136));
    b.hp[7]=0;CHECK(!cAttack(&b,u,3,7));CHECK(!cInRange(&b,u,world,255));
    /* Melee range, cooldown, mounted counter, retaliation and target death. */
    setup();u[3].x=4;u[3].y=4;u[9].x=5;u[9].y=4;CHECK(cAttack(&b,u,3,9));cStep(&b,u,world);CHECK(b.hp[9]==18);CHECK(b.hp[3]==15);CHECK(b.target[9]==3);
    cStep(&b,u,world);CHECK(b.hp[9]==18);cStep(&b,u,world);CHECK(b.hp[9]==8);cStep(&b,u,world);cStep(&b,u,world);CHECK(!b.hp[9]);CHECK(b.hp[3]==10);CHECK(!u[9].order && !u[3].order);CHECK(b.target[3]==255);
    setup();u[3].x=4;u[3].y=4;u[7].x=6;u[7].y=4;cAttack(&b,u,3,7);CHECK(!cInRange(&b,u,world,3));cStep(&b,u,world);CHECK(b.hp[7]==20);
    /* Four-tile bow range and blockers; water is traversed by arrows. */
    setup();u[4].x=4;u[4].y=4;u[7].x=8;u[7].y=4;CHECK(cAttack(&b,u,4,7));CHECK(cInRange(&b,u,world,4));world[4*32+6]=1;CHECK(!cInRange(&b,u,world,4));cStep(&b,u,world);CHECK(b.hp[7]==20);
    world[4*32+6]=11;CHECK(!cInRange(&b,u,world,4));world[4*32+6]=4;CHECK(cInRange(&b,u,world,4));cStep(&b,u,world);CHECK(b.hp[7]==17);CHECK(b.fxKind==1 && b.fxLife==12);
    u[7].x=9;cStep(&b,u,world);CHECK(b.hp[7]==17);CHECK(u[4].tx==9);CHECK(!cInRange(&b,u,world,4));CHECK(!cSight(world,0,0,32,2));
    /* Stops clear the attack target; fresh orders cannot bypass cooldown. */
    cStop(&b,u,4);CHECK(!u[4].order && b.target[4]==255);u[7].x=8;cAttack(&b,u,4,7);CHECK(b.cooldown[4]==1);
    /* Friendly/hostile building ownership and nearest footprint point. */
    setup();u[6].x=25;u[6].y=7;CHECK(cBuildingAt(&b,28,7)==3);CHECK(cBuildingAt(&b,29,7)==255);CHECK(cTarget(&b,u,6,131,&x,&y) && x==26 && y==7);
    CHECK(cAttack(&b,u,6,131));CHECK(cInRange(&b,u,world,6));cStep(&b,u,world);CHECK(b.fxX==26 && b.fxY==7 && b.fxKind==2);for(i=1;i<16;i++)cStep(&b,u,world);CHECK(b.result==1);CHECK(!b.buildings[3].hp);
    for(y=6;y<8;y++)for(x=26;x<29;x++)CHECK(world[y*32+x]==3);
    CHECK(!cAttack(&b,u,6,7));CHECK(!u[6].order);CHECK(cDamage(RAM,KNIGHT,0)==1 && cDamage(RAM,0,1)==10);
    /* Hall loss and loss of every friendly military unit each cause defeat. */
    setup();u[10].x=8;u[10].y=7;b.buildings[0].hp=10;CHECK(cAttack(&b,u,10,128));cStep(&b,u,world);CHECK(b.result==2);
    setup();b.hp[3]=b.hp[4]=b.hp[5]=b.hp[6]=0;cStep(&b,u,world);CHECK(b.result==2);
    /* Guards only acquire within four tiles. */
    setup();u[0].x=4;u[0].y=4;u[7].x=8;u[7].y=4;cStep(&b,u,world);CHECK(b.target[7]==0 && u[7].order==C_ATTACK);
    setup();u[0].x=4;u[0].y=4;u[7].x=9;u[7].y=4;cStep(&b,u,world);CHECK(!u[7].order);
    setup();for(i=4;i<8;i++)CHECK(cAddHouse(&b,i,16,0)==i);CHECK(cAddHouse(&b,9,16,0)==255);CHECK(cAddHouse(&b,31,31,0)==255);
    b.buildings[5].hp=0;CHECK(cAddHouse(&b,8,16,0)==5);
    /* Many resolved skirmishes preserve positions, health and target bounds. */
    for(n=0;n<16;n++){setup();for(i=0;i<C_UNITS;i++){u[i].x=2+i%4;u[i].y=2+i/4;u[i].team=i&1;}for(i=0;i<150;i++){
        unsigned j;for(j=0;j<C_UNITS;j++)if(b.hp[j] && !u[j].team && u[j].type!=VILLAGER)cAttack(&b,u,j,7+(n%4));
        cStep(&b,u,world);for(j=0;j<C_UNITS;j++){CHECK(b.hp[j]<=cMaxHp(u[j].type));CHECK(u[j].x<32 && u[j].y<32);CHECK(b.target[j]==255 || b.target[j]<C_UNITS || (b.target[j]>=128 && b.target[j]<136));}
    }}
    printf("Combat: %u checks passed (range/LOS, counters, cooldown, death, siege, victory/defeat, guards, building capacity, 2400 skirmish ticks)\n",checks);return 0;
}
