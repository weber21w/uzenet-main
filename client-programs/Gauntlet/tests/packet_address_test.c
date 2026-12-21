#include <stdint.h>
#include <string.h>
#include <util/crc16.h>
typedef uint8_t u8;typedef uint16_t u16;typedef uint32_t u32;
/* Deliberately unaligned, as the real raster workspace is. */
u8 s240_workspace[1024];
extern u8 *LinkPacket(u8);
volatile u8 link_tx[10],link_tx_left;
static u8 ready_calls;
static void TxReady(void){++ready_calls;}
extern u16 GameCrc16(u16,u8);
/* Exact Send body extracted from link.c by the runner. Only the UART wait
 * is stubbed: its timeout and interrupt handling are outside this change. */
#include "send-under-test.inc"
static u8 link_state,link_error,game_error_seen,snapshot_result,snapshot_calls;
static u8 Snapshot(u8 host){snapshot_calls=host?255:snapshot_calls+1;return snapshot_result;}
static void GameError(u8 code){game_error_seen=code;}
static u16 peer_nonce=0x1234,nonce=0xabcd;
static u8 player_class=3;
#define JOIN 0x42
#include "snapshot-under-test.inc"
volatile u8 passed;volatile u16 failure;
void __attribute__((noinline)) test_done(void){asm volatile("nop");}
#define CHECK(x) do{if(!(x)){failure=__LINE__;test_done();for(;;);}}while(0)
int main(void){
    for(u8 success=0;success<2;++success)for(u16 error=0;error<256;++error){
        link_state=11;link_error=error;game_error_seen=0;snapshot_result=success;snapshot_calls=0;
        ClientSnapshot();
        CHECK(snapshot_calls==1);
        CHECK(link_state==(success?11:4));
        CHECK(link_error==(success?error:(error?error:1)));
        CHECK(game_error_seen==(success?0:(error==3?9:10)));
    }
    SendJoin();CHECK(link_tx[8]==JOIN&&link_tx[7]==0x34&&link_tx[6]==0x12);
    CHECK(link_tx[5]==0xcd&&link_tx[4]==0xab&&link_tx[3]==3&&link_tx[2]==0);
    for(u16 seq=0;;++seq){
        u16 offset=seq*128;u32 expected;
        if(offset<7680)expected=4128UL+offset;
        else {offset-=7680;if(offset<4224)expected=11840UL+offset;
        else {offset-=4224;if(offset<16384)expected=LEVEL_BASE_MAP+offset;
        else {offset-=16384;if(offset<2048)expected=LEVEL_NES_RAM+offset;
        else {offset-=2048;expected=120000UL+offset;}}}}
        CHECK(SnapshotAddress(seq)==expected);
        if(seq==65535)break;
    }
    for(u16 n=0;n<256;++n){
        u8 type=n;u16 seq=n*257,a=n*173+0x1234,b=~a;
        u8 wire[8]={0xa7,type,seq,seq>>8,a,a>>8,b,b>>8};
        u16 crc=0xffff;ready_calls=0;link_tx_left=0;
        Send(type,seq,a,b);
        for(u8 i=0;i<8;++i){CHECK(link_tx[9-i]==wire[i]);crc=_crc16_update(crc,wire[i]);}
        CHECK(link_tx[1]==(u8)crc&&link_tx[0]==(u8)(crc>>8));
        CHECK(ready_calls==1&&link_tx_left==10);
    }
    for(u16 i=0;i<256;++i){
        u16 offset=(i/3)*256+(i%3==2?255:93+i%3);
        CHECK((u16)LinkPacket(i)==(u16)((u16)s240_workspace+offset));
    }
    memset(s240_workspace,0xa5,sizeof s240_workspace);
    for(u8 i=0;i<10;++i)*LinkPacket(i)=i;
    for(u16 offset=0;offset<1024;++offset){
        u8 expected=0xa5;
        for(u8 i=0;i<10;++i)
            if(offset==(u16)(i/3)*256+(i%3==2?255:93+i%3))expected=i;
        CHECK(s240_workspace[offset]==expected);
    }
    passed=1;test_done();for(;;);
}
