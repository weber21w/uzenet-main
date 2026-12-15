/* Instrumented native CPU/SPI test. The production ROM is never patched. */
#include "spring_symbols.h"
#include "cu_types.h"
#include "cu_avr.h"
#include "cu_ctr.h"
#include "cu_spir.h"
#include "filesys.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static cu_state_cpu_t *cpu;
static unsigned steps,commits,changes,reanchors,started,skip,inflight,pending;
static unsigned field_change,field_commit,start_cycle,commit_cycles,max_commit_cycles;
static unsigned all_four,not_four;
unsigned jnb_spring_stress_stop;
static unsigned stop_step;
static unsigned char rows[272][2032];
static unsigned read8(unsigned a){return cpu->sram[a&4095];}
static void write8(unsigned a,unsigned v){cpu->sram[a&4095]=v;}
static void write16(unsigned a,unsigned v){write8(a,v);write8(a+1,v>>8);}
void jnb_spring_stress_hook(unsigned pc){
    if(read8(S_STAGE)!=3)return;
    if(pc==PC_STEP){
        if(steps==stop_step){jnb_spring_stress_stop=1;return;}
        if(!started){
            started=1;write8(S_TEAMS,0);write8(S_ENABLED,15);
            write16(S_PLAYER,144*64);write16(S_PLAYER+2,208*64);
            write16(S_PLAYER+4,0);write16(S_PLAYER+6,64);
            write8(S_PLAYER+9,32);write8(S_PLAYER+10,0);
            write8(S_PLAYER+12,3);write8(S_PLAYER+13,0);
        }
        /* Keep the three shadow rabbits alongside the real neutral P0.
         * P0's trajectory/camera remain natural. Each shadow then executes its
         * real bot input and physics for this step. Same team prevents stomps. */
        for(unsigned k=1;k<4;k++){
            unsigned p=S_PLAYER+k*14;
            for(unsigned i=0;i<14;i++)write8(p+i,read8(S_PLAYER+i));
            unsigned x=read8(S_PLAYER)|(read8(S_PLAYER+1)<<8);
            write16(p,x+2*k*64);
        }
        steps++;
    }else if(pc==PC_COMMIT && started){
        commits++;pending=read8(S_SPRING)!=read8(S_SHOWN);
        changes+=pending;inflight=1;start_cycle=cpu->cycle;
        unsigned n=0;
        for(unsigned k=0;k<4;k++)n+=read8(S_SPRITES+k*SPRITE_BYTES+4)!=0;
        if(n==4)all_four++;else not_four++;
        if(skip)write8(S_SHOWN,read8(S_SPRING));
    }
}
static void shot(const char *path){
    FILE *f=fopen(path,"wb");if(!f)return;
    fprintf(f,"P6\n508 272\n255\n");
    for(unsigned y=0;y<272;y++)for(unsigned x=0;x<508;x++){
        unsigned c=rows[y][x*4];
        fputc((c&7)*255/7,f);fputc(((c>>3)&7)*255/7,f);fputc((c>>6)*255/3,f);
    }
    fclose(f);
}
int main(int argc,char **argv){
    if(argc!=6)return 2;
    unsigned target=atoi(argv[2]);skip=atoi(argv[3]);stop_step=120+target;
    cpu=cu_avr_get_state();char name[128];filesys_setpath(argv[1],name,sizeof name);
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    memset(cpu->crom,255,sizeof cpu->crom);fseek(f,512,SEEK_SET);
    fread(cpu->crom,1,61440,f);fclose(f);
    cu_spir_set_size(64);cu_avr_autofuse(FALSE);cu_avr_reset();cu_ctr_setsnes(0,0);
    FILE *csv=fopen(argv[4],"w");if(!csv)return 2;
    fprintf(csv,"field,steps,commits,colored_samples,nonblack_samples,blank,spring_change_commit,commit_overlap,spring_frame\n");
    unsigned frame=0,ready=0,play_fields=0,measured=0,color=0,nonblack=0;
    unsigned black=0,zero=0,group[2]={0},group_black[2]={0};
    unsigned under=0,last_under=0,start_under=0,start_steps=0,start_commits=0,start_changes=0;
    unsigned start_four=0,start_not_four=0,longest=0,streak=0,first_black=0;
    unsigned char previous[56];unsigned long long hash=1469598103934665603ULL;
    unsigned shot_mask=0;
    while(frame<20000 && !jnb_spring_stress_stop){
        unsigned r=cu_avr_run();
        if(jnb_spring_stress_stop)break; /* Discard the final partial field. */
        unsigned u=read8(S_UNDER);under+=(u-last_under)&255;last_under=u;
        if(inflight){
            field_change|=pending;field_commit=1;
            if(!read8(S_LOADING)){
                unsigned duration=(unsigned)(cpu->cycle-start_cycle);
                if(duration>max_commit_cycles)max_commit_cycles=duration;
                commit_cycles+=duration;inflight=0;
            }
        }
        if(r&CU_GET_ROW){
            const cu_row_t *row=cu_avr_get_row();
            if(row->pno<272)memcpy(rows[row->pno],row->pixels,2032);
            for(unsigned x=100;x<440;x+=4){unsigned p=row->pixels[x*4];nonblack+=p!=0;color+=p!=0 && p!=255;}
        }
        if(r&CU_GET_FRAME){
            frame++;
            if(!ready && read8(S_LOADED) && read8(S_STAGE)==5)ready=frame;
            if(ready && frame==ready+30)cu_ctr_setsnes(0,8);
            if(ready && frame==ready+40)cu_ctr_setsnes(0,0);
            if(started){
                play_fields++;
                if(!start_steps && steps>=120){
                    start_under=under;start_steps=steps;start_commits=commits;start_changes=changes;
                    start_four=all_four;start_not_four=not_four;commit_cycles=max_commit_cycles=0;
                }else if(start_steps){
                    unsigned blank=color==0;measured++;black+=blank;zero+=nonblack==0;
                    group[field_change]++;group_black[field_change]+=blank;
                    streak=blank?streak+1:0;if(streak>longest)longest=streak;
                    if(blank && !first_black)first_black=measured;
                    fprintf(csv,"%u,%u,%u,%u,%u,%u,%u,%u,%u\n",measured,steps-start_steps,commits-start_commits,color,nonblack,blank,field_change,field_commit,read8(S_SPRING));
                    unsigned bit=blank?2:1;
                    if(!(shot_mask&bit)){
                        char path[1024];snprintf(path,sizeof path,"%s-%s.ppm",argv[5],blank?"blank":"visible");shot(path);shot_mask|=bit;
                    }
                    /* Field-sampled world hash is diagnostic only: timing changes
                     * can shift the sample relative to game-step boundaries. */
                    for(unsigned k=0;k<56;k++){previous[k]=read8(S_PLAYER+k);hash=(hash^previous[k])*1099511628211ULL;}
                    if(!(measured%500)){fprintf(stderr,"%s fields=%u blank=%u changes=%u\n",skip?"control":"animated",measured,black,changes-start_changes);fflush(stderr);}
                }
            }
            color=nonblack=field_change=field_commit=0;
            if(!(frame%2000) && !started){fprintf(stderr,"boot field=%u stage=%u loaded=%u\n",frame,read8(S_STAGE),read8(S_LOADED));fflush(stderr);}
        }
    }
    fclose(csv);
    unsigned world=2166136261u;
    for(unsigned k=0;k<56;k++)world=(world^read8(S_PLAYER+k))*16777619u;
    for(unsigned k=0;k<4;k++){
        world=(world^read8(S_HOLD+k))*16777619u;
        world=(world^read8(S_ROAM+k))*16777619u;
        world=(world^read8(S_DIST+k))*16777619u;
    }
    world=(world^read8(S_SEED))*16777619u;world=(world^read8(S_SEED+1))*16777619u;
    world=(world^read8(S_SPRING))*16777619u;world=(world^read8(S_TICK))*16777619u;
    fprintf(stderr,"fixture total steps=%u (target=%u), first/full-field boundary step=%u\n",steps,stop_step,start_steps);
    printf("{\"fields\":%u,\"blank_fields\":%u,\"strict_zero_fields\":%u,\"longest_blank_streak\":%u,\"first_blank_field\":%u,\"steps\":%u,\"commits\":%u,\"spring_change_commits\":%u,\"fields_overlapping_spring_change\":%u,\"blank_overlapping_spring_change\":%u,\"other_fields\":%u,\"blank_other_fields\":%u,\"four_sprite_commits\":%u,\"other_sprite_commits\":%u,\"audio_underruns\":%u,\"max_commit_cycles\":%u,\"final_world_hash\":\"%08x\",\"field_sample_hash\":\"%016llx\",\"skip_spring_pointer_updates\":%s}\n",
        measured,black,zero,longest,first_black,steps-start_steps,commits-start_commits,changes-start_changes,
        group[1],group_black[1],group[0],group_black[0],all_four-start_four,not_four-start_not_four,under-start_under,max_commit_cycles,world,hash,skip?"true":"false");
    return jnb_spring_stress_stop && steps==stop_step?0:1;
}
