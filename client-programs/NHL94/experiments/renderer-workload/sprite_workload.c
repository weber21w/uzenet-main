#include "sprite_workload.h"
#include <string.h>

static void split(uint8_t *r,uint8_t *p,unsigned k,unsigned len,unsigned need){
    unsigned rest=len-need,y=k+need;
    if(!rest)return;
    r[y]=(uint8_t)rest;p[y]=(uint8_t)k;p[y+rest]=(uint8_t)y;
}

static void release(nhl_sprite_cache *c,unsigned at){
    unsigned a=c->allocation[at],k=a&255,len,y,p;
    --c->count;
    if(at<c->count){
        c->frame[at]=c->frame[c->count];
        c->allocation[at]=c->allocation[c->count];
        c->use[at]=c->use[c->count];
    }
    if(!(a&0x8000)){
        len=c->tiles[k]&127;y=k+len;
        if(!(c->tiles[y]&128))len+=c->tiles[y];
        p=c->tile_prev[k];
        if(!(p&128)&&!(c->tiles[p]&128)){
            len+=c->tiles[p];c->tiles[p]=(uint8_t)len;
            c->tile_prev[p+len]=(uint8_t)p;return;
        }
        c->tiles[k]=(uint8_t)len;c->tile_prev[k+len]=(uint8_t)k;return;
    }
    if(c->blocks[k]&64){
        while(c->blocks[k]&64){c->blocks[k]=8;k+=8;}
        len=c->blocks[k]&63;y=k+len;
        if((y&7)&&!(c->blocks[y]&128))len+=c->blocks[y];
        c->blocks[k]=(uint8_t)len;c->block_prev[k+len]=(uint8_t)k;return;
    }
    len=c->blocks[k]&63;y=k+len;
    if((y&7)&&!(c->blocks[y]&128))len+=c->blocks[y];
    if(k&7){
        p=c->block_prev[k];
        if(!(p&128)&&!(c->blocks[p]&128)){
            len+=c->blocks[p];c->blocks[p]=(uint8_t)len;
            c->block_prev[p+len]=(uint8_t)p;return;
        }
    }
    c->blocks[k]=(uint8_t)len;c->block_prev[k+len]=(uint8_t)k;
}

int nhl_sprite_age(nhl_sprite_cache *c){
    if(!c||c->count>128)return 0;
    for(int i=(int)c->count-1;i>=0;--i){
        unsigned u=c->use[i];if(u&0x8000)continue;
        c->use[i]=(uint16_t)(u>>1);
        if(u&1)release(c,(unsigned)i);
    }
    return 1;
}

int nhl_sprite_touch(nhl_sprite_cache *c,uint16_t frame,
                     const nhl_sprite_header *h,nhl_sprite_upload *out){
    unsigned k=0,need,allocation;
    if(!c||!h||!out||c->count>128||frame>=976)return 0;
    memset(out,0,sizeof(*out));
    for(unsigned i=0;i<c->count;i++)if(c->frame[i]==frame){c->use[i]=c->life;return 1;}
    if(c->count==128){out->failed=1;return 1;}
    /* Empty headers have no allocation; their original X-dependent return is
       intentionally unsupported rather than silently manufacturing a slot. */
    if(!h->header)return 0;
    if(!(h->header&0x8000)){
        need=h->tiles;
        if(!need||need>96)return 0;
        for(;;){
            unsigned v=c->tiles[k];
            if(!v){out->failed=1;return 1;}
            if(!(v&128)&&v>=need)break;
            k=(k+v)&127;if(k>=97)return 0;
        }
        split(c->tiles,c->tile_prev,k,c->tiles[k],need);
        c->tiles[k]=(uint8_t)(need|128);allocation=k;
    }else{
        need=((uint16_t)(h->tiles+3)&0xfffc)>>2;
        if(!need||need>120)return 0;
        if(need<9){
            for(;;){
                unsigned v=c->blocks[k];
                if(!v){out->failed=1;return 1;}
                if(v<16&&v>=need)break;
                k+=v&63;if(k>=121)return 0;
            }
            split(c->blocks,c->block_prev,k,c->blocks[k],need);
            c->blocks[k]=(uint8_t)(need|128);allocation=k|0x8000;
        }else{
            unsigned first=0,sum=0;
            for(;;){
                unsigned v=c->blocks[k];
                if(!v){out->failed=1;return 1;}
                if(v==8){
                    first=k;sum=v;
                    for(;;){k+=c->blocks[k];if(k>=121)return 0;v=c->blocks[k];if(!v||v>=16)break;sum+=v;}
                    if(sum>=need)break;
                }
                k+=c->blocks[k]&63;if(k>=121)return 0;
            }
            k=first;allocation=k|0x8000;
            for(;;){
                int d=(int)need-c->blocks[k];
                if(!d)break;
                if(d<0){unsigned y=k+need,rest=(unsigned)-d;c->blocks[y]=(uint8_t)rest;c->block_prev[y]=(uint8_t)k;c->block_prev[y+rest]=(uint8_t)y;break;}
                need=(unsigned)d;c->blocks[k]=0xc8;k+=8;
            }
            c->blocks[k]=(uint8_t)(need|128);
        }
    }
    c->frame[c->count]=frame;c->allocation[c->count]=(uint16_t)allocation;
    c->use[c->count++]=c->life;
    out->loaded=1;out->lengths[0]=h->row[0];out->count=1;
    if((h->header&0x8000)&&h->row[1]){out->lengths[1]=h->row[1];out->count=2;}
    return 1;
}
