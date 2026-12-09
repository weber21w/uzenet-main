/* Development-only paired measurement on the real network workload. The
 * reference tag remains authoritative until the candidate is qualified.
 * traceTASK_SWITCHED_OUT increments this counter in the pinned scheduler;
 * no task priority changes, IRQ suppression or key/payload logging.
 */
#include "un_mac_sha256.h"
volatile uint32_t un_mac_switches;
static struct {uint32_t attempts,quiet,old_us,new_us,errors;} un_mac_measure;
#define UN_MAC_BENCH_LIMIT 4096u

static int un_mac_reference(const uint8_t key[32],uint8_t domain,
                            const uint8_t *body,size_t bytes,uint8_t tag[16]){
    uint8_t input[UR_PACKET_MAX-15],output[32];
    const mbedtls_md_info_t *md=mbedtls_md_info_from_type(MBEDTLS_MD_SHA256);
    if(bytes>UR_PACKET_MAX-16)return 0;
    input[0]=domain;memcpy(input+1,body,bytes);
    int ok=md && !mbedtls_md_hmac(md,key,32,input,bytes+1,output);
    if(ok)memcpy(tag,output,16);
    return ok;
}

static int un_mac_benchmark(const uint8_t key[32],uint8_t domain,
                            const uint8_t *body,size_t bytes,uint8_t tag[16]){
    if(!un_session.active || un_mac_measure.attempts>=UN_MAC_BENCH_LIMIT)
        return un_mac_reference(key,domain,body,bytes,tag);
    uint8_t proposed[16];uint32_t elapsed[2],switches=un_mac_switches;
    int good[2];unsigned first=un_mac_measure.attempts++&1;
    for(unsigned turn=0;turn<2;turn++){
        unsigned candidate=first^turn;
        uint32_t at=(uint32_t)un_diag_time_us();
        good[candidate]=candidate?un_mac_sha256(key,domain,body,bytes,proposed):
                                  un_mac_reference(key,domain,body,bytes,tag);
        elapsed[candidate]=(uint32_t)un_diag_time_us()-at;
    }
    if(!good[0] || !good[1] || memcmp(tag,proposed,16))un_mac_measure.errors++;
    /* A wrapping counter still changes for any practical interrupted pair.
     * ISR time that did not switch tasks remains in these wall durations. */
    if(un_mac_switches==switches){
        if(UINT32_MAX-un_mac_measure.old_us<elapsed[0] ||
           UINT32_MAX-un_mac_measure.new_us<elapsed[1])un_mac_measure.errors++;
        else{un_mac_measure.quiet++;un_mac_measure.old_us+=elapsed[0];un_mac_measure.new_us+=elapsed[1];}
    }
    return good[0];
}

static uint8_t un_mac_bench_page(uint8_t p[24]){
    uint32_t values[6]={0x3143414d,un_mac_measure.attempts,un_mac_measure.quiet,
                       un_mac_measure.old_us,un_mac_measure.new_us,un_mac_measure.errors};
    for(unsigned i=0;i<6;i++)un_diag_put32(p+4*i,values[i]);
    return 1;
}
