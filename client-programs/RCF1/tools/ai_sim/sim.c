/* Pass 225 host race simulator: real track map + surfaces, real physics,
 * AI and contact code (the same C files the AVR build uses). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "car_physics.h"
#include "rcp_ai.h"
#include "rcp_contact.h"
#include "assets/ai_line.h"

static uint8_t map[16384];
void RcpMapRead(uint8_t tx,uint8_t ty,uint8_t n,uint8_t *dst){ memcpy(dst,&map[ty*128+tx],n); }
uint8_t RcpMapReadU8(uint8_t tx,uint8_t ty){ return map[ty*128+tx]; }
void RcpMapReadWindow(uint8_t ox,uint8_t oy,uint8_t *d){ for(int dx=0;dx<4;dx++) for(int dy=0;dy<4;dy++) d[dx*4+dy]=map[(oy+dy)*128+ox+dx]; }

static const uint16_t grid[4][2]={{592,976},{624,944},{664,976},{696,944}};

int main(int argc,char**argv){
    int frames=argc>1?atoi(argv[1]):3600;
    int player_ai=argc>2?atoi(argv[2]):2;     /* personality for car 0, -1 = parked */
    int ncars=argc>3?atoi(argv[3]):4;
    int difficulty=argc>4?atoi(argv[4]):RCP_AI_DIFFICULTY_EASY;
    RcpAiSetDifficulty((uint8_t)difficulty);
    FILE *f=fopen("../../assets/track_map.bin","rb"); fread(map,1,16384,f); fclose(f);
    FILE *tr=fopen("trace.csv","w");
    RcpCar car[4]; RcpAi ai[4]; RcpProgress pg[4]; RcpCarSetup setup={0,0,0,0};
        int lapstart[4]={0},best[4]={99999,99999,99999,99999},laps[4]={0};
    int walls[4]={0},grass[4]={0},resp[4]={0},hits[4]={0},prevlap[4];
    for(int i=0;i<ncars;i++){
        RcpCarInit(&car[i],grid[i][0],grid[i][1],0x40);
        RcpProgressInit(&pg[i],&car[i]);
        RcpAiInit(&ai[i],(uint8_t)(i==0?(player_ai<0?0:player_ai):(i-1)%RCP_AI_PERSONALITIES));
        prevlap[i]=pg[i].lap;
    }
    for(int fr=0;fr<frames;fr++){
        int16_t pv=RcpProgressValue(&pg[0]);
        for(int i=0;i<ncars;i++){
            uint8_t in=0, st=ai[i].stuck;
            if(i>0 || player_ai>=0) in=RcpAiDrive(&ai[i],car,pg,(uint8_t)i,(uint8_t)ncars,pv);
            if(ai[i].stuck==0 && st>=149) resp[i]++;
            RcpCarUpdate(&car[i],&setup,in,(uint8_t)fr);
            walls[i]+=car[i].contact;
            grass[i]+=(car[i].surf_left>=2)||(car[i].surf_right>=2);
        }
        uint8_t mask; uint8_t s=RcpCarsCollide(car,(uint8_t)ncars,&mask);
        for(int i=0;i<ncars;i++){ if(s && (mask>>i&1)) hits[i]++; }
        for(int i=0;i<ncars;i++){
            RcpProgressUpdate(&pg[i],&car[i]);
            if(pg[i].lap!=prevlap[i]){
                if(pg[i].lap>prevlap[i]){
                    if(pg[i].lap>=2){ int t=fr-lapstart[i]; if(t<best[i])best[i]=t; laps[i]++; }
                    lapstart[i]=fr;
                }
                prevlap[i]=pg[i].lap;
            }
            fprintf(tr,"%d,%d,%d,%d,%d,%d,%d,%d%c",i,fr,car[i].x,car[i].y,car[i].heading,car[i].speed,car[i].slip,pg[i].wp,i==ncars-1?'\n':',');
        }
    }
    for(int i=0;i<ncars;i++)
        printf("car%d pers%d diff%d laps %d best %.2fs wallfr %d offroadfr %d respawn %d hitfr %d prog %d\n",i,ai[i].pers,difficulty,laps[i],best[i]/60.0,walls[i],grass[i],resp[i],hits[i],RcpProgressValue(&pg[i]));
    fclose(tr);
    return 0;
}
