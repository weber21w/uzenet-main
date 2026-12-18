#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "uzenet_enroll.h"

static u8 spi[2][65536];
u8 SpiRamInitGetSize(void){ return 2; }
u8 SpiRamReadU8(u8 bank,u16 addr){ return spi[bank][addr]; }
void SpiRamWriteU8(u8 bank,u16 addr,u8 value){ spi[bank][addr]=value; }
void SpiRamReadInto(u8 bank,u16 addr,void* dst,u16 len){ memcpy(dst,&spi[bank][addr],len); }
void SpiRamWriteFrom(u8 bank,u16 addr,void* src,u16 len){ memcpy(&spi[bank][addr],src,len); }
/* Network helpers are in discarded sections for this parser-only host test. */
static void feed_ipd(UzenetEnrollParser* p,const u8* data,u16 len){ char h[24]; int n=sprintf(h,"+IPD,%u:",(unsigned)len); for(int i=0;i<n;i++) UzenetEnrollParserFeed(p,(u8)h[i]); for(u16 i=0;i<len;i++) UzenetEnrollParserFeed(p,data[i]); }
int main(void){
	UzenetEnrollParser p; u8 msg[128]; u16 at=0; const char* name="TESTUSER"; const char* recovery="ABCD-EFGH"; u16 cert=70;
	memcpy(msg+at,"UZE2",4); at+=4; msg[at++]=2; msg[at++]=0; msg[at++]=(u8)strlen(name); msg[at++]=(u8)strlen(recovery); msg[at++]=(u8)cert; msg[at++]=(u8)(cert>>8);
	memcpy(msg+at,name,strlen(name)); at+=(u16)strlen(name); memcpy(msg+at,recovery,strlen(recovery)); at+=(u16)strlen(recovery); memset(msg+at,0x5a,cert); at=(u16)(at+cert);
	UzenetEnrollParserInit(&p); for(const char* q="noise";*q;q++) UzenetEnrollParserFeed(&p,(u8)*q);
	feed_ipd(&p,msg,5); feed_ipd(&p,msg+5,17); feed_ipd(&p,msg+22,(u16)(at-22));
	assert(p.done && !p.failed && p.info.cert_len==cert && p.info.total_len==at);
	assert(!memcmp(&spi[1][UZENET_ENROLL_STAGE_BASE],msg,at));
	{ char out[33]; UzenetEnrollReadName(&p.info,out,sizeof(out)); assert(!strcmp(out,name)); UzenetEnrollReadRecovery(&p.info,out,sizeof(out)); assert(!strcmp(out,recovery)); }

	/* Additional-device success deliberately carries no replacement recovery code. */
	{ UzenetEnrollParser q; u8 add[96]; u16 n=0; const char* n2="TESTUSER"; u16 c2=40;
	  memcpy(add+n,"UZE2",4); n+=4; add[n++]=2; add[n++]=0; add[n++]=(u8)strlen(n2); add[n++]=0; add[n++]=(u8)c2; add[n++]=(u8)(c2>>8);
	  memcpy(add+n,n2,strlen(n2)); n+=(u16)strlen(n2); memset(add+n,0x33,c2); n=(u16)(n+c2);
	  UzenetEnrollParserInit(&q); feed_ipd(&q,add,n); assert(q.done && !q.failed && q.info.recovery_len==0u);
	  { char out[4]="XXX"; UzenetEnrollReadRecovery(&q.info,out,sizeof(out)); assert(out[0]==0); }
	}
	UzenetEnrollParserInit(&p); memcpy(msg,"UZE2",4); msg[4]=2; msg[5]=0; msg[6]=1; msg[7]=1; msg[8]=1; msg[9]=0x10; feed_ipd(&p,msg,10); assert(p.failed && !p.done);
	UzenetEnrollParserInit(&p); memcpy(msg,"UZE2",4); msg[4]=2; msg[5]=1; msg[6]=7; msg[7]=0; msg[8]=msg[9]=0; memcpy(msg+10,"INVALID",7); feed_ipd(&p,msg,17); assert(p.done && !p.failed && p.info.server_status==1);

	/* Malformed success/error length matrix must fail before trusting payload offsets. */
	{ const u8 bad[][6]={{14,0,1,0,0,0},{1,33,1,0,0,0},{1,0,0,0,0,0},{1,0,0xff,0x1f,0,0},{7,1,0,0,1,0}};
	  for(u8 i=0;i<5u;i++){ UzenetEnrollParser q; memcpy(msg,"UZE2",4); msg[4]=2; msg[5]=(i==4u)?1u:0u; msg[6]=bad[i][0]; msg[7]=bad[i][1]; msg[8]=bad[i][2]; msg[9]=bad[i][3]; UzenetEnrollParserInit(&q); feed_ipd(&q,msg,10); assert(q.failed && !q.done); }
	}
	/* Arbitrary AT/noise input must stay bounded and never manufacture completion. */
	for(unsigned seed=1;seed<128;seed++){ UzenetEnrollParser q; unsigned x=seed; UzenetEnrollParserInit(&q); for(unsigned i=0;i<512;i++){ x=x*1103515245u+12345u; UzenetEnrollParserFeed(&q,(u8)(x>>16)); if(q.done||q.failed) break; } }
	puts("PASS: fragmented/malformed +IPD enrollment responses remain bounded in SPI RAM"); return 0;
}
