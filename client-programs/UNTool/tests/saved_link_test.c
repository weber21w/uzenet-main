#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "esp_at_cmd.h"
#include "uzenet_assoc.h"
#include "esp_coproc_ctl.h"
#include "platform_uart.h"
static char rx[256],command[64];static unsigned rpos,rlen,used,pluses,pings,commands,escapes,enters;
static int saved_auto=1,ssl_connection=1,reboots,held,unlinks;
static unsigned frames,first_ping_frame,connect_at;
static int transparent,echo_pong=1,send_reject,missing_prompt,send_timeout,escape_fail,drain_fail;
static void feed(const char* s){unsigned n=strlen(s);assert(rlen+n<sizeof(rx));memcpy(rx+rlen,s,n);rlen+=n;}
u8 EspCoprocLinkStart(void){ unlinks++; if(!held) return 0; held=0; feed(">"); transparent=1; return 1; }
u8 EspCoprocLinkSave(const char *host,u16 port,u8 is_v6){(void)host;(void)port;(void)is_v6;return 1;}
u8 EspCoprocLinkTest(const char *host,EspCoprocLinkTestRes *out){(void)host;(void)out;return 0;}
u8 EspCoprocSysCtl(u8 op,u8 flags,const void *req,u8 req_len,void *rsp,u8 rsp_cap,u8 *rsp_len){(void)op;(void)flags;(void)req;(void)req_len;(void)rsp;(void)rsp_cap;if(rsp_len)*rsp_len=0;return 0;}
u8 EspCoprocBl6Get(u8 *p,u8 *s){(void)p;(void)s;return 0;}
u8 EspCoprocBl6SetPresence(u8 show){(void)show;return 0;}
u8 EspCoprocBl6SetBootShell(u8 unos){(void)unos;return 0;}
void EspUartReopen(u32 baud){assert(baud==9600UL);}
void EspUartFlushRx(void){rpos=rlen=0;}
s16 EspUartGet(void){return rpos<rlen?(u8)rx[rpos++]:-1;}
void WaitVsync(int n){frames+=n;if(connect_at && frames>=connect_at){transparent=1;used=0;connect_at=0;}}
u8 EspUartDrain(u16 frames){(void)frames;return !drain_fail;}
void EspUartPut(u8 c){
 if(c=='+' && transparent){if(++pluses==3){escapes++;transparent=0;used=0;pluses=0;}return;}
 pluses=0;
 if(transparent){assert(c==0x37);if(!pings)first_ping_frame=frames;pings++;if(echo_pong)feed("8");return;}
 if(c=='\r')return;
 if(c!='\n'){assert(used<sizeof(command)-1);command[used++]=c;return;}
 command[used]=0;used=0;commands++;
 if(command[0]=='7' || !strcmp(command,"+++AT")){feed("ERROR\r\n");return;}
 if(!strcmp(command,"AT")){feed(escape_fail?"ERROR\r\n":"OK\r\n");return;}
 if(!strcmp(command,"AT+RST")){reboots++;feed("OK\r\n");transparent=saved_auto;return;}
 if(!strcmp(command,"AT+CIPSTATUS")){
  feed(ssl_connection==2?"STATUS:3\r\n+CIPSTATUS:0,\"SSLv6\",\"2001:db8:1234:5678:9abc:def0:1234:5678\",34567,50000,0\r\nOK\r\n":ssl_connection?"STATUS:3\r\n+CIPSTATUS:0,\"SSL\",\"1.2.3.4\",34567,50000,0\r\nOK\r\n":
   "STATUS:3\r\n+CIPSTATUS:0,\"TCP\",\"1.2.3.4\",34567,50000,0\r\nOK\r\n");return;
 }
 /* Deferred-link firmware: AT+UNLINK starts a held link, else ERROR. */
 if(!strcmp(command,"AT+UNLINK")){unlinks++;if(!held){feed("ERROR\r\n");return;}held=0;feed("OK\r\n\r\n>");transparent=1;return;}
 if(strcmp(command,"AT+CIPSEND")) fprintf(stderr,"unexpected fake command: [%s]\n",command);
 assert(!strcmp(command,"AT+CIPSEND"));enters++;
 if(send_reject){feed("ERROR\r\n");return;}
 transparent=1;
 if(!send_timeout){feed("OK\r\n");if(!missing_prompt)feed(">");}
}
void EspUartWrite(const char* s){while(*s)EspUartPut(*s++);}
void EspUartWrite_P(PGM_P s){EspUartWrite(s);}
static void reset(void){
 rpos=rlen=used=pluses=pings=commands=escapes=enters=frames=first_ping_frame=connect_at=0;
 saved_auto=ssl_connection=1;reboots=held=unlinks=0;
 transparent=0;echo_pong=1;send_reject=missing_prompt=send_timeout=escape_fail=drain_fail=0;
}
int main(void){
 reset();assert(EspAtEnsureCommandMode());assert(!transparent&&commands==2);
 reset();transparent=1;assert(EspAtEnsureCommandMode());assert(!transparent&&escapes==1&&!pings);
 assert(UzenetCheckSavedLink()==1);assert(!transparent&&pings==1&&enters==1&&escapes==2);
 reset();echo_pong=0;assert(UzenetCheckSavedLink()==0);assert(pings==1&&!transparent&&escapes==1);
 reset();send_reject=1;assert(UzenetCheckSavedLink()==0);assert(!pings&&enters==3&&!escapes);
 reset();missing_prompt=1;assert(UzenetCheckSavedLink()==0);assert(!pings&&!transparent&&escapes==1);
 reset();send_timeout=1;assert(UzenetCheckSavedLink()==0);assert(!pings&&!transparent&&escapes==1);
 reset();drain_fail=1;assert(UzenetCheckSavedLink()==0);assert(!transparent&&escapes==1);
 reset();escape_fail=1;assert(UzenetCheckSavedLink()==2);assert(pings==1&&escapes==1);
 reset();assert(UzenetResumeBootSsl()==1);assert(transparent&&!reboots&&enters==1&&pings==1);
 reset();ssl_connection=0;assert(UzenetResumeBootSsl()==0);assert(!enters&&!pings&&!reboots&&unlinks==1);
 /* No SSL socket but a held link: AT+UNLINK starts it and the ping proves it. */
 reset();ssl_connection=0;held=1;assert(UzenetResumeBootSsl()==1);assert(transparent&&!enters&&pings==1&&unlinks==1&&!reboots&&uzenet_ssl_failure==UZSSL_OK);
 reset();ssl_connection=0;held=1;echo_pong=0;assert(UzenetResumeBootSsl()==0);assert(!transparent&&escapes==1&&uzenet_ssl_failure==UZSSL_NO_REPLY);
 reset();echo_pong=0;assert(UzenetResumeBootSsl()==0);assert(!transparent&&!reboots&&pings==1);
 reset();transparent=1;assert(UzenetCheckSslAutoconnect()==1);
 assert(first_ping_frame==0);
 assert(reboots==0 && transparent && pings==2 && enters==1);
 /* A following title can exchange raw bytes with no ESP reset or AT command. */
 unsigned before=commands;EspUartPut(0x37);
 assert(EspUartGet()==0x38 && commands==before);
 reset();saved_auto=0;assert(UzenetCheckSslAutoconnect()==0);assert(uzenet_ssl_failure==UZSSL_NO_AUTO_REPLY);
 assert(reboots==0 && !enters);
 reset();transparent=1;ssl_connection=0;assert(UzenetCheckSslAutoconnect()==0);assert(uzenet_ssl_failure==UZSSL_NO_SOCKET&&unlinks==1);
 puts("PASS: startup checks start a link held by deferred-link firmware with AT+UNLINK; ERROR keeps the no-socket result");
 reset();transparent=1;echo_pong=0;assert(UzenetCheckSslAutoconnect()==0);
 reset();transparent=1;escape_fail=1;assert(UzenetCheckSslAutoconnect()==2);assert(uzenet_ssl_failure==UZSSL_AT_UNAVAILABLE);
 reset();transparent=1;missing_prompt=1;assert(UzenetCheckSslAutoconnect()==0);assert(!transparent);assert(uzenet_ssl_failure==UZSSL_NO_PROMPT);
 reset();transparent=1;send_reject=1;assert(UzenetCheckSslAutoconnect()==0);assert(!transparent);
 reset();transparent=1;ssl_connection=2;assert(UzenetCheckSslAutoconnect()==1);assert(!reboots&&transparent);
 reset();connect_at=360;assert(UzenetCheckSslAutoconnect()==1);assert(!reboots&&frames>=360);
 reset();connect_at=1500;assert(UzenetCheckSslAutoconnect()==1);assert(!reboots&&frames>=1500&&frames<2100);
 puts("PASS: SSL autoconnect requires reboot-driven raw pong and SSL status; manual-only, TCP, silent and unrestorable connections reject Active");
 puts("PASS: saved link ping/pong, prompt/timeout/reject/drain failures, bounded retries and escape-first AT restoration");
}
