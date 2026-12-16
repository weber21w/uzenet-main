/* Real AVR PAKE/key-derivation path with the ROM's shared JSON workspace.
 * Hardware entropy and ESP I/O are replaced by deterministic vector input. */
#include <avr/pgmspace.h>
#include <stdint.h>
#include <string.h>
#include "../uw_mailbox_handshake.h"
#include "../uw_wormhole_params.h"
static uw_mailbox_handshake hs;
static uint8_t json[768],body[320];
uint8_t *const uw_crypto_workspace=json;
volatile uint8_t avr_test_result;
static int random_bytes(void *ctx,uint8_t *out,size_t n){size_t i;(void)ctx;for(i=0;i<n;i++)out[i]=(uint8_t)i;return 1;}
static int emit(void *ctx,const uint8_t *p,size_t n){(void)ctx;(void)p;return n>0;}
void __attribute__((noinline,used)) avr_test_complete(void){asm volatile("nop");}
int main(void){
    char code[20],side[11];size_t n;
    strcpy_P(code,PSTR("123-purple-sausage"));strcpy_P(side,PSTR("0000000000"));
    if(!uw_hs_init_join_pgm(&hs,PSTR(UW_WORMHOLE_FILE_APPID),side,code,random_bytes,0))goto done;
    hs.state=UW_HS_CLAIMING;
    strcpy_P((char*)json,PSTR("{\"type\":\"claimed\",\"mailbox\":\"test\"}"));
    if(uw_hs_receive_json(&hs,json,strlen((char*)json),body,sizeof(body),json,sizeof(json),emit,0,body,sizeof(body),&n)!=UW_HS_RESULT_OK||hs.state!=UW_HS_PAKE)goto done;
    strcpy_P((char*)json,PSTR("{\"type\":\"message\",\"side\":\"1111111111\",\"phase\":\"pake\",\"body\":\"7b2270616b655f7631223a2022353363663937386162613336333164373666366233306333396563623662356464383961663038323237643539363263653563333565363165616633303438333737227d\"}"));
    if(uw_hs_receive_json(&hs,json,strlen((char*)json),body,sizeof(body),json,sizeof(json),emit,0,body,sizeof(body),&n)!=UW_HS_RESULT_OK||hs.state!=UW_HS_KEY_READY)goto done;
    {static const uint8_t key[32] PROGMEM={0x92,0x18,0xe4,0x89,0x90,0x92,0xf1,0xe9,0x00,0xe2,0xdf,0xce,0xc1,0x14,0x43,0x8a,0x70,0x00,0xfd,0x60,0xe6,0x61,0xb1,0xe9,0x30,0x7c,0x64,0x5e,0xbd,0x10,0x18,0xb7};
     if(memcmp_P(hs.crypto.master_key,key,32))goto done;}
    avr_test_result=1;
done:
    avr_test_complete();
    for(;;){}
}
