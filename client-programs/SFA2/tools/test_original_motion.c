#include "../fifo_display/original_motion.h"
#include <stdio.h>
#include <assert.h>
int main(void){
    FILE *f=fopen("build/recovered-combat/motion-vectors.txt","r");assert(f);
    unsigned dp,dir,events,step,timer,timeout,result,next,remaining,n=0;
    while(fscanf(f,"%u %u %u %u %u %u %u %u %u",&dp,&dir,&events,&step,&timer,&timeout,&result,&next,&remaining)==9){
        OriginalMotion m={step,timer};unsigned actual=OriginalMotionStep(&m,dp,dir,events,timeout);
        if(actual!=result||m.step!=next||m.timer!=remaining){fprintf(stderr,"vector %u: got %u %u %u expected %u %u %u\n",n,actual,m.step,m.timer,result,next,remaining);return 1;}n++;
    }
    fclose(f);assert(n>1000);printf("PASS: %u original QCF/DP/QCB parser state transitions, including timeout and negative edge\n",n);
}
