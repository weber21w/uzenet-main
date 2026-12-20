/* Native Atari 800 48K local sandbox. Online authority/transport not connected yet. */
#include <stdint.h>
#include <string.h>
#include <conio.h>
#define RTS_OFFLINE_ART 1
#include "assets.h"
#include "combat.h"
#define P(a) (*(volatile unsigned char*)(a))
#define W(a) (*(volatile unsigned int*)(a))
#define FONT ((unsigned char*)0x8400)
#define SCREEN ((unsigned char*)0x9000)
#define TOP ((unsigned char*)0x9400)
#define BOTTOM ((unsigned char*)0x9428)
#define DL ((unsigned char*)0x9500)
extern void dli(void);
#define UNIT_COUNT 11
#define UNIT_GLYPH 72
#define CURSOR_GLYPH 124
#if UNIT_GLYPH+UNIT_COUNT*4 > CURSOR_GLYPH
#error Unit glyphs overlap cursor
#endif
typedef char unit_capacity_check[UNIT_GLYPH+C_UNITS*4<=116?1:-1];
unsigned char world[1024];
const Unit initialUnits[UNIT_COUNT]={{5,6,VILLAGER,0,0,5,6,0},{6,8,VILLAGER,0,0,6,8,0},{14,9,VILLAGER,0,0,14,9,0},{8,10,PIKEMAN,0,0,8,10,0},{9,10,ARCHER,0,0,9,10,0},{10,10,KNIGHT,0,0,10,10,0},{12,10,RAM,0,0,12,10,0},{26,9,PIKEMAN,1,0,26,9,0},{27,10,ARCHER,1,0,27,10,0},{26,12,KNIGHT,1,0,26,12,0},{28,13,RAM,1,0,28,13,0}};
Unit units[UNIT_COUNT];
CBattle battle;
unsigned char cx=5,cy=6,vx=0,vy=3,selected=0,command=0,frame,dirty=1,modal,repeat,previousFire=1,previousConsole=7;
unsigned int wood=120,food=85,tick;
unsigned char lastKey;
unsigned char tilebuf[32];
static unsigned char sc(unsigned char c){return c>=32 && c<96?c-32:0;}
static void text(unsigned char *p,const char *s){while(*s)*p++=sc(*s++);}
static void number(unsigned char *p,unsigned int n){p[0]=sc('0'+(n/100)%10);p[1]=sc('0'+(n/10)%10);p[2]=sc('0'+n%10);}
static void display(void){
    unsigned char i,n=0;
    P(559)=0;P(0xD40E)=0;
    DL[n++]=0x70;DL[n++]=0x70;DL[n++]=0x70;
    DL[n++]=0xC2;DL[n++]=0;DL[n++]=0x94;
    DL[n++]=0x44;DL[n++]=0;DL[n++]=0x90;
    for(i=1;i<22;i++)DL[n++]=i==21?0x84:4;
    DL[n++]=0x42;DL[n++]=0x28;DL[n++]=0x94;
    DL[n++]=0x41;DL[n++]=0;DL[n++]=0x95;
    W(512)=(unsigned int)dli;W(560)=0x9500;P(756)=0x80;P(755)=2;
    /* 00 grass; 01 dark; 10 ochre; 11 ivory / enemy alternate. */
    P(712)=0xC6;P(708)=0x00;P(709)=0x0E;P(710)=0x00;P(711)=0x48;
    P(0xD40E)=0xC0;P(559)=34;
}
static unsigned int index(unsigned char x,unsigned char y){return (unsigned int)y*32+x;}
static unsigned char passable(unsigned char x,unsigned char y){unsigned char t=world[index(x,y)];return t==0 || t==2 || t==3 || t==5 || t==6;}
static unsigned char at(unsigned char x,unsigned char y){unsigned char i;for(i=0;i<UNIT_COUNT;i++)if(battle.hp[i] && units[i].x==x && units[i].y==y)return i;return 255;}
static void compose(unsigned char x,unsigned char y){unsigned char t=world[index(x,y)];memcpy(tilebuf,FONT+(unsigned int)t*32,32);}
static void unitGlyph(unsigned char i){
    unsigned char x,y,p,shift,mask,*g;Unit *u=units+i;
    compose(u->x,u->y);
    for(y=0;y<16;y++)for(x=0;x<8;x++){
        p=unitPixels[(unsigned int)(u->type*2+(frame>>4&1))*128+y*8+x];if(p){if(battle.flash[i] && (frame&2))p=3;g=tilebuf+((y/8)*2+x/4)*8+y%8;shift=6-(x%4)*2;mask=3<<shift;*g=(*g&~mask)|(p<<shift);}
    }
    memcpy(FONT+(unsigned int)(UNIT_GLYPH+i*4)*8,tilebuf,32);
}
static void cell(unsigned char x,unsigned char y,unsigned char g){unsigned int i=(unsigned int)(y-vy)*80+(x-vx)*2;SCREEN[i]=g;SCREEN[i+1]=g+1;SCREEN[i+40]=g+2;SCREEN[i+41]=g+3;}
static const char *unitName(unsigned char type){switch(type){case VILLAGER:return "VILLAGER";case PIKEMAN:return "PIKEMAN";case ARCHER:return "ARCHER";case KNIGHT:return "KNIGHT";case RAM:return "RAM";case SKIRMISHER:return "SKIRMISHER";case SCOUT:return "SCOUT";case TREBUCHET:return "TREBUCHET";default:return "UNKNOWN";}}
static unsigned char canWork(void){return selected<UNIT_COUNT && battle.hp[selected] && units[selected].type==VILLAGER;}
static void hud(void){
    unsigned char *p,i;memset(TOP,0,80);text(TOP,"WOOD");number(TOP+5,wood);text(TOP+10,"FOOD");number(TOP+15,food);text(TOP+23,"ATARI RTS");text(TOP+35,"DEMO");
    i=at(cx,cy);if(i<UNIT_COUNT){text(TOP+23,units[i].team?"FOE HP ":"OWN HP ");number(TOP+30,battle.hp[i]);}
    else{i=cBuildingAt(&battle,cx,cy);if(i<C_BUILDINGS){text(TOP+23,battle.buildings[i].team?"FORT HP ":"HOME HP ");number(TOP+31,battle.buildings[i].hp);}}
    if(battle.result)text(TOP+23,battle.result==1?"VICTORY    ":"DEFEAT     ");
    if(selected<UNIT_COUNT && battle.hp[selected]){text(BOTTOM,unitName(units[selected].type));text(BOTTOM+9,"HP");BOTTOM[11]=sc('0'+battle.hp[selected]/10);BOTTOM[12]=sc('0'+battle.hp[selected]%10);}else text(BOTTOM,"NO UNIT");
    p=BOTTOM+14;if(!canWork()){text(p,command==3?"MOVE ATK [STOP]":command==4?"MOVE [ATK] STOP":"[MOVE] ATK STOP");return;}text(p,command==0?"[MOVE] CHOP BUILD STOP":command==1?"MOVE [CHOP] BUILD STOP":command==2?"MOVE CHOP [BUILD] STOP":"MOVE CHOP BUILD [STOP]");
}
static void effect(void){
    unsigned char i,g,x,y,p,shift,*v;
    if(!battle.fxLife || battle.fxX<vx || battle.fxX>=vx+20 || battle.fxY<vy || battle.fxY>=vy+11)return;
    i=at(battle.fxX,battle.fxY);g=i<UNIT_COUNT?UNIT_GLYPH+i*4:world[index(battle.fxX,battle.fxY)]*4;memcpy(tilebuf,FONT+(unsigned int)g*8,32);
    for(y=4;y<12;y++)for(x=1;x<7;x++){
        p=battle.fxKind==1?(y==7 || (x==6 && (y==6 || y==8))):(x==y-4 || x==11-y);
        if(p){v=tilebuf+((y/8)*2+x/4)*8+y%8;shift=6-(x%4)*2;*v=(*v&~(3<<shift))|(3<<shift);}
    }
    memcpy(FONT+116*8,tilebuf,32);cell(battle.fxX,battle.fxY,116);
}
static void actors(void){unsigned char i,g;
    for(i=0;i<UNIT_COUNT;i++)if(battle.hp[i] && units[i].x>=vx && units[i].x<vx+20 && units[i].y>=vy && units[i].y<vy+11){unitGlyph(i);cell(units[i].x,units[i].y,(UNIT_GLYPH+i*4)|(units[i].team?128:0));}
    effect();
    if(cx>=vx && cx<vx+20 && cy>=vy && cy<vy+11){
        i=at(cx,cy);g=i<UNIT_COUNT?UNIT_GLYPH+i*4:world[index(cx,cy)]*4;memcpy(tilebuf,FONT+(unsigned int)g*8,32);
        if(frame&16){tilebuf[0]=tilebuf[8]=tilebuf[23]=tilebuf[31]=255;for(i=0;i<8;i++){tilebuf[i]|=0xC0;tilebuf[i+16]|=0xC0;tilebuf[i+8]|=3;tilebuf[i+24]|=3;}}
        memcpy(FONT+CURSOR_GLYPH*8,tilebuf,32);cell(cx,cy,CURSOR_GLYPH);
    }
}
static void draw(void){
    unsigned char x,y,g,b;unsigned int z;
    for(y=0;y<11;y++)for(x=0;x<20;x++){z=index(vx+x,vy+y);g=world[z]*4;b=C_NONE;if(world[z]>=7 && world[z]<=16)b=cBuildingAt(&battle,vx+x,vy+y);if(b<C_BUILDINGS && battle.buildings[b].team)g|=128;cell(vx+x,vy+y,g);}
    actors();
    hud();dirty=0;
}
static void issue(void){
    unsigned char i=at(cx,cy),b;Unit *u;
    if(i<UNIT_COUNT && !units[i].team){selected=i;if(!canWork() && command!=3)command=0;dirty=1;return;}
    if(selected>=UNIT_COUNT || !battle.hp[selected] || battle.result)return;u=units+selected;
    if(command==3){cStop(&battle,units,selected);return;}
    if(u->type!=VILLAGER && (command==0 || command==4)){
        b=cBuildingAt(&battle,cx,cy);
        if(i<UNIT_COUNT && cAttack(&battle,units,selected,i)){command=4;return;}
        if(b<C_BUILDINGS && cAttack(&battle,units,selected,C_BUILDING+b)){command=4;return;}
        if(command==4)return;
    }
    if(command && u->type)return;
    if(command==0 && !passable(cx,cy))return;
    if(command==1 && world[index(cx,cy)]!=1)return;
    if(command==2 && (cx>=31 || cy>=31 || !passable(cx,cy) || !passable(cx+1,cy) || !passable(cx,cy+1) || !passable(cx+1,cy+1) || at(cx,cy)!=255 || at(cx+1,cy)!=255 || at(cx,cy+1)!=255 || at(cx+1,cy+1)!=255 || wood<40))return;
    cStop(&battle,units,selected);u->order=command+1;u->tx=cx;u->ty=cy;u->work=0;dirty=1;
}
/* Deliberately simple local sandbox movement, not the future online simulation. */
static void demo(void){
    unsigned char i,nx,ny,distance;Unit *u;
    tick++;cStep(&battle,units,world);if(selected<UNIT_COUNT && !battle.hp[selected])selected=255;dirty=1;
    for(i=0;i<UNIT_COUNT;i++){
        u=units+i;if(!battle.hp[i] || !u->order)continue;if(u->order==C_ATTACK && cInRange(&battle,units,world,i))continue;
        distance=(u->x>u->tx?u->x-u->tx:u->tx-u->x)+(u->y>u->ty?u->y-u->ty:u->ty-u->y);
        if((u->order==2 || u->order==3) && distance<=1){
            if(++u->work<4)continue;
            if(u->order==2 && world[index(u->tx,u->ty)]==1){world[index(u->tx,u->ty)]=2;wood+=10;}
            if(u->order==3 && wood>=40 && u->tx<31 && u->ty<31 && passable(u->tx,u->ty) && passable(u->tx+1,u->ty) && passable(u->tx,u->ty+1) && passable(u->tx+1,u->ty+1) && at(u->tx,u->ty)==255 && at(u->tx+1,u->ty)==255 && at(u->tx,u->ty+1)==255 && at(u->tx+1,u->ty+1)==255){
                if(cAddHouse(&battle,u->tx,u->ty,u->team)!=C_NONE){wood-=40;world[index(u->tx,u->ty)]=7;world[index(u->tx+1,u->ty)]=8;world[index(u->tx,u->ty+1)]=9;world[index(u->tx+1,u->ty+1)]=10;}
            }
            u->order=0;dirty=1;continue;
        }
        if(!distance){u->order=0;continue;}
        nx=u->x;ny=u->y;
        if(nx!=u->tx){if(nx<u->tx)nx++;else nx--;}
        if(nx==u->x || !passable(nx,ny) || at(nx,ny)!=255){nx=u->x;if(ny<u->ty)ny++;else if(ny>u->ty)ny--;}
        if(passable(nx,ny) && at(nx,ny)==255){u->x=nx;u->y=ny;dirty=1;}
    }
}
static void help(void){
    unsigned char n=0,i;P(559)=0;P(0xD40E)=0;DL[n++]=0x70;DL[n++]=0x70;DL[n++]=0x70;DL[n++]=0x42;DL[n++]=0;DL[n++]=0x90;for(i=1;i<24;i++)DL[n++]=2;DL[n++]=0x41;DL[n++]=0;DL[n++]=0x95;memset(SCREEN,0,960);
    text(SCREEN+84,"ATARI RTS - LOCAL SKIRMISH");text(SCREEN+164,"JOYSTICK / ARROWS: CURSOR AND SCROLL");text(SCREEN+244,"FIRE / SPACE: SELECT OR ISSUE ORDER");text(SCREEN+324,"SELECT: CYCLE AVAILABLE ORDERS");text(SCREEN+404,"M C B X: MOVE CHOP BUILD STOP");text(SCREEN+444,"A: ATTACK  R: RESTART SKIRMISH");text(SCREEN+484,"BUILD HOUSE: 40 WOOD  CHOP: +10 WOOD");text(SCREEN+564,"DESTROY THE ENEMY FORT TO WIN");text(SCREEN+644,"START / ESC: BACK TO GAME");text(SCREEN+764,"LOCAL SANDBOX - NO NETWORK YET");P(756)=0x80;P(0xD40E)=0x40;P(559)=34;
}
static void startGame(void){memcpy(world,initialWorld,1024);memcpy(units,initialUnits,sizeof(units));cInit(&battle,units);wood=120;food=85;tick=0;cx=5;cy=6;vx=0;vy=3;selected=command=0;dirty=1;}
int main(void){
    unsigned char stick,fire,console,key=0,dx,dy,lastFrame,i;
    memcpy((void*)0x8000,(void*)0xE000,1024);memcpy(FONT,initialFont,1024);startGame();display();draw();
    for(;;){
        lastFrame=P(20);while(P(20)==lastFrame){}frame++;
        console=P(0xD01F)&7;fire=P(644);stick=P(632);key=0;if(kbhit())key=cgetc();if(key)lastKey=key;
        if((!(console&1) && (previousConsole&1)) || key==27){modal^=1;if(modal)help();else{display();dirty=1;}}
        if(!modal){
            if(key=='r' || key=='R')startGame();
            if((!(console&2) && (previousConsole&2)) || key=='\t'){command=canWork()?((command+1)&3):(command==0?4:command==4?3:0);dirty=1;}
            if(key=='m' || key=='M'){command=0;dirty=1;}if((key=='c' || key=='C') && canWork()){command=1;dirty=1;}if((key=='b' || key=='B') && canWork()){command=2;dirty=1;}if((key=='a' || key=='A') && selected<UNIT_COUNT && !canWork()){command=4;dirty=1;}if(key=='x' || key=='X'){command=3;cStop(&battle,units,selected);dirty=1;}
            dx=cx;dy=cy;
            if(repeat)repeat--;
            if(!repeat && stick!=15){if(!(stick&4) && cx)cx--;if(!(stick&8) && cx<31)cx++;if(!(stick&1) && cy)cy--;if(!(stick&2) && cy<31)cy++;repeat=5;}
            if(stick==15)repeat=0;
            if(key==28 && cy)cy--;if(key==29 && cy<31)cy++;if(key==30 && cx)cx--;if(key==31 && cx<31)cx++;
            if(cx<vx)vx=cx;if(cx>=vx+20)vx=cx-19;if(cy<vy)vy=cy;if(cy>=vy+11)vy=cy-10;
            if(cx!=dx || cy!=dy)dirty=1;
            if((!fire && previousFire) || key==' '){issue();dirty=1;}
            for(i=0;i<UNIT_COUNT;i++)if(battle.flash[i] && !--battle.flash[i])dirty=1;
            if(battle.fxLife && !--battle.fxLife)dirty=1;
            if(!(frame&3) && !dirty && battle.fxLife)actors();else if(!(frame&15) && !dirty)actors();
            if(!(frame&31))demo();
            if(dirty)draw();
        }
        previousConsole=console;previousFire=fire;
    }
}

