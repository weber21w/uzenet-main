#!/usr/bin/env python3
"""Exercise production ESP handshaking and RPCs using the real link/protocol C.

The UART mock implements the stock 128-byte rings, including TX backpressure.
It does not model electrical timing or add fault detection absent from the
stock receiver. No actual ESP settings, network connections, or credentials
are accessed by this test.
"""
from pathlib import Path
import shutil
import subprocess
import tempfile
import unittest

ROOT = Path(__file__).resolve().parents[1]

IO_HEADER = r"""
#pragma once
#include <stdint.h>
extern uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTD,DDRD;
#define _BV(n) (1u << (n))
#define U2X0 1
#define UCSZ01 2
#define UCSZ00 1
#define RXEN0 4
#define TXEN0 3
#define PD3 3
"""
UZEBOX_HEADER = r"""
#pragma once
#include <stdint.h>
void InitUartRxBuffer(void);
void InitUartTxBuffer(void);
int16_t UartReadChar(void);
int8_t UartSendChar(uint8_t value);
"""

HARNESS = r"""
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "link.c"
#include "protocol.c"

uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTD,DDRD;
static uint8_t rx[128],tx[128],rx_head,rx_tail,tx_head,tx_tail;
static uint8_t wire[8192];
static unsigned wire_length,display_commands;

void InitUartRxBuffer(void) {rx_head=rx_tail=0;}
void InitUartTxBuffer(void) {tx_head=tx_tail=0;}
int16_t UartReadChar(void) {
    uint8_t b;
    if(rx_head==rx_tail)return -1;
    b=rx[rx_tail];rx_tail=(rx_tail+1u)&127u;return b;
}
int8_t UartSendChar(uint8_t b) {
    uint8_t next=(tx_head+1u)&127u;
    if(next==tx_tail)return -1;
    tx[tx_head]=b;tx_head=next;return 0;
}
static void drain(unsigned count) {
    while(count-- && tx_tail!=tx_head) {
        assert(wire_length<sizeof wire);
        wire[wire_length++]=tx[tx_tail];tx_tail=(tx_tail+1u)&127u;
    }
}
static void frame(void) {BrowserLinkFrame();drain(128);}
static void frames(unsigned n) {while(n--)frame();}
static void feed(const uint8_t *p,unsigned n) {
    for(unsigned i=0;i<n;++i) {
        uint8_t next=(rx_head+1u)&127u;
        assert(next!=rx_tail);rx[rx_head]=p[i];rx_head=next;
    }
    BrowserLinkPump();drain(128);
}
static void feed_text(const char *p) {feed((const uint8_t *)p,strlen(p));}
static void expect_wire(const void *p,unsigned n) {
    assert(wire_length==n && !memcmp(wire,p,n));wire_length=0;
}
static void expect_text(const char *p) {expect_wire(p,strlen(p));}
static void fresh(void) {
    InitUartRxBuffer();InitUartTxBuffer();wire_length=0;
    DDRD=0;PORTD=255;BrowserLinkInit();
    assert(browser_link_state==LINK_RESET && !BrowserLinkOnline());
    assert(browser_link_failure==0 && (DDRD&_BV(PD3)) && !(PORTD&_BV(PD3)));
    frames(2);assert(browser_link_state==LINK_RESET && wire_length==0);
    frame();assert(browser_link_state==LINK_PING && wire_length==0);
    assert(!(DDRD&_BV(PD3)) && (PORTD&_BV(PD3)));
    assert(UCSR0A==_BV(U2X0));
    assert((((unsigned)UBRR0H<<8)|UBRR0L)==372u);
    assert(UCSR0B==(_BV(RXEN0)|_BV(TXEN0)));
    assert(UCSR0C==(_BV(UCSZ01)|_BV(UCSZ00)));
}
static void to_probe(void) {
    static const uint8_t expected[]={0x20,'U','Z','W','E','B','0','0','1',0x26,0,0,0x35,0};
    const uint8_t ping=0x37,pong[]={0xaa,0x38};
    /* Same non-gameplay bootstrap as Radio: identify only, auto-filter zero,
     * mode-zero readiness probe. Never request TCP gameplay or matchmaking. */
    assert(sizeof probe==14 && probe[0]==0x20);
    assert(!memcmp(probe+1,"UZWEB001",8));
    assert(probe[9]==0x26 && probe[10]==0 && probe[11]==0);
    assert(probe[12]==0x35 && probe[13]==0);
    fresh();frame();expect_wire(&ping,1);
    frames(59);assert(!wire_length);frame();expect_wire(&ping,1);
    feed(pong,sizeof pong);
    assert(browser_link_state==LINK_PROBE);expect_wire(expected,sizeof expected);
}
static void to_verify(void) {
    static const uint8_t first[]={0x12,0x36,1,2,3,4,5,6,7,8};
    const uint8_t last=9;
    to_probe();feed(first,sizeof first);
    assert(browser_link_state==LINK_PROBE); /* only nine bytes from 0x36 */
    feed(&last,1);assert(browser_link_state==LINK_QUIET);
    frames(89);assert(!wire_length && browser_link_state==LINK_QUIET);
    frame();assert(browser_link_state==LINK_ESCAPE);expect_text("+++");
    feed_text("\r\nOK\r\n"); /* escape acknowledgement is not AT verification */
    frames(89);assert(!wire_length && browser_link_state==LINK_ESCAPE);
    frame();assert(browser_link_state==LINK_VERIFY);expect_text("AT\r\n");
}
static void to_mac(void) {
    to_verify();
    feed_text("O");assert(browser_link_state==LINK_VERIFY && !wire_length);
    feed_text("K\r");assert(browser_link_state==LINK_VERIFY && !wire_length);
    feed_text("\n");assert(browser_link_state==LINK_MAC);
    expect_text("AT+CIPSTAMAC?\r\n");
}
static const uint8_t station[6]={2,0xaa,0xbb,0x0c,0x10,0xfe};
static void to_stream(void) {
    to_mac();feed_text("+CIPSTAMAC:\"02:AA:bb:0c:10:Fe\"\r\nOK\r\n");
    assert(browser_link_state==LINK_STREAM);expect_text("AT+CIPSEND\r\n");
}
static void to_hello(void) {
    static const uint8_t hello[]={(0xf0u|BROWSER_TUNNEL),14,2,0x20,1,0,0,0,0,0,2,0xaa,0xbb,0x0c,0x10,0xfe};
    to_stream();feed_text("\r\nOK\r\n>");
    assert(browser_link_state==LINK_HELLO && browser_protocol.waiting);
    assert(!memcmp(browser_protocol.device,station,6));
    expect_wire(hello,sizeof hello);
}
static void reply_packet(uint8_t kind,uint16_t seq,uint32_t session,const uint8_t *body,uint8_t n) {
    uint8_t p[82]={(0xf0u|BROWSER_TUNNEL),(uint8_t)(8u+n),2,kind,(uint8_t)seq,(uint8_t)(seq>>8),
                  (uint8_t)session,(uint8_t)(session>>8),(uint8_t)(session>>16),(uint8_t)(session>>24)};
    if(n)memcpy(p+10,body,n);feed(p,10u+n);
}
static void online(void) {
    to_hello();reply_packet(BROWSER_SESSION,1,0x11223344u,station,6);
    assert(browser_link_state==LINK_ONLINE && BrowserLinkOnline());
    assert(!browser_protocol.waiting && browser_protocol.session==0x11223344u);
}
static void assert_poll(uint8_t event,uint16_t argument) {
    assert(browser_protocol.waiting && browser_protocol.request_len==13);
    assert(browser_protocol.request[0]==(0xf0u|BROWSER_TUNNEL) && browser_protocol.request[1]==11);
    assert(browser_protocol.request[2]==2 && browser_protocol.request[3]==BROWSER_POLL);
    assert(browser_protocol.request[10]==event);
    assert(browser_protocol.request[11]==(uint8_t)argument);
    assert(browser_protocol.request[12]==(uint8_t)(argument>>8));
    expect_wire(browser_protocol.request,browser_protocol.request_len);
}
static void idle(void) {
    reply_packet(BROWSER_IDLE,browser_protocol.sequence,browser_protocol.session,NULL,0);
    assert(!browser_protocol.waiting);
}
static void room_denial(void) {
    static const char denial[]="S\x01PERMISSION DENIED";
    uint8_t p[sizeof denial+1u];p[0]=0xf0u|BROWSER_TUNNEL;p[1]=sizeof denial-1u;
    memcpy(p+2,denial,sizeof denial-1u);feed(p,sizeof p);
}
static void recovered_session(void) {
    /* Complete the actual automatic-retry RESET path; do not reset the
     * retained failure/error through the public fresh-start helper. */
    const uint8_t ping=0x37,pong=0x38,probe_reply[10]={0x36};
    assert(browser_link_state==LINK_RESET);frames(3);
    assert(browser_link_state==LINK_PING);frame();expect_wire(&ping,1);
    feed(&pong,1);expect_wire(probe,sizeof probe);feed(probe_reply,sizeof probe_reply);
    frames(90);expect_text("+++");frames(90);expect_text("AT\r\n");
    feed_text("OK\r\n");expect_text("AT+CIPSTAMAC?\r\n");
    feed_text("+CIPSTAMAC:\"02:aa:bb:0c:10:fe\"\r\nOK\r\n");
    expect_text("AT+CIPSEND\r\n");feed_text(">");
    expect_wire(browser_protocol.request,browser_protocol.request_len);
    assert(browser_link_state==LINK_HELLO);
    reply_packet(BROWSER_SESSION,browser_protocol.sequence,0x11223344u,station,6);
    assert(BrowserLinkOnline()&&!browser_link_failure&&!browser_link_error&&!attempt);
}

/* Real protocol.c is linked too; these bounded display adapters track when a
 * valid command is applied without requiring video/SPI hardware in this test. */
void BrowserDisplayClear(void) {++display_commands;}
bool BrowserDisplayRowMode(uint8_t r,uint8_t m) {++display_commands;return r<28&&(m==5||m==7);}
bool BrowserDisplayText(uint8_t r,uint8_t c,uint8_t f,uint8_t n,const uint8_t *p) {
    ++display_commands;return r<28&&c<64&&n&&n<=64-c&&f<=1&&p;
}
bool BrowserDisplayImage(uint8_t y,uint8_t o,uint8_t n,const uint8_t *p) {
    ++display_commands;return y<224&&o<72&&n&&n<=72-o&&p;
}
bool BrowserDisplayPalette(const uint8_t p[8]) {++display_commands;return p!=NULL;}

int main(void) {
    uint8_t saved[24],error=3,command[]={BROWSER_TEXT,4,2,0,1,'A'};
    unsigned before;
    uint16_t sequence;
    BrowserLinkStatus report;

    assert(BROWSER_TUNNEL==11u && (0xf0u|BROWSER_TUNNEL)==0xfbu);

    /* HELLO busy is a validated server rejection, not an unexplained timeout.
     * Keep the cause visible during retry and clear it after SESSION recovery. */
    to_hello();reply_packet(BROWSER_ERROR,browser_protocol.sequence,0,&error,1);
    assert(browser_link_state==LINK_FAILED&&browser_link_failure==LINK_FAILURE_SERVER);
    assert(browser_link_error==3&&!browser_protocol.waiting);
    BrowserLinkGetStatus(NULL);BrowserLinkGetStatus(&report);
    assert(report.stage==LINK_FAILED&&report.failure==LINK_FAILURE_SERVER&&report.error==3);
    assert(report.attempt==0&&report.retry_frames==121);
    frames(60);BrowserLinkGetStatus(&report);assert(report.retry_frames==61);
    frames(60);BrowserLinkGetStatus(&report);assert(report.retry_frames==1);
    frame();BrowserLinkGetStatus(&report);
    assert(report.stage==LINK_RESET&&report.failure==LINK_FAILURE_SERVER&&report.error==3);
    assert(report.attempt==1&&!report.retry_frames);recovered_session();
    BrowserLinkGetStatus(&report);
    assert(report.stage==LINK_ONLINE&&!report.failure&&!report.error&&!report.attempt&&!report.retry_frames);

    /* A Room permission denial can precede SESSION or follow an online POLL. */
    to_hello();room_denial();
    assert(browser_link_state==LINK_FAILED&&browser_link_failure==LINK_FAILURE_PERMISSION);
    assert(!browser_link_error&&!browser_protocol.waiting);
    frames(121);recovered_session();frame();assert_poll(BROWSER_NONE,0);
    room_denial();assert(browser_link_state==LINK_FAILED&&browser_link_failure==LINK_FAILURE_PERMISSION);
    assert(!browser_link_error&&!browser_protocol.waiting);
    frames(121);recovered_session();

    online();frame();assert_poll(BROWSER_NONE,0);idle();
    for(unsigned i=0;i<31;++i)assert(BrowserLinkEvent(BROWSER_TYPE,0x100u+i));
    assert(!BrowserLinkEvent(BROWSER_TYPE,999));
    assert(!BrowserLinkEvent(BROWSER_CLICK+1u,0));
    for(unsigned i=0;i<31;++i) {
        frame();assert_poll(BROWSER_TYPE,0x100u+i);idle();
    }
    frame();assert_poll(BROWSER_NONE,0);

    /* Unmatched replies leave the request outstanding; retry is byte-identical
     * and retains the sequence, avoiding duplicate input on a lost reply. */
    sequence=browser_protocol.sequence;memcpy(saved,browser_protocol.request,13);
    {
        /* UNOS tunnel 9 replies must not satisfy a browser-channel request. */
        uint8_t unos[]={0xf9,8,2,BROWSER_IDLE,(uint8_t)sequence,(uint8_t)(sequence>>8),
                        0x44,0x33,0x22,0x11};
        feed(unos,sizeof unos);assert(browser_protocol.waiting);
        assert(browser_protocol.parse_state==0);
    }
    reply_packet(BROWSER_IDLE,sequence+1u,browser_protocol.session,NULL,0);
    assert(browser_protocol.waiting);
    reply_packet(BROWSER_IDLE,sequence,browser_protocol.session+1u,NULL,0);
    assert(browser_protocol.waiting);
    frames(59);assert(!wire_length);frame();expect_wire(saved,13);
    assert(browser_protocol.sequence==sequence);
    idle();

    /* The validated display response is applied exactly once. */
    frame();assert_poll(BROWSER_NONE,0);before=display_commands;
    reply_packet(BROWSER_COMMAND,browser_protocol.sequence,browser_protocol.session,command,sizeof command);
    assert(display_commands==before+1 && browser_protocol.applied==1 && !browser_protocol.waiting);
    reply_packet(BROWSER_COMMAND,browser_protocol.sequence,browser_protocol.session,command,sizeof command);
    assert(display_commands==before+1); /* duplicate after acknowledgement */

    /* Exercise unsigned frame-clock wrap without changing retry identity. */
    ticks=65530u;frame();assert_poll(BROWSER_NONE,0);
    memcpy(saved,browser_protocol.request,13);frames(59);assert(!wire_length);
    frame();expect_wire(saved,13);assert(browser_link_state==LINK_ONLINE);idle();

    /* TX full is ordinary backpressure. Preserve the request and continue at
     * the exact next byte when ten slots, then the rest, become available. */
    frame();assert_poll(BROWSER_NONE,0);BrowserProtocolRetry();
    for(unsigned i=0;i<127;++i)assert(UartSendChar(0x55)==0);
    assert(UartSendChar(0x55)<0);BrowserLinkPump();
    assert(browser_protocol.tx_pos==0);
    drain(10);wire_length=0;BrowserLinkPump();
    assert(browser_protocol.tx_pos==10);
    drain(128);wire_length=0;BrowserLinkPump();drain(128);
    assert(browser_protocol.tx_pos==browser_protocol.request_len);
    expect_wire(browser_protocol.request+10,3);idle();

    frame();assert_poll(BROWSER_NONE,0);
    reply_packet(BROWSER_ERROR,browser_protocol.sequence,browser_protocol.session,&error,1);
    assert(browser_link_state==LINK_FAILED && browser_link_failure==6 && !BrowserLinkOnline());
    assert(browser_link_error==3);
    frames(120);assert(browser_link_state==LINK_FAILED);
    frame();assert(browser_link_state==LINK_RESET && attempt==1 && browser_link_failure==6 && browser_link_error==3);

    /* Each setup and application wait has a finite, exact timeout. */
    fresh();frames(1800);assert(browser_link_state==LINK_PING);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==1);
    to_probe();frames(180);assert(browser_link_state==LINK_PROBE);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==2);
    to_verify();frames(240);assert(browser_link_state==LINK_VERIFY);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==3);
    to_mac();feed_text("+CIPSTAMAC:\"02:AA:bb:0c:10:ZZ\"\r\nOK\r\n");
    assert(browser_link_state==LINK_MAC && !wire_length);
    frames(240);assert(browser_link_state==LINK_MAC);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==3);
    to_stream();frames(240);assert(browser_link_state==LINK_STREAM);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==3);
    to_hello();frames(900);assert(browser_link_state==LINK_HELLO);
    frame();assert(browser_link_state==LINK_FAILED && browser_link_failure==4);

    /* Failure backoff doubles, is bounded, and restart clears queued events. */
    for(unsigned a=0;a<4;++a) {
        attempt=a;wire_length=0;enter(LINK_FAILED);
        assert(BrowserLinkEvent(BROWSER_TYPE,'x'));
        BrowserLinkGetStatus(&report);assert(report.retry_frames==(120u<<a)+1u);
        frames(120u<<a);assert(browser_link_state==LINK_FAILED);
        BrowserLinkGetStatus(&report);assert(report.retry_frames==1);
        frame();assert(browser_link_state==LINK_RESET && attempt==(a<3?a+1:3));
        assert(event_head==event_tail);
    }
    puts("production 9600 ESP handshake, timeouts, backoff, queue, RPC retry and UART backpressure passed");
    return 0;
}
"""


class LinkTest(unittest.TestCase):
    def test_production_9600_saved_transport(self):
        compiler = shutil.which("cc")
        self.assertIsNotNone(compiler, "A host C compiler is required")
        with tempfile.TemporaryDirectory(prefix="uzebrowser-link-") as tmp:
            tmp = Path(tmp)
            (tmp / "avr").mkdir()
            (tmp / "avr/io.h").write_text(IO_HEADER)
            (tmp / "uzebox.h").write_text(UZEBOX_HEADER)
            (tmp / "link_test.c").write_text(HARNESS)
            binary = tmp / "link_test"
            build = subprocess.run(
                [compiler, "-std=c99", "-O2", "-Wall", "-Wextra", "-Werror",
                 "-Wno-misleading-indentation", "-DF_CPU=28636360UL",
                 "-DBROWSER_BAUD=9600UL", "-DBROWSER_DIRECT=0",
                 "-I", str(tmp), "-I", str(ROOT / "firmware"),
                 str(tmp / "link_test.c"), "-o", str(binary)],
                capture_output=True, text=True,
            )
            self.assertEqual(build.returncode, 0, build.stderr)
            result = subprocess.run([str(binary)], capture_output=True,
                                    text=True, timeout=10)
            self.assertEqual(result.returncode, 0, result.stderr)
            self.assertIn("passed", result.stdout)


if __name__ == "__main__":
    unittest.main()
