/* Lix's centered 12x12 source goal, projected at 1/2 scale. Exercise the
   complete World_ExitAt path, especially the old trap-free v1 fallback. */
#define MEGALEMMINGS_HOST
#include <assert.h>
#include <stdio.h>
#include "../world.c"

int main(void){
    static const u16 centers[3][2]={{0,0},{31,23},{90,60}};
    unsigned version,flags,x,y,i,cases=0;
    for(version=1;version<=3;version++) for(flags=0;flags<4;flags++){
        u8 *h; unsigned n;
        memset(hostSpi,0,sizeof(hostSpi)); memset(loadChunk,0,sizeof(loadChunk));
        loadChunk[0]=96; loadChunk[2]=64; loadChunk[4]=(u8)flags; loadChunk[5]=255;
        h=hostSpi[UL_GADGET_DATA_BANK]+UL_GADGET_DATA_ADDR;
        memcpy(h,"GR34",4); h[5]=3; h[6]=(u8)version;
        for(i=0;i<3;i++){
            n=8+i*4; h[n]=(u8)centers[i][0]; h[n+1]=0;
            h[n+2]=(u8)centers[i][1]; h[n+3]=0;
        }
        for(y=0;y<64;y++) for(x=0;x<96;x++){
            u8 want=0;
            /* Deliberately broad code-3 prefilter; only exact goal geometry
               may authorize scoring, regardless of GR34 format version. */
            World_HostSetTrigger((u16)x,(u16)y,3);
            for(i=0;i<3;i++){
                int dx=(int)x-centers[i][0],dy=(int)y-centers[i][1];
                if(flags&1){ if(dx>48) dx-=96; if(dx< -48) dx+=96; }
                if(flags&2){ if(dy>32) dy-=64; if(dy< -32) dy+=64; }
                /* Independent source-pixel rectangle with exclusive right
                   and bottom endpoints, not the runtime's old convenience box. */
                if(2*dx>=-6 && 2*dx<6 && 2*dy>=-6 && 2*dy<6){ want=(u8)(i+1); break; }
            }
            assert(World_ExitAt((u16)x,(u16)y)==want); cases++;
        }
        h[5]=0;
        World_HostSetTrigger(10,10,3);
        assert(World_ExitAt(10,10)==0); cases++;
    }
    printf("PASS: %u source-rectangle exit contacts across v1/v2/v3, ownership, empty headers and torus seams\n",cases);
    return 0;
}
