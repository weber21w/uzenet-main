/* Land every fighter's falling special moves on every opponent, once with
 * the build's choice and once with each of the opponent's own fall clips
 * (its knockdowns, its own specials' falls and its rising-slash falls).
 * Reports the field the victim is free again, how far it travelled and the
 * damage. Output: [attacker,special,defender,candidate,free,push,damage],...
 * Candidate -1 is the reaction the build already selects; the defender equal
 * to the attacker is the mirror match, whose clips are the arcade's own. */
#define SS4_SPECIAL_PROBE 1
int ss4_special_probe=-1;
#include "../fifo_display/game.c"
#include <stdio.h>
static int run(unsigned a,unsigned d,uint8_t special,unsigned gap,int *v,int *push,int *dmg){
    game_player=a;game_opponent=d;GameReset();game_prefight=0;
    game.fighter[0].x=120;game.fighter[1].x=120+gap;game.fighter[0].face=0;game.fighter[1].face=1;
    Ss4State(0,G_IDLE,SS4_IDLE);Ss4State(1,G_IDLE,SS4_IDLE);
    for(unsigned n=0;n<4;n++)GameStep(0,0);
    ss4[0].motion=game.motion[0].qcf.timer=0;game.special_strength[0]=special;game.normal_move[0]=2;
    Ss4State(0,G_UPPERCUT,BYTE(ss4_direct_specials[special].clip));Ss4Apply(0,ss4[0].frame.height,0);
    int x0=game.fighter[1].x,last=-1,hp0=game.fighter[1].hp,first=-1,fell=0;
    for(int t=0;t<300;t++){
        Fighter *f=game.fighter+1;
        if(f->hp!=hp0&&first<0)first=t;
        if(f->state==G_FALL)fell=1;
        if(f->state!=G_IDLE&&f->state!=G_CROUCH&&f->state!=G_WALK)last=t;
        GameStep(0,0);
    }
    *v=first<0?-1:last+1-first;*push=(game.fighter[1].x-x0)*2;*dmg=hp0-game.fighter[1].hp;
    return fell&&first>=0;
}
static unsigned candidates(unsigned d,int *out){
    unsigned n=0;
    out[n++]=SS4_KNOCKDOWN;out[n++]=SS4_FALL;
    for(unsigned m=0;m<4;m++)for(unsigned b=0;b<4;b++){
        uint8_t s=BYTE(ss4_special_lookup[d][m][b]);
        if(s>=SS4_SYSTEM_BASE)continue;
        uint8_t fall=BYTE(ss4_direct_specials[s].fall);
        for(unsigned p=0;p<6;p++)if(fall>>p&1)out[n++]=BYTE(ss4_direct_specials[s].reaction[p]);
    }
    for(unsigned a=0;a<2;a++)for(unsigned s=0;s<3;s++){
        int clip=-1;
        for(unsigned p=0;p<4;p++){uint8_t c=BYTE(ss4_rising_reactions[d][a][s][p]);if(c!=255)clip=c;}
        if(clip>=0)out[n++]=clip;
    }
    /* Each clip once. */
    unsigned k=0;
    for(unsigned i=0;i<n;i++){unsigned j=0;while(j<k&&out[j]!=out[i])j++;if(j==k)out[k++]=out[i];}
    return k;
}
int main(void){
    static const unsigned gaps[]={16,24,36};
    printf("[");int first=1;
    for(unsigned a=2;a<13;a++){
        uint8_t seen[256]={0};
        for(unsigned m=0;m<4;m++)for(unsigned b=0;b<4;b++){
            uint8_t s=BYTE(ss4_special_lookup[a][m][b]);
            if(s>=SS4_SYSTEM_BASE||seen[s])continue;
            seen[s]=1;
            int v,p,dm,g=-1;
            ss4_special_probe=-1;
            for(unsigned n=0;n<3&&g<0;n++)if(run(a,a,s,gaps[n],&v,&p,&dm))g=n;
            if(g<0)continue;
            printf("%s[%u,%u,%u,-1,%d,%d,%d]",first?"":",",a,s,a,v,p,dm);first=0;
            for(unsigned d=0;d<13;d++){
                if(d==a)continue;
                int list[64];unsigned count=candidates(d,list);
                for(int c=-1;c<(int)count;c++){
                    ss4_special_probe=c<0?-1:list[c];
                    if(!run(a,d,s,gaps[g],&v,&p,&dm))v=p=-9999;
                    printf(",[%u,%u,%u,%d,%d,%d,%d]",a,s,d,c<0?-1:list[c],v,p,dm);
                }
            }
        }
    }
    printf("]\n");return 0;
}
