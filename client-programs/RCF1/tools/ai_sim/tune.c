/* Single-car tuning: run one AI car alone for N frames with parameters
 * from argv, print best lap, off-road %, wall frames. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_ai.h"
#include "assets/ai_line.h"
typedef struct { uint8_t top,pace,look,dead,react,catch_,wander,err,aggro,lift; } AiPers;
extern AiPers rcp_ai_override; extern uint8_t rcp_ai_use_override;
static uint8_t map[16384];
void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){ memcpy(dst,&map[ty*128+tx],n); }
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){ return map[ty*128+tx]; }
void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *d){ for(int dx=0;dx<4;dx++) for(int dy=0;dy<4;dy++) d[dx*4+dy]=map[(oy+dy)*128+ox+dx]; }
int main(int argc,char**argv){
    FILE *f=fopen("../../assets/track_map.bin","rb"); if(fread(map,1,16384,f)!=16384) return 1; fclose(f);
    AiPers p={75,255,2,4,1,8,0,0,0,64};
    if(argc>1){ p.top=atoi(argv[1]);p.pace=atoi(argv[2]);p.look=atoi(argv[3]);p.dead=atoi(argv[4]);p.react=atoi(argv[5]);p.catch_=atoi(argv[6]);p.lift=atoi(argv[7]);}
    rcp_ai_override=p; rcp_ai_use_override=1;
    RcpCar c; RcpAi ai; RcpProgress pg; RcpCarSetup s={0,0,0,0};
    RcpCarInit(&c,590,976,0x40); RcpProgressInit(&pg,&c); RcpAiInit(&ai,0);
    int prev=pg.lap, start=0, best=99999, off=0, wall=0, laps=0;
    FILE *tr=getenv("TRACE")?fopen("trace.csv","w"):0;
    for(int fr=0;fr<60*120;fr++){
        uint8_t in=RcpAiDrive(&ai,&c,&pg,0,1,0);
        RcpCarUpdate(&c,&s,in,(uint8_t)fr);
        RcpProgressUpdate(&pg,&c);
        off+=(c.surf_left>=2)||(c.surf_right>=2); wall+=c.contact;
        if(tr) fprintf(tr,"0,%d,%d,%d,%d,%d,%d,%d\n",fr,c.x,c.y,c.heading,c.speed,c.slip,pg.wp);
        if(pg.lap>prev){ if(pg.lap>=2){int t=fr-start; if(t<best)best=t; laps++;} start=fr; }
        prev=pg.lap;
    }
    printf("best %.2f laps %d off %.1f%% wall %d\n",best/60.0,laps,off*100.0/7200,wall);
    if(tr) fclose(tr);
    return 0;
}
