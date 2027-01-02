#include "sprite_workload.h"
#include "draw_requests.h"
#include "numeric_tables.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>

static FILE *input;
static unsigned events,display_frame;
static void fail(const char *why){fprintf(stderr,"event%u display%u: %s\n",events,display_frame,why);exit(1);}
static void bytes(void *p,size_t n){if(fread(p,1,n,input)!=n)fail("truncated fixture");}
static unsigned word(void){unsigned char b[2];bytes(b,2);return b[0]|(unsigned)b[1]<<8;}
static unsigned number(void){unsigned lo=word(),hi=word();return lo|(hi<<16);}
static void words(void *p,unsigned n){
    for(unsigned i=0;i<n;i++){uint16_t v=(uint16_t)word();memcpy((unsigned char*)p+2*i,&v,2);}
}
static void cache_read(nhl_sprite_cache *c){
    words(c,3+128*3);
    bytes(c->blocks,121);bytes(c->block_prev,121);bytes(c->tiles,97);bytes(c->tile_prev,97);
    if(c->count>128)fail("invalid expected cache count");
}
static void cache_compare(const nhl_sprite_cache *c,const nhl_sprite_cache *e){
    if(c->count!=e->count||c->block_tiles!=e->block_tiles||c->life!=e->life)fail("cache header differs");
    if(memcmp(c->frame,e->frame,2*c->count))fail("cache frame order differs");
    if(memcmp(c->allocation,e->allocation,2*c->count))fail("cache allocation differs");
    if(memcmp(c->use,e->use,2*c->count))fail("cache age differs");
    if(memcmp(c->blocks,e->blocks,121)||memcmp(c->block_prev,e->block_prev,121))fail("block allocator differs");
    if(memcmp(c->tiles,e->tiles,97)||memcmp(c->tile_prev,e->tile_prev,97))fail("tile allocator differs");
}
int main(int argc,char **argv){
    nhl_sprite_cache cache={0},expected={0};nhl_draw_view view;
    unsigned initialized=0,video=0,predicted=0,consumed=0,phases=0,ages=0,touches=0;
    unsigned loads=0,hits=0,failed=0,rows=0,chained=0,peak=0,max_requests=0,external=0;
    uint16_t requests[128];unsigned char magic[8];
    if(argc!=2)return 2;
    input=fopen(argv[1],"rb");if(!input)return 2;
    bytes(magic,8);if(memcmp(magic,"NH94RW02",8))fail("wrong fixture magic");
    while(fgetc(input)!=EOF){
        if(fseek(input,-1,SEEK_CUR))fail("seek failed");
        unsigned kind=number();display_frame=number();unsigned arg=number();(void)number();++events;
        if(kind==3){
            if(video)fail("nested renderer input");
            words(&view,(unsigned)offsetof(nhl_draw_view,order)/2);bytes(view.order,16);
            if(view.hattrick)fail("hat workload needs a separate post-update view");
            if(!nhl_draw_requests(&view,&numeric_draw_tables,requests,128,&predicted))fail("unsupported renderer view");
            consumed=0;video=1;
            if(predicted>max_requests)max_requests=predicted;
            continue;
        }
        if(kind==4){
            if(!video||consumed!=predicted)fail("missing draw requests at renderer end");
            video=0;++phases;continue;
        }
        cache_read(&expected);unsigned n=number();uint16_t types[2],lengths[2];
        if(n>2)fail("too many sprite rows");
        for(unsigned i=0;i<n;i++){types[i]=(uint16_t)word();lengths[i]=(uint16_t)word();}
        if(kind==0){
            if(initialized||events!=1||n)fail("invalid initialization event");
            cache=expected;initialized=1;continue;
        }
        if(!initialized)fail("cache not initialized");
        if(kind==1){
            if(n||!nhl_sprite_age(&cache))fail("unsupported cache aging");
            ++ages;
        }else if(kind==2){
            nhl_sprite_upload u;
            unsigned request=arg;
            if(video){
                if(consumed>=predicted||requests[consumed]!=arg)fail("ordered draw request differs");
                request=requests[consumed++];
            }else ++external;
            if(request>=976||!nhl_sprite_touch(&cache,(uint16_t)request,&numeric_sprite_headers[request],&u))fail("unsupported cache touch");
            if(n!=u.count)fail("upload row count differs");
            for(unsigned i=0;i<n;i++)if(types[i]!=1||lengths[i]!=u.lengths[i])fail("ordered upload length differs");
            touches++;rows+=n;loads+=u.loaded;failed+=u.failed;hits+=!u.loaded&&!u.failed;
            if(u.loaded&&(numeric_sprite_headers[arg].header&0x8000)&&numeric_sprite_headers[arg].tiles>32)chained++;
        }else fail("unknown event");
        cache_compare(&cache,&expected);if(cache.count>peak)peak=cache.count;
    }
    if(!initialized||video||!phases)fail("incomplete fixture");
    fclose(input);
    printf("{\"passed\":true,\"events\":%u,\"renderer_updates\":%u,\"cache_ages\":%u,\"sprite_requests\":%u,\"cache_hits\":%u,\"cache_loads\":%u,\"allocation_failures\":%u,\"queued_rows\":%u,\"chained_loads\":%u,\"peak_cache_entries\":%u,\"maximum_requests_per_update\":%u,\"externally_supplied_requests_outside_renderer\":%u,\"cache_reseeds_after_initialization\":0,\"request_mismatches\":0,\"cache_mismatches\":0,\"upload_mismatches\":0}\n",events,phases,ages,touches,hits,loads,failed,rows,chained,peak,max_requests,external);
    return 0;
}
