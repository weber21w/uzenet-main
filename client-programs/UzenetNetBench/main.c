/* Headless buffered UART -> existing ESP-AT passthrough -> local PC.
 * No video/audio/SD/SPI work or ESP flash writes. Optional direct-AP join
 * changes only runtime association after SYSSTORE=0; saved WiFi is retained. */
#include <avr/io.h>
#include <avr/interrupt.h>
#include <avr/pgmspace.h>
#include <avr/wdt.h>
#include <util/delay.h>
#include <stdio.h>
#include "protocol.h"
#include "config.h"

#define NB_TICKS_SECOND (F_CPU/64UL)
static volatile uint16_t clock_high;
static volatile uint8_t rx[256],rx_in,rx_out,rx_flags,rx_trace;
static volatile uint16_t rx_fault_events;
static volatile uint32_t rx_last,rx_max_gap;
static uint8_t line[160],line_length,terminal,prompt,diag_enabled;
static uint8_t diag_pages[11][24];
static uint16_t diag_valid;
#if NB_RADIO_GENERATOR
static uint8_t gen_reply[12],gen_enabled,gen_valid;
#endif
#if NB_PACKET_TRACE
static uint8_t packet_enabled,packet_stage,packet_offset;
#endif
static uint8_t diagnostic_text[1280],text_enabled,text_overflow;
static uint16_t diagnostic_text_length;
static nb_stats stats;
static nb_gaps gaps; /* IRQ-owned while rx_trace is set */
static nb_receiver receiver;
static nb_sender sender;
static uint8_t command_bytes[NB_COMMAND],report_bytes[NB_RESULT];
#if NB_UDP
static nb_udp_tracker udp_tracker;
#endif

void watchdog_off(void) __attribute__((naked,section(".init3")));
void watchdog_off(void){MCUSR=0;wdt_disable();}
ISR(TIMER1_OVF_vect){++clock_high;}
static uint32_t raw_clock(void){
    uint16_t high=clock_high;uint8_t pending=TIFR1&_BV(TOV1);uint16_t low=TCNT1;
    if(pending||((TIFR1&_BV(TOV1))&&low<0x8000u))++high;
    return (uint32_t)high<<16|low;
}
static uint32_t now(void){uint8_t saved=SREG;cli();uint32_t n=raw_clock();SREG=saved;return n;}
ISR(USART0_RX_vect){
    uint8_t status=UCSR0A,b=UDR0,next=rx_in+1u;
    uint8_t faults=status&(_BV(FE0)|_BV(DOR0)|_BV(UPE0));
    if(next==rx_out)faults|=128u;else{rx[rx_in]=b;rx_in=next;}
    if(faults){rx_flags|=faults;++rx_fault_events;}
    if(rx_trace){uint32_t n=raw_clock(),gap=n-rx_last;rx_last=n;if(gap>rx_max_gap)rx_max_gap=gap;if(gap>NB_TICKS_SECOND/20u)nb_gap_add(&gaps,gap,stats.down_blocks*NB_FRAME+receiver.at);}
}
static uint32_t ms_ticks(uint32_t ms){return (ms/1000u)*NB_TICKS_SECOND+(ms%1000u)*(NB_TICKS_SECOND/1000u);}
static int16_t uart_get(void){
    if(rx_in==rx_out)return -1;
    uint8_t b=rx[rx_out];++rx_out;return b;
}
static int8_t hex_digit(uint8_t b){
    if(b>='0'&&b<='9')return b-'0';
    if(b>='a'&&b<='f')return b-'a'+10;
    if(b>='A'&&b<='F')return b-'A'+10;
    return -1;
}
#if NB_PACKET_TRACE
static void packet_line(void){
 if(!packet_enabled||line_length<59u||memcmp(line,"+UNPKT:",7))return;
 uint8_t at=7,stage=0,index=0;
 while(at<8u&&line[at]>='0'&&line[at]<='9')stage=stage*10u+line[at++]-'0';
 if(line[at++]!=','||stage!=packet_stage)return;
 uint8_t first=at;
 while(at<12u&&line[at]>='0'&&line[at]<='9')index=index*10u+line[at++]-'0';
 if(at==first||line[at++]!=','||line_length!=at+48u)return;
 uint8_t slot=index==255?0:index>=packet_offset&&index<packet_offset+8?index-packet_offset+1:255;
 if(slot==255)return;
 for(uint8_t n=0;n<24;n++){int8_t h=hex_digit(line[at++]),l=hex_digit(line[at++]);if(h<0||l<0)return;diag_pages[slot][n]=(uint8_t)h<<4|(uint8_t)l;}
 diag_valid|=(uint16_t)1u<<slot;
}
#endif
static void diagnostic_line(void){
#if NB_RADIO_GENERATOR
    if(gen_enabled&&line_length==31u&&!memcmp(line,"+UNGEN:",7)){
        for(uint8_t n=0;n<12;n++){int8_t h=hex_digit(line[7+2*n]),l=hex_digit(line[8+2*n]);if(h<0||l<0)return;gen_reply[n]=(uint8_t)h<<4|(uint8_t)l;}
        gen_valid=1;return;
    }
#endif
    if(!diag_enabled||line_length<58u||memcmp(line,"+UNDIAG:",8))return;
    uint8_t at=8,page=0;
    while(at<10u&&line[at]>='0'&&line[at]<='9')page=page*10u+line[at++]-'0';
    if(at==8u||page>=11u||line[at++]!=','||line_length!=at+48u)return;
    for(uint8_t n=0;n<24;n++){
        int8_t high=hex_digit(line[at++]),low=hex_digit(line[at++]);
        if(high<0||low<0)return;
        diag_pages[page][n]=(uint8_t)high<<4|(uint8_t)low;
    }
    diag_valid|=(uint16_t)1u<<page;
}
static void at_receive(void){
    int16_t v=uart_get();if(v<0)return;uint8_t b=v;
    if(b=='>')prompt=1;
    if(b=='\r')return;
    if(b=='\n'){
        diagnostic_line();
#if NB_PACKET_TRACE
        packet_line();
#endif
        if(text_enabled&&line_length<sizeof(line)&&
           ((line_length>=3u&&(!memcmp(line,"+UN",3)||!memcmp(line,"+F:",3)))||
            (line_length>=7u&&(!memcmp(line,"+CIFSR:",7)||!memcmp(line,"STATUS:",7)))||
            (line_length>=7u&&!memcmp(line,"+CWJAP:",7))||
            (line_length>=8u&&!memcmp(line,"+CWMODE:",8))||
            (line_length>=3u&&!memcmp(line,"AT ",3))||
            (line_length>=12u&&!memcmp(line,"SDK version:",12))||
            (line_length>=12u&&!memcmp(line,"Bin version:",12))||
            (line_length>=12u&&!memcmp(line,"compile time",12))||
            (line_length>=7u&&!memcmp(line,"+SLEEP:",7))||
            (line_length>=8u&&!memcmp(line,"+SYSRAM:",8))||
            (line_length>=11u&&!memcmp(line,"+CIPSTATUS:",11)))){
            if(diagnostic_text_length+line_length+1u<=sizeof(diagnostic_text)){
                memcpy(diagnostic_text+diagnostic_text_length,line,line_length);
                diagnostic_text_length+=line_length;diagnostic_text[diagnostic_text_length++]='\n';
            }else text_overflow=1;
        }
        if(line_length==2u&&!memcmp(line,"OK",2))terminal=1;
        if((line_length==5u&&!memcmp(line,"ERROR",5))||(line_length==4u&&!memcmp(line,"FAIL",4)))terminal=2;
        line_length=0;
    }else if(line_length<sizeof(line))line[line_length++]=b;
    else line_length=255;
}
static void idle_ms(uint16_t ms){uint32_t start=now(),limit=ms_ticks(ms);while(now()-start<limit)at_receive();}
static void baud(uint32_t speed){
    uint8_t saved=SREG;cli();UCSR0B=0;rx_in=rx_out=rx_flags=0;rx_fault_events=0;
    uint16_t d=(F_CPU+4UL*speed)/(8UL*speed)-1u;
    UCSR0A=_BV(U2X0)|_BV(TXC0);UBRR0H=d>>8;UBRR0L=d;
    UCSR0C=_BV(UCSZ01)|_BV(UCSZ00);UCSR0B=_BV(TXEN0)|_BV(RXEN0)|_BV(RXCIE0);
    terminal=prompt=line_length=0;SREG=saved;
}
static void text(PGM_P s){
    UCSR0A=_BV(U2X0)|_BV(TXC0);uint8_t b;
    while((b=pgm_read_byte(s++))){while(!(UCSR0A&_BV(UDRE0))){at_receive();now();}UDR0=b;}
    while(!(UCSR0A&_BV(TXC0))){at_receive();now();}
}
static uint8_t at(PGM_P s,uint32_t timeout){
    idle_ms(30);line_length=terminal=prompt=0;text(s);uint32_t begin=now();
    while(!terminal&&now()-begin<ms_ticks(timeout))at_receive();
    return terminal;
}
/* Probe command mode before escaping: +++ sent in command mode can leave a
 * partial command. Stock saved passthrough also needs a quiet guard interval.
 * Match the qualified installer's discovery sequence, with 1.5s guards. */
static uint8_t command_mode(uint32_t budget){
    uint32_t start=now();
    while(now()-start<ms_ticks(budget)){
        if(at(PSTR("AT\r\n"),1500)==1&&at(PSTR("ATE0\r\n"),1500)==1&&at(PSTR("AT\r\n"),1500)==1)return 1;
        idle_ms(1500);text(PSTR("+++"));idle_ms(1500);
        (void)at(PSTR("\r\n"),1000);
        if(at(PSTR("AT\r\n"),1500)==1&&at(PSTR("AT\r\n"),1500)==1&&at(PSTR("ATE0\r\n"),1500)==1)return 1;
    }
    return 0;
}
static void reset_esp(void){DDRA&=(uint8_t)~_BV(PA7);DDRD|=_BV(PD3);idle_ms(100);DDRD&=(uint8_t)~_BV(PD3);}
static void gpio_byte(uint8_t b){
    PORTB&=(uint8_t)~_BV(PB7);_delay_us(103);
    for(uint8_t n=0;n<8;n++){if(b&1)PORTB|=_BV(PB7);else PORTB&=(uint8_t)~_BV(PB7);b>>=1;_delay_us(103);}
    PORTB|=_BV(PB7);_delay_us(104);
}
static void record(PGM_P magic,const uint8_t *p,uint8_t size){
    uint8_t saved=SREG;cli();uint32_t crc=0xffffffffUL;PORTB|=_BV(PB7);_delay_ms(2);
    for(uint8_t n=0;n<6;n++){uint8_t b=pgm_read_byte(magic+n);gpio_byte(b);crc=nb_crc_byte(crc,b);}
    while(size--){uint8_t b=*p++;gpio_byte(b);crc=nb_crc_byte(crc,b);}
    crc=~crc;for(uint8_t n=0;n<4;n++)gpio_byte(crc>>(8u*n));
    SREG=saved;now();
}
static void stage(uint8_t n){uint8_t p[2]={n,0};record(PSTR("UZNP01"),p,sizeof(p));}
/* Fixed read-only, non-secret board pin/baud metadata. Never access NVS or
 * certificate/key partitions. Preserve all32 bytes as CRC-protected GPIO text. */
static void factory_metadata(void){
    static const char prefix[]="+SYSFLASH:32,";
    uint8_t match=0,count=0,data[32];uint32_t started=now();
    line_length=terminal=prompt=0;text_enabled=0;
    text(PSTR("AT+SYSFLASH=2,\"factory_param\",0,32\r\n"));
    while(now()-started<ms_ticks(3000)&&count<32u){
        int16_t c=uart_get();if(c<0)continue;
        if(match==sizeof(prefix)-1u)data[count++]=(uint8_t)c;
        else if(c==prefix[match])++match;else match=c==prefix[0]?1u:0u;
    }
    line_length=terminal=0;started=now();
    while(now()-started<ms_ticks(1000)&&!terminal)at_receive();
    if(count==32u&&terminal==1&&diagnostic_text_length+74u<=sizeof(diagnostic_text)){
        memcpy(diagnostic_text+diagnostic_text_length,"+FACTORY:",9);diagnostic_text_length+=9;
        for(uint8_t i=0;i<32u;i++)for(uint8_t j=0;j<2u;j++){
            uint8_t v=j?data[i]&15u:data[i]>>4;
            diagnostic_text[diagnostic_text_length++]=v<10u?'0'+v:'a'+v-10;
        }
        diagnostic_text[diagnostic_text_length++]='\n';
    }
}
#if NB_PACKET_TRACE
static void packet_diagnostics(uint8_t after){
 char command[28];
 for(packet_stage=1;packet_stage<=5;packet_stage++)for(packet_offset=0;packet_offset<32;packet_offset+=8){
  diag_valid=0;packet_enabled=1;
  snprintf_P(command,sizeof command,PSTR("AT+UNPKT=%u,%u\r\n"),packet_stage,packet_offset);
  idle_ms(30);line_length=terminal=prompt=0;
  UCSR0A=_BV(U2X0)|_BV(TXC0);
  for(char *q=command;*q;q++){while(!(UCSR0A&_BV(UDRE0))){at_receive();now();}UDR0=*q;}
  while(!(UCSR0A&_BV(TXC0))){at_receive();now();}
  uint32_t begin=now();while(!terminal&&now()-begin<ms_ticks(2000))at_receive();
  uint8_t ok=terminal;packet_enabled=0;
  if(ok!=1||!(diag_valid&1))return;
  uint32_t count=(uint32_t)diag_pages[0][4]|((uint32_t)diag_pages[0][5]<<8)|((uint32_t)diag_pages[0][6]<<16)|((uint32_t)diag_pages[0][7]<<24);
  for(uint8_t slot=0;slot<=8;slot++)if(diag_valid&((uint16_t)1u<<slot)){
   uint8_t payload[27]={after,packet_stage,slot?packet_offset+slot-1:255};memcpy(payload+3,diag_pages[slot],24);record(PSTR("UZNG01"),payload,sizeof payload);
  }
  if(count<=(uint32_t)packet_offset+8u)break;
 }
}
#endif
static void diagnostics(uint8_t after){
    memset(diag_pages,0,sizeof(diag_pages));diag_valid=0;diag_enabled=1;
    uint8_t result=at(PSTR("AT+UNDIAG?\r\n"),5000);diag_enabled=0;
    idle_ms(30);
    uint8_t summary[4]={after,result,diag_valid,diag_valid>>8};
    record(PSTR("UZNE01"),summary,sizeof(summary));
    for(uint8_t n=0;n<11;n++)if(diag_valid&((uint16_t)1u<<n)){
        uint8_t payload[26]={after,n};memcpy(payload+2,diag_pages[n],24);
        record(PSTR("UZND01"),payload,sizeof(payload));
    }
#if NB_PACKET_TRACE
    packet_diagnostics(after);
#endif
    diagnostic_text_length=0;text_overflow=0;text_enabled=1;
    (void)at(PSTR("AT+CIFSR\r\n"),3000);
    (void)at(PSTR("AT+CIPSTATUS\r\n"),3000);
    /* Read-only associated AP metadata (channel/RSSI) and current mode. */
    (void)at(PSTR("AT+CWMODE?\r\n"),2000);
    (void)at(PSTR("AT+CWJAP?\r\n"),2000);
    (void)at(PSTR("AT+GMR\r\n"),3000);
    (void)at(PSTR("AT+SLEEP?\r\n"),2000);
    (void)at(PSTR("AT+SYSRAM?\r\n"),2000);
    (void)at(PSTR("AT+F?\r\n"),2000);
    (void)at(PSTR("AT+UNSSL?\r\n"),5000);
    text_enabled=0;factory_metadata();idle_ms(30);
    uint8_t text_summary[4]={after,text_overflow,diagnostic_text_length,diagnostic_text_length>>8};
    record(PSTR("UZNS01"),text_summary,sizeof(text_summary));
    for(uint16_t offset=0;offset<diagnostic_text_length;offset+=61u){
        uint8_t payload[64]={after,offset/61u,0};
        uint16_t remaining=diagnostic_text_length-offset;
        payload[2]=remaining>61u?61u:remaining;
        memcpy(payload+3,diagnostic_text+offset,payload[2]);
        record(PSTR("UZNT01"),payload,sizeof(payload));
    }
}
/* Send the ESP's own link records to the PC over a fresh ordinary socket, so
 * disconnect reasons need no logic analyzer. Runs only after the test ended. */
#define NB_LINK_REPORT (!NB_UDP&&!NB_TLS&&!NB_RADIO_GENERATOR)
#if NB_LINK_REPORT
static void put_ram(const char *p,uint16_t n){
    UCSR0A=_BV(U2X0)|_BV(TXC0);
    while(n--){while(!(UCSR0A&_BV(UDRE0))){at_receive();now();}UDR0=*p++;}
    while(!(UCSR0A&_BV(TXC0))){at_receive();now();}
}
static uint8_t send_begin(uint16_t n){
    char command[24];snprintf_P(command,sizeof command,PSTR("AT+CIPSEND=%u\r\n"),n);
    idle_ms(30);line_length=terminal=prompt=0;put_ram(command,strlen(command));
    uint32_t begin=now();while(!prompt&&terminal!=2&&now()-begin<ms_ticks(5000))at_receive();
    return prompt;
}
static void link_report(uint8_t status){
    char head[28];uint8_t connected=0,pages=0;uint32_t begin=now();
    (void)at(PSTR("AT+CIPCLOSE\r\n"),3000);
    if(at(PSTR("AT+CIPMODE=0\r\n"),2000)!=1)return;
    while(!connected&&now()-begin<ms_ticks(90000)){
        connected=at(PSTR(NB_CONNECT_COMMAND),30000)==1;
        if(!connected)idle_ms(1000);
    }
    if(!connected)return;
    for(uint8_t n=0;n<11;n++)if(diag_valid&((uint16_t)1u<<n))++pages;
    uint8_t size=snprintf_P(head,sizeof head,PSTR("UZND status=%u pages=%u\n"),status,pages);
    if(!send_begin(size+pages*52u))return;
    put_ram(head,size);
    for(uint8_t n=0;n<11;n++)if(diag_valid&((uint16_t)1u<<n)){
        char row[53];snprintf_P(row,sizeof row,PSTR("%02u "),n);
        for(uint8_t i=0;i<24;i++)snprintf_P(row+3+2*i,3,PSTR("%02x"),diag_pages[n][i]);
        row[51]='\n';put_ram(row,52);
    }
    idle_ms(1000);
    if(diagnostic_text_length&&send_begin(diagnostic_text_length)){put_ram((const char*)diagnostic_text,diagnostic_text_length);idle_ms(1000);}
}
#endif
static void finish(uint8_t status) __attribute__((noreturn));
static void finish(uint8_t status){
    stats.status=status;nb_result(report_bytes,&stats);record(PSTR("UZNF01"),report_bytes,NB_RESULT);
    /* Preserve live ESP diagnostics before any reset. The PC stops sending on
     * the terminal report; guard escape in both directions and require AT OK. */
    rx_trace=0;uint8_t found=command_mode(20000);
    if(found){
        diagnostics(1);
#if NB_LINK_REPORT
        link_report(status);
#endif
        uint8_t closed[2];closed[1]=at(PSTR("AT+CIPCLOSE\r\n"),3000);
        closed[0]=at(PSTR("AT+CIPMODE=0\r\n"),2000);
        record(PSTR("UZNC01"),closed,sizeof(closed));
        /* Separate live snapshot: did close return the held RX buffers? */
        idle_ms(250);diagnostics(2);
    }
    uint8_t done[2]={found,status};record(PSTR("UZNI01"),done,sizeof(done));
    /* Remain installed and idle. A checked read-only ISP reset starts another
     * run without rewriting this ROM or restoring Radio. */
    UCSR0B=0;for(;;){PORTB^=_BV(PB0);_delay_ms(250);}
}
static uint8_t setup(void){
    stage(1);baud(9600);reset_esp();idle_ms(5000);
    if(!command_mode(45000))return 1;
    stage(2);if(at(PSTR("ATE0\r\n"),2000)!=1)return 2;
    if(at(PSTR("AT+SYSSTORE=0\r\n"),2000)!=1)return 3;
    diagnostics(0);
    stage(3);(void)at(PSTR("AT+CIPCLOSE\r\n"),5000);
    if(at(PSTR("AT+CIPMODE=0\r\n"),2000)!=1)return 4;
    if(at(PSTR("AT+CIPMUX=0\r\n"),2000)!=1)return 5;
    if(at(PSTR("AT+CIPRECVMODE=0\r\n"),2000)!=1)return 6;
#if NB_SLEEP_OVERRIDE == 0
    if(at(PSTR("AT+SLEEP=0\r\n"),2000)!=1)return 17;
#elif NB_SLEEP_OVERRIDE == 1
    if(at(PSTR("AT+SLEEP=1\r\n"),2000)!=1)return 17;
#endif
#if NB_DIRECT_OPEN_AP
    if(at(PSTR("AT+CWMODE=1\r\n"),2000)!=1)return 13;
    if(at(PSTR("AT+CWJAP=\"Uzenet-Direct-Test\",\"\"\r\n"),45000)!=1)return 14;
#elif NB_REJOIN_SAVED_AP
    /* Execute-form CWJAP reuses driver settings without exposing credentials. */
    if(at(PSTR("AT+CWQAP\r\n"),5000)!=1)return 15;
    if(at(PSTR("AT+CWJAP\r\n"),30000)!=1)return 16;
#endif
    stage(4);
    /* Runtime-only baud. A missing old-rate tail does not establish failure;
     * two exact target-rate AT replies are mandatory. */
    if(at(PSTR(NB_UART_COMMAND),2000)==2)return 7;
    idle_ms(100);baud(NB_BAUD);idle_ms(100);
    if(at(PSTR("AT\r\n"),2000)!=1||at(PSTR("AT\r\n"),2000)!=1)return 8;
#if NB_RADIO_FEATURES
    if(at(PSTR(NB_FEATURE_COMMAND),2000)!=1)return 9;
#endif
    stage(5);
#if NB_RADIO_GENERATOR
    return 0; /* Internal generator owns its socket; no UART passthrough. */
#endif
#if NB_TLS
    /* Test server only. SYSSTORE=0 precedes this temporary auth setting. */
    if(at(PSTR("AT+CIPSSLCCONF=1,0\r\n"),2000)!=1)return 10;
#endif
    /* DHCP may finish later than the AT parser becomes ready. Retry explicit
     * connection errors within a bounded startup interval, never a data phase. */
    uint32_t connection_started=now();uint8_t connected=0;
    while(now()-connection_started<ms_ticks(60000)){
        if(at(PSTR(NB_CONNECT_COMMAND),30000)==1){connected=1;break;}
        idle_ms(1000);
    }
    if(!connected)return 11;
    if(at(PSTR("AT+CIPMODE=1\r\n"),2000)!=1)return 12;
    stage(6);line_length=terminal=prompt=0;text(PSTR("AT+CIPSEND\r\n"));
    uint32_t begin=now();while(!prompt&&terminal!=2&&now()-begin<ms_ticks(3000))at_receive();
    if(!prompt)return 13;
    idle_ms(200);memset(&stats,0,sizeof(stats));return 0;
}
static uint8_t write_bytes(const uint8_t *p,uint8_t n){
    uint32_t start=now();UCSR0A=_BV(U2X0)|_BV(TXC0);
    while(n--){while(!(UCSR0A&_BV(UDRE0))){now();if(now()-start>ms_ticks(1000))return 0;}UDR0=*p++;}
    while(!(UCSR0A&_BV(TXC0))){now();if(now()-start>ms_ticks(1000))return 0;}
    return 1;
}
static uint8_t read_command(void){
    uint8_t n=0;uint32_t start=now();
    while(n<NB_COMMAND){
        int16_t b=uart_get();if(b>=0)command_bytes[n++]=b;
        if(now()-start>ms_ticks(30000))return 0;
    }
    return !memcmp(command_bytes,"UZC1",4)&&!nb_u16(command_bytes+6)&&
        nb_u32(command_bytes+28)==nb_crc(command_bytes,28);
}
static void run_phase(void){
    uint8_t phase=command_bytes[4],mode=command_bytes[5];
    uint32_t down=nb_u32(command_bytes+8),up=nb_u32(command_bytes+12),rate=nb_u32(command_bytes+16);
    uint32_t timeout=nb_u32(command_bytes+20),seed=nb_u32(command_bytes+24);
    memset(&stats,0,sizeof(stats));stats.phase=phase;stats.mode=mode;
    if(mode<NB_DOWN||mode>NB_DUPLEX||down>16384u||up>16384u||!timeout||timeout>480000UL||rate>44744UL||
       (mode==NB_DOWN&&up)||(mode==NB_UP&&down)||(!down&&!up))finish(NB_BAD_FRAME);
#if NB_UDP
    if(up||down>NB_UDP_MAX_BLOCKS)finish(NB_BAD_FRAME);
    memset(&udp_tracker,0,sizeof(udp_tracker));
#endif
    nb_receiver_init(&receiver,&stats,seed,NB_DOWN);nb_sender_init(&sender,phase,seed,NB_UP);
    uint8_t saved=SREG;cli();rx_flags=0;rx_fault_events=0;rx_max_gap=0;nb_gap_init(&gaps,NB_TICKS_SECOND);SREG=saved;
    uint8_t ack[12]={'U','Z','A','1',phase,mode,0,0};nb_put32(ack+8,nb_crc(ack,8));
    if(!write_bytes(ack,sizeof(ack)))finish(NB_TIMEOUT);
    uint32_t started=now(),last_progress=started,next_tx=started,clock=started,tx_seen=0;
    uint32_t spacing=rate?NB_TICKS_SECOND/rate:0,remainder=rate?NB_TICKS_SECOND%rate:0,fraction=0;
    uint32_t limit=ms_ticks(timeout);uint8_t service=0;
    uint16_t last_poll=TCNT1,max_poll=0;
    saved=SREG;cli();rx_last=started;rx_trace=1;SREG=saved;
    while(stats.down_blocks<down||stats.up_blocks<up){
        saved=SREG;cli();uint16_t poll_clock=TCNT1;SREG=saved;
        uint16_t gap=poll_clock-last_poll;last_poll=poll_clock;
        if(gap>max_poll)max_poll=gap;
        if(rx_flags){stats.status=NB_UART;break;}
        int16_t b=uart_get();
        if(b>=0){
#if NB_UDP
            if(receiver.at==11u){
                uint32_t sequence=nb_u32(receiver.header+6);
                if(sequence>=down){++stats.sequence_errors;receiver.error=1;stats.status=NB_BAD_FRAME;break;}
                receiver.expected_seq=sequence;
            }
#endif
            int8_t completed=stats.down_blocks>=down?-1:nb_receive(&receiver,b);
            if(completed<0){stats.status=NB_BAD_FRAME;break;}
#if NB_UDP
            if(completed==1){
                int8_t duplicate=nb_udp_add(&udp_tracker,nb_u32(receiver.header+6),down);
                if(duplicate<0){++stats.sequence_errors;stats.status=NB_BAD_FRAME;break;}
                if(duplicate){--stats.down_blocks;stats.down_bytes-=NB_PAYLOAD;}
            }
#endif
        }
        uint8_t tx_ready=stats.up_blocks<up&&(UCSR0A&_BV(UDRE0));
        if(tx_ready&&rate)clock=now();
        if(tx_ready&&(!rate||(int32_t)(clock-next_tx)>=0)){
            uint16_t at=sender.at;uint8_t byte=nb_send(&sender);
            UCSR0A=_BV(U2X0)|_BV(TXC0);UDR0=byte;last_progress=clock;
            if(at>=12u&&at<NB_FRAME-4u)++stats.up_bytes;
            stats.up_blocks=sender.seq;
            if(rate){
                /* No accumulated burst allowance after a foreground delay. */
                next_tx=clock+spacing;fraction+=remainder;
                if(fraction>=rate){++next_tx;fraction-=rate;}
            }
        }
        if(!(++service&31u)||b<0){
            /* The RX interrupt timestamps arrivals. Read both observations in
             * one critical section so an IRQ cannot publish a newer arrival
             * between reading the clock and checking its elapsed interval. */
            saved=SREG;cli();uint32_t received=rx_last;clock=raw_clock();SREG=saved;
            if(stats.up_bytes!=tx_seen){tx_seen=stats.up_bytes;last_progress=clock;}
            if((int32_t)(received-last_progress)>0)last_progress=received;
            if(nb_expired(clock,started,limit)||nb_expired(clock,last_progress,ms_ticks(30000))||
               (stats.down_blocks<down&&nb_expired(clock,received,ms_ticks(30000)))){stats.status=NB_TIMEOUT;break;}
            if(clock>ms_ticks(540000)){stats.status=NB_DEADLINE;break;}
        }
    }
    if(up){while(!(UCSR0A&_BV(TXC0)))now();}
    stats.elapsed_ticks=now()-started;
    saved=SREG;cli();rx_trace=0;stats.max_rx_gap_ticks=rx_max_gap;stats.uart_faults=rx_flags;stats.rx_fault_count=rx_fault_events;SREG=saved;
    stats.max_poll_gap_ticks=max_poll;
    if(stats.uart_faults)stats.status=NB_UART;
    nb_result(report_bytes,&stats);
#if NB_UDP
    uint8_t udp_summary[28];
    nb_put32(udp_summary,down);nb_put32(udp_summary+4,udp_tracker.unique);
    nb_put32(udp_summary+8,udp_tracker.duplicates);nb_put32(udp_summary+12,udp_tracker.out_of_order);
    nb_put32(udp_summary+16,udp_tracker.next==down?0xffffffffUL:udp_tracker.next);
    nb_put32(udp_summary+20,udp_tracker.highest_plus_one);nb_put32(udp_summary+24,rx_last-started);
    record(PSTR("UZNU01"),udp_summary,sizeof(udp_summary));
#endif
    if(receiver.error){
        uint8_t failed_header[18]={phase,mode};
        nb_put32(failed_header+2,receiver.expected_seq);memcpy(failed_header+6,receiver.header,12);
        record(PSTR("UZNB01"),failed_header,sizeof(failed_header));
    }
    /* PC waits for this result before its next command; report output cannot
     * interrupt a successful stream. Failures terminate rather than resync. */
    record(PSTR("UZNR01"),report_bytes,NB_RESULT);
    if(!write_bytes(report_bytes,NB_RESULT))finish(NB_TIMEOUT);
#if !NB_UDP
    /* rx_trace is clear, so the interrupt no longer updates the summary. */
    uint8_t gap_bytes[NB_GAPS];nb_gap_record(gap_bytes,&gaps,phase,stats.down_blocks*NB_FRAME+receiver.at);
    if(!write_bytes(gap_bytes,NB_GAPS))finish(NB_TIMEOUT);
#endif
    if(stats.status)finish(stats.status);
}
int main(void){
    cli();TIMSK0=TIMSK1=TIMSK2=0;TCCR0B=TCCR1B=TCCR2B=0;TCCR0A=TCCR1A=TCCR2A=0;
    UCSR0B=0;SPCR=0;PORTA=_BV(PA4);DDRA=_BV(PA4);
    PORTB=_BV(PB4)|_BV(PB7);DDRB=_BV(PB0)|_BV(PB4)|_BV(PB5)|_BV(PB7);
    PORTC=0;DDRC=0xff;PORTD=_BV(PD1)|_BV(PD6);DDRD=_BV(PD1)|_BV(PD6)|_BV(PD7);
    TCCR1B=_BV(CS11)|_BV(CS10);TCNT1=0;TIMSK1=_BV(TOIE1);sei();
    uint8_t result=setup();if(result){stats.mode=result;finish(NB_SETUP);}
#if NB_RADIO_GENERATOR
    stage(6);gen_enabled=1;gen_valid=0;
    uint8_t generated=at(PSTR("AT+UNGEN=24000,454\r\n"),120000UL);gen_enabled=0;
    uint8_t payload[13]={generated};memcpy(payload+1,gen_reply,12);record(PSTR("UZNV01"),payload,sizeof payload);
    finish(generated==1&&gen_valid&&!nb_u32(gen_reply+8)?NB_OK:NB_SETUP);
#endif
    uint8_t hello[NB_HELLO]={'U','Z','H','1'};nb_put32(hello+4,NB_BAUD);nb_put32(hello+8,F_CPU);
    nb_put16(hello+12,NB_PAYLOAD);nb_put16(hello+14,(NB_TLS?1u:0u)|(NB_RADIO_FEATURES?2u:0u)|(NB_UDP?4u:NB_FLAG_GAPS));
    nb_put32(hello+16,nb_crc(hello,16));if(!write_bytes(hello,sizeof(hello)))finish(NB_TIMEOUT);
    for(;;){
        if(!read_command())finish(NB_BAD_FRAME);
        if(command_bytes[5]==0u){stats.phase=command_bytes[4];stats.mode=0;finish(NB_OK);}
        run_phase();
    }
}
