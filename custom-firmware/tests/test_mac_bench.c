/* Instrumentation tests use synthetic durations/tags. Actual crypto has its
 * own pinned-library/OpenSSL/RFC regression in test_mac_sha256.c. */
#include <stdint.h>
#include <assert.h>
#include <string.h>
#include <stdio.h>
#include "un_relay.h"
#define UN_MAC_SHA256_H
static struct {unsigned active;} un_session;
static uint32_t clock_us;
extern volatile uint32_t un_mac_switches;
static unsigned switch_kind,bad_fast,fail_old,order[2],used;
static uint32_t un_diag_time_us(void){return clock_us;}
static void un_diag_put32(uint8_t *p,uint32_t v){for(unsigned i=0;i<4;i++){p[i]=v;v>>=8;}}
typedef int mbedtls_md_info_t;
#define MBEDTLS_MD_SHA256 1
static const mbedtls_md_info_t *mbedtls_md_info_from_type(int type){static int md;(void)type;return &md;}
static int mbedtls_md_hmac(const mbedtls_md_info_t *m,const uint8_t *key,size_t kn,const uint8_t *p,size_t n,uint8_t *out){
    (void)m;(void)key;(void)kn;(void)n;order[used++&1]=0;clock_us+=80;
    if(switch_kind==1)un_mac_switches++;
    memset(out,p[0],32);return fail_old?-1:0;
}
static int un_mac_sha256(const uint8_t key[32],uint8_t domain,const uint8_t *p,size_t n,uint8_t tag[16]){
    (void)key;(void)p;(void)n;order[used++&1]=1;clock_us+=45;
    if(switch_kind==2)un_mac_switches++;
    memset(tag,domain^bad_fast,16);return 1;
}
#include "../firmware/un_mac_bench.inc"
int main(void){
    uint8_t key[32]={0},data[56]={0},tag[16],page[24];
    assert(un_mac_benchmark(key,7,data,32,tag));assert(!un_mac_measure.attempts);
    un_session.active=1;used=0;
    assert(un_mac_benchmark(key,7,data,32,tag));assert(order[0]==0 && order[1]==1);
    assert(un_mac_benchmark(key,7,data,32,tag));assert(order[0]==1 && order[1]==0);
    assert(un_mac_measure.quiet==2 && un_mac_measure.old_us==160 && un_mac_measure.new_us==90);
    for(switch_kind=1;switch_kind<=2;switch_kind++){
        un_mac_switches=UINT32_MAX;assert(un_mac_benchmark(key,7,data,32,tag));
        assert(un_mac_switches==0 && un_mac_measure.quiet==2);
    }
    switch_kind=0;clock_us=UINT32_MAX-20;
    assert(un_mac_benchmark(key,7,data,32,tag));
    assert(un_mac_measure.old_us==240 && un_mac_measure.new_us==135);
    bad_fast=1;assert(un_mac_benchmark(key,7,data,32,tag));
    assert(un_mac_measure.errors==1 && tag[0]==7);bad_fast=0;
    fail_old=1;assert(!un_mac_benchmark(key,7,data,32,tag));assert(un_mac_measure.errors==2);fail_old=0;
    un_mac_measure.old_us=UINT32_MAX-10;unsigned quiet=un_mac_measure.quiet;
    assert(un_mac_benchmark(key,7,data,32,tag));assert(un_mac_measure.errors==3 && un_mac_measure.quiet==quiet);
    un_mac_measure.attempts=UN_MAC_BENCH_LIMIT;used=0;
    assert(un_mac_benchmark(key,7,data,32,tag));assert(used==1 && un_mac_measure.attempts==UN_MAC_BENCH_LIMIT);
    assert(un_mac_bench_page(page));assert(!memcmp(page,"MAC1",4));
    assert(page[4]==0 && page[5]==16 && page[20]==3);
    puts("PASS: paired order, task-switch exclusion/wrap, timer wrap, tag/failure detection, bounded sums and sample cap");
    return 0;
}
