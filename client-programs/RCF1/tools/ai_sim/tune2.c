/* Pass232: one AI car alone (no rubber band), per difficulty/personality.
 * Reports pace, off-road share and steering smoothness. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_ai.h"
typedef struct { uint8_t react,pace_scale,top_cut,dead_add,band_scale,err_scale,mistake_scale; } AiSkill;
extern AiSkill skill_tab[3];
static uint8_t map[16384];
void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){ memcpy(dst,&map[ty*128+tx],n); }
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){ return map[ty*128+tx]; }
void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *d){ for(int dx=0;dx<4;dx++) for(int dy=0;dy<4;dy++) d[dx*4+dy]=map[(oy+dy)*128+ox+dx]; }
int main(int argc,char**argv){
    int diff=argc>1?atoi(argv[1]):1, pers=argc>2?atoi(argv[2]):0, frames=argc>3?atoi(argv[3]):7200;
    FILE *f=fopen("../../assets/track_map.bin","rb"); if(fread(map,1,16384,f)!=16384) return 1; fclose(f);
    RcpAiSetDifficulty((uint8_t)diff);
    if(getenv("SK")){ int v[7]; sscanf(getenv("SK"),"%d,%d,%d,%d,%d,%d,%d",&v[0],&v[1],&v[2],&v[3],&v[4],&v[5],&v[6]);
        AiSkill k={v[0],v[1],v[2],v[3],v[4],v[5],v[6]}; skill_tab[diff]=k; }
    RcpCar c; RcpAi ai; RcpProgress pg; RcpCarSetup s={0,0,0,0};
    RcpCarInit(&c,590,976,0x40); RcpProgressInit(&pg,&c); RcpAiInit(&ai,(uint8_t)pers);
    long spd=0,thr=0; int dirchg=0; int prev=pg.lap,start=0,best=99999,laps=0,off=0,wall=0,presses=0,pressfr=0,fastrev=0,lastdir=0,idle=99,resp=0;
    FILE *tr=getenv("TRACE")?fopen("trace.csv","w"):0;
    for(int fr=0;fr<frames;fr++){
        uint8_t st=ai.stuck;
        uint8_t in=RcpAiDrive(&ai,&c,&pg,0,1,RcpProgressValue(&pg));
        if(ai.stuck==0 && st>=149) resp++;
        int d=(in&RCP_IN_RIGHT)?1:(in&RCP_IN_LEFT)?-1:0;
        if(d){ pressfr++; if(idle>0) presses++; if(lastdir && d!=lastdir && idle<4) fastrev++; if(lastdir && d!=lastdir) dirchg++; lastdir=d; idle=0; } else idle++;
        spd+=c.speed; thr+=(in&RCP_IN_THROTTLE)!=0;
        RcpCarUpdate(&c,&s,in,(uint8_t)fr);
        RcpProgressUpdate(&pg,&c);
        off+=(c.surf_left>=2)||(c.surf_right>=2); wall+=c.contact;
        if(tr) fprintf(tr,"0,%d,%d,%d,%d,%d,%d,%d\n",fr,c.x,c.y,c.heading,c.speed,c.slip,in);
        if(pg.lap>prev){ if(pg.lap>=2){int t=fr-start; if(t<best)best=t; laps++;} start=fr; }
        prev=pg.lap;
    }
    printf("diff%d pers%d best %.2fs laps %d off %.1f%% wall %d respawn %d | presses/s %.1f avg-press %.1ffr fast-reversals %d L<->R/s %.2f | avg speed %.1f throttle %.0f%% |slip| ?\n",
        diff,pers,best/60.0,laps,off*100.0/frames,wall,resp,presses*60.0/frames,presses?(double)pressfr/presses:0,fastrev,dirchg*60.0/frames,(double)spd/frames,thr*100.0/frames);
    if(tr) fclose(tr);
    return 0;
}
