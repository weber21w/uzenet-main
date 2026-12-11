#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "radio_firmware_debug.h"
static uint8_t pages[11*24+1];
static void store(uint16_t at,uint8_t b){assert(at<264);pages[at]=b;}
static void feed(radio_fw_debug_t *s,const char *line){while(*line)radio_fw_debug_feed(s,(uint8_t)*line++,store);}
int main(void){
    radio_fw_debug_t s={0};memset(pages,0xa5,sizeof pages);
    const char *hex="0123456789abcdef";
    char line[80];
    for(unsigned page=0;page<11;page++){
        unsigned n=(unsigned)sprintf(line,"+UNDIAG:%u,",page);
        for(unsigned i=0;i<24;i++){line[n++]=hex[(i+page)>>4];line[n++]=hex[(i+page)&15];}
        line[n++]='\r';line[n++]='\n';line[n]=0;
        /* Interleave arbitrary poll boundaries, exactly as one-byte UART RX. */
        for(unsigned i=0;i<n-1;i++)radio_fw_debug_feed(&s,(uint8_t)line[i],store);
        assert(!(s.pending&(1u<<page)));
        radio_fw_debug_feed(&s,'\n',store);assert(s.pending&(1u<<page));
        for(unsigned i=0;i<24;i++)assert(pages[page*24+i]==i+page);
    }
    assert(s.pending==2047 && pages[264]==0xa5);
    feed(&s,"ERROR\r\n+UNDIAG:11,0000\r\n+UNDIAG:999999,0000\r\n");assert(s.pending==2047);
    feed(&s,"+UNDIAG:4,abZZ\r\n");assert(!(s.pending&16u));
    feed(&s,"+UNDIAG:4,000000000000000000000000000000000000000000000000X\n");assert(!(s.pending&16u));
    feed(&s,"+UNDIAG:4,000000000000000000000000000000000000000000000000\r\n");assert(s.pending&16u);
    assert(pages[264]==0xa5);
    puts("PASS: fragmented numeric pages0..10, commit framing, retry, invalid input and scratch bounds");
}
