#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.c"

static uint8_t *series_ro;
static unsigned series_ro_size;
int __flash_read(unsigned off,void *out,unsigned n){
    if(off<0x40000||off-0x40000>series_ro_size||n>series_ro_size-(off-0x40000))return -1;
    memcpy(out,series_ro+off-0x40000,n);return 0;
}
#define REQUIRE(c) do{if(!(c)){fprintf(stderr,"line%u: %s, fault=%x\n",__LINE__,#c,model_fault);return 1;}}while(0)

int main(int argc,char **argv){
    if(argc!=2)return 2;
    FILE *f=fopen(argv[1],"rb");if(!f)return 2;
    fseek(f,0,SEEK_END);series_ro_size=(unsigned)ftell(f);rewind(f);
    series_ro=malloc(series_ro_size);if(!series_ro)return 2;
    if(fread(series_ro,1,series_ro_size,f)!=series_ro_size)return 2;
    fclose(f);
    native_ro_prepare();
    REQUIRE(!model_fault);
    unsigned cases=0;
    for(unsigned side=0;side<2;side++)for(unsigned wins=0;wins<4;wins++){
        memset(host_input,0,sizeof(host_input));
        host_input[9]=1;host_input[16]=4;host_input[18]=11;host_input[19]=10;
        host_input[21]=1;host_input[25]=NHL_FEATURE_PLAYOFF;
        native_series_w[side]=(uint8_t)wins;
        native_series_w[side^1]=3;
        native_reset(42);
        REQUIRE(!model_fault&&g.OptPlayMode==1&&g.playoffRoundIdx==3);
        REQUIRE(g.gsflags[0]==0); /* Series wins must not overwrite orientation. */
        g.gsp=2;g.tmscore[side]=1;g.tmscore[side^1]=0;
        for(unsigned o=0;o<12;o++){
            g.position[o]=(o%6)?1:0;g.pflags[o]|=8;
        }
        clockcont_0();
        REQUIRE(!model_fault);
        REQUIRE(g.asscur[side*6+1]==(wins==3?astanley:ascore));
        REQUIRE(g.asscur[(side^1)*6+1]!=astanley);
        if(wins==3)for(unsigned o=0;o<12;o++)REQUIRE(!(g.pflags[o]&8));
        native_next_period();
        REQUIRE(!model_fault&&native_finished);
        REQUIRE(native_series_w[side]==wins+1&&native_series_w[side^1]==3);
        /* Starting the next game clears a finished series; otherwise its wins survive. */
        native_reset(43);
        REQUIRE(!model_fault);
        REQUIRE(native_series_w[side]==(wins==3?0:wins+1));
        REQUIRE(native_series_w[side^1]==(wins==3?0:3));
        cases++;
    }
    for(unsigned side=0;side<2;side++){
        native_series_w[side]=3;native_series_w[side^1]=2;
        native_reset(44);g.gsp=2;g.tmscore[0]=g.tmscore[1]=1;
        for(unsigned o=0;o<12;o++)g.pflags[o]|=8;
        clockcont_0();
        REQUIRE(!model_fault);
        for(unsigned o=0;o<12;o++)REQUIRE(g.pflags[o]&8);
        native_next_period();
        REQUIRE(!model_fault&&!native_finished&&g.gsp==3);
        REQUIRE(native_series_w[side]==3&&native_series_w[side^1]==2);
        cases++;
    }
    free(series_ro);
    printf("{\"passed\":true,\"controlled_cases\":%u,\"both_winners_checked\":true,\"normal_and_clinching_wins_checked\":true,\"tied_regulation_continues_to_overtime\":true,\"model_fault\":0}\n",cases);
    return 0;
}
