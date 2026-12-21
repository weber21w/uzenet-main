#include <assert.h>
#include <stdio.h>
#include "../fifo_display/original_normal_data.h"
int main(void){
    FILE *f=fopen("build/recovered-combat/scheduler-vectors.txt","r");assert(f);
    unsigned mask,phase,pending,nextphase,nextpending,skip,n=0;
    while(fscanf(f,"%u %u %u %u %u %u",&mask,&phase,&pending,&nextphase,&nextpending,&skip)==6){
        OriginalSpeed s={(uint8_t)phase,(uint8_t)pending};
        assert(OriginalSpeedFinish(&s,(uint16_t)mask)==skip);
        assert(s.phase==nextphase&&s.pending==nextpending);
        assert(OriginalSpeedBegin(&s)==1+nextpending&&!s.pending);n++;
    }
    fclose(f);assert(n>2000);printf("PASS: %u scheduler vectors\n",n);
    f=fopen("build/recovered-combat/normal-vectors.txt","r");assert(f);
    unsigned character,index,timer,nextindex,nexttimer;n=0;
    while(fscanf(f,"%u %u %u %u %u",&character,&index,&timer,&nextindex,&nexttimer)==5){
        OriginalNormal s={(uint8_t)index,(uint8_t)timer};
        if(OriginalNormalAdvance(&s))s.remaining=original_y_normal[character][s.entry].duration;
        assert(s.entry==nextindex&&s.remaining==nexttimer);n++;
    }
    fclose(f);assert(n);printf("PASS: %u original normal timer transitions\n",n);
    for(unsigned character_index=0;character_index<2;character_index++){
        f=fopen(character_index?"build/reference-timing/combat-ken/collision-check.csv":"build/reference-timing/combat-ryu/collision-check.csv","r");assert(f);
        unsigned v[18];n=0;
        for(;;){
            if(fscanf(f,"%u,",&v[0])!=1)break;
            for(unsigned i=1;i<17;i++)assert(fscanf(f,"%u,",&v[i])==1);
            assert(fscanf(f,"%u",&v[17])==1);
            OriginalOrigin a={(int16_t)v[3],(int16_t)v[4],(uint8_t)v[5]},b={(int16_t)v[6],(int16_t)v[7],(uint8_t)v[8]};
            OriginalBox ab={(int8_t)v[9],(int8_t)v[10],(int8_t)v[11],(uint8_t)v[12]},bb={(int8_t)v[13],(int8_t)v[14],(int8_t)v[15],(uint8_t)v[16]};
            assert(OriginalOverlap(a,ab,b,bb)==v[17]);n++;
        }
        fclose(f);assert(n);printf("PASS: %u original collision comparisons\n",n);
    }
    OriginalOrigin a={0,0,0},b={10,0,0};OriginalBox box={0,0,5,5};
    assert(!OriginalOverlap(a,box,b,box));b.x=9;assert(OriginalOverlap(a,box,b,box));
    puts("PASS: strict edge contact");
}
