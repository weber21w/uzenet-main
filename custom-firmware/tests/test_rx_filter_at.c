#include "un_rx_filter.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern uint32_t __wrap_at_cmd_parse(const uint8_t *, uint32_t, void *);
static const uint8_t *observed;
static uint32_t observed_length;
uint32_t __real_at_cmd_parse(const uint8_t *line,uint32_t length,void *record)
{
    observed=line;observed_length=length;
    if(record && line){assert(length<32);memcpy(record,line,length);((uint8_t *)record)[length]=0;}
    return 0x12345678;
}
static void check(const char *line,const char *expected,bool changed)
{
    char record[32]={0};
    assert(__wrap_at_cmd_parse((const uint8_t *)line,strlen(line),record)==0x12345678);
    assert(!strcmp(record,expected) && observed_length==strlen(expected));
    assert((observed!=(const uint8_t *)line)==changed);
}
int main(void)
{
    char record[32],command[16],expected[18];
    for(unsigned v=0;v<=65535u;++v){
        sprintf(command,"AT+F=%04X",v);sprintf(expected,"AT+F=\"%04X\"",v);
        check(command,expected,true);
    }
    check("AT+F=10","AT+F=\"10\"",true);
    check("at+f=aBcD","at+f=\"aBcD\"",true);
    check("AT+F=1\r\n","AT+F=\"1\"\r\n",true);
    check("AT+F=FFFF\r\n","AT+F=\"FFFF\"\r\n",true);
    const char *unchanged[]={"AT","AT+F?","AT+F=","AT+F=10000","AT+F=0xFF","AT+F=-1",
        "AT+F=F,F","AT+F=FG","AT+FOO=FF","AT+CIPSEND=10","AT+F= FF","AT+F=FF ","helloAT+F=FF"};
    for(unsigned i=0;i<sizeof unchanged/sizeof *unchanged;++i)check(unchanged[i],unchanged[i],false);
    const uint8_t terminated[]="AT+F=FFFF\r\n";
    assert(__wrap_at_cmd_parse(terminated,sizeof terminated,record)==0x12345678);
    assert(!strcmp(record,"AT+F=\"FFFF\"\r\n"));
    assert(__wrap_at_cmd_parse(NULL,0,record)==0x12345678 && !observed);
    assert(__wrap_at_cmd_parse(terminated,sizeof terminated,NULL)==0x12345678 && observed==terminated);
    /* Distinct parsed records retain independent copied parameters. */
    char first[32],second[32];
    __wrap_at_cmd_parse((const uint8_t *)"AT+F=1",6,first);
    __wrap_at_cmd_parse((const uint8_t *)"AT+F=10",7,second);
    assert(!strcmp(first,"AT+F=\"1\"") && !strcmp(second,"AT+F=\"10\""));
    puts("PASS: all65536 bare hexadecimal values, case, CRLF/NUL, parser return/pointer forwarding, invalid/other commands and independent records");
}
