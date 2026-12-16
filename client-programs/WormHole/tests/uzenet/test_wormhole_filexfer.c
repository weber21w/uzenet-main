#include <stdint.h>
#include <string.h>
#ifndef __AVR__
#include <stdio.h>
#endif
#include "../../uzenet_wormhole_filexfer.h"
#include "../../uw_sha256.h"
static uint32_t size,position;
static uint8_t receiving,fail_read,fail_write,acked;
static uw_sha256_ctx hash;
static uint8_t frame[UW_TRANSIT_FRAME_MAX];
static UzeWormholeTransitLink link;
static int fail(const char *s){
#ifndef __AVR__
    fprintf(stderr,"FAIL: %s\n",s);
#else
    (void)s;
#endif
    return 1;
}
static int read_file(void *ctx,uint8_t *dst,size_t wanted,size_t *actual){
    size_t i;(void)ctx;
    if(fail_read&&position)return 0;
    for(i=0;i<wanted;i++)dst[i]=(uint8_t)(position+i);
    position+=wanted;*actual=wanted;return 1;
}
static int write_file(void *ctx,const uint8_t *src,size_t n){
    size_t i;uint32_t start=position-n;(void)ctx;
    if(fail_write)return 0;
    for(i=0;i<n;i++)if(src[i]!=(uint8_t)(start+i))return 0;
    return 1;
}
UzeWormholeTransitResult UzeWormholeTransitSendRecord(UzeWormholeTransitLink*l,const uint8_t*p,size_t n,uint8_t f[UW_TRANSIT_FRAME_MAX]){
    (void)l;(void)f;
    if(receiving){
        uint8_t digest[32];uw_sha256_final(&hash,digest);
        if(!uw_filexfer_parse_transit_ack(p,n,digest))return UZE_WORM_TRANSIT_CRYPTO_FAILED;
        acked=1;
    }else uw_sha256_update(&hash,p,n);
    return UZE_WORM_TRANSIT_OK;
}
UzeWormholeTransitResult UzeWormholeTransitReceiveRecord(UzeWormholeTransitLink*l,uint8_t f[UW_TRANSIT_FRAME_MAX],size_t*n,uint16_t t){
    uint8_t *p=f+UW_TRANSIT_FRAME_OVERHEAD;(void)l;(void)t;
    if(receiving){
        size_t i;uint32_t left=size-position;*n=left>512?512:(size_t)left;
        for(i=0;i<*n;i++)p[i]=(uint8_t)(position+i);
        uw_sha256_update(&hash,p,*n);position+=*n;
    }else{
        uint8_t digest[32];uw_sha256_final(&hash,digest);
        if(!uw_filexfer_build_transit_ack(digest,p,512,n))return UZE_WORM_TRANSIT_IO_FAILED;
        acked=1;
    }
    return UZE_WORM_TRANSIT_OK;
}
static void init(uint32_t bytes,uint8_t receive){size=bytes;position=0;receiving=receive;acked=fail_read=fail_write=0;uw_sha256_init(&hash);}
static int run_tests(void){
    static const uint32_t sizes[]={0,1,512,513,65536,70000};unsigned i;
    for(i=0;i<sizeof(sizes)/sizeof(sizes[0]);i++){
        init(sizes[i],0);
        if(UzeWormholeSendFile(&link,size,read_file,0,0,0,frame,120)!=UZE_WORM_TRANSIT_OK||!acked||position!=size)return fail("send boundary/hash");
        init(sizes[i],1);
        if(UzeWormholeReceiveFile(&link,size,write_file,0,0,0,frame,120)!=UZE_WORM_TRANSIT_OK||!acked||position!=size)return fail("receive boundary/hash");
    }
    init(1024,0);fail_read=1;
    if(UzeWormholeSendFile(&link,size,read_file,0,0,0,frame,120)!=UZE_WORM_TRANSIT_IO_FAILED||acked)return fail("read failure after successful record");
    init(512,1);fail_write=1;
    if(UzeWormholeReceiveFile(&link,size,write_file,0,0,0,frame,120)!=UZE_WORM_TRANSIT_IO_FAILED||acked)return fail("write failure must suppress ACK");
    return 0;
}
#ifdef __AVR__
volatile uint8_t avr_test_result;
void __attribute__((noinline,used)) avr_test_complete(void){asm volatile("nop");}
int main(void){avr_test_result=run_tests()?2:1;avr_test_complete();for(;;){}}
#else
int main(void){if(run_tests())return 1;puts("PASS: file wrappers transfer 0/1/512/513/65536/70000 bytes, verify hashes, and reject storage failures");return 0;}
#endif
