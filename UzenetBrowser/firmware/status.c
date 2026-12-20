/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "status.h"
#include <avr/pgmspace.h>

static uint8_t append(uint8_t *line,uint8_t at,const char *text) {
    uint8_t ch;
    while(at<64 && (ch=pgm_read_byte(text++)))line[at++]=ch;
    return at;
}
static uint8_t number(uint8_t *line,uint8_t at,uint16_t value) {
    uint16_t divisor=10000;
    uint8_t started=0;
    do {
        uint8_t digit=value/divisor;
        value%=divisor;
        if(digit || started || divisor==1) {
            if(at<64)line[at++]=(uint8_t)('0'+digit);
            started=1;
        }
        divisor/=10;
    }while(divisor);
    return at;
}
void BrowserStatusFormat(const BrowserLinkStatus *status,uint8_t line[64]) {
    const char *message;
    uint8_t at=0,i;
    for(i=0;i<64;i++)line[i]=' ';
    if(!status)return;
    if(status->stage==LINK_FAILED) {
        switch(status->failure) {
        case LINK_FAILURE_PERMISSION:message=PSTR("Permission denied: enable browser.use.");break;
        case LINK_FAILURE_PING:message=PSTR("No saved Uzenet connection.");break;
        case LINK_FAILURE_PROBE:message=PSTR("Uzenet service probe timed out.");break;
        case LINK_FAILURE_AT:message=PSTR("ESP command timed out.");break;
        case LINK_FAILURE_REPLY:message=PSTR("Browser response timed out.");break;
        case LINK_FAILURE_SERVER:
            switch(status->error) {
            case 1:message=PSTR("Browser request rejected.");break;
            case 2:message=PSTR("Browser session expired.");break;
            case 3:message=PSTR("Browser service busy.");break;
            case 4:message=PSTR("Browser sequence rejected.");break;
            default:message=PSTR("Browser server error ");break;
            }
            break;
        default:message=PSTR("Browser connection failed.");break;
        }
        at=append(line,at,message);
        if(status->failure==LINK_FAILURE_SERVER && (status->error<1 || status->error>4))
            at=number(line,at,status->error);
        at=append(line,at,PSTR(" Retry "));
        at=number(line,at,(status->retry_frames+59u)/60u);
        append(line,at,PSTR("s  START: retry"));
        return;
    }
    switch(status->stage) {
    case LINK_RESET:message=PSTR("Uzenet: resetting ESP...");break;
    case LINK_PING:message=PSTR("Uzenet: waiting for saved connection...");break;
    case LINK_PROBE:message=PSTR("Uzenet: identifying browser...");break;
    case LINK_QUIET:case LINK_ESCAPE:message=PSTR("Uzenet: entering ESP command mode...");break;
    case LINK_BAUD:message=PSTR("Uzenet: changing temporary UART speed...");break;
    case LINK_VERIFY:message=PSTR("Uzenet: checking ESP...");break;
    case LINK_MAC:message=PSTR("Uzenet: reading station identity...");break;
    case LINK_STREAM:message=PSTR("Uzenet: resuming saved connection...");break;
    case LINK_HELLO:message=PSTR("Uzenet: contacting browser service...");break;
    case LINK_ONLINE:message=PSTR("Uzenet: browser connected.");break;
    default:message=PSTR("Uzenet: reconnecting...");break;
    }
    at=append(line,at,message);
    if(status->attempt) {
        at=append(line,at,PSTR(" Retry "));number(line,at,status->attempt);
    }
}
