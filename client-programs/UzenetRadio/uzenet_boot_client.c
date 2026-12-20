#include "uzenet_boot_client.h"

#include <stddef.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#define BOOT_CONST PROGMEM
#define BOOT_READ(p) pgm_read_byte(p)
#else
#define BOOT_CONST
#define BOOT_READ(p) (*(p))
#endif

static uint8_t token_step(const char *token, uint8_t pos, uint8_t byte)
{
    if (byte == (uint8_t)BOOT_READ(token + pos)) {
        ++pos;
        if (BOOT_READ(token + pos) == '\0') return 0xffu;
        return pos;
    }
    return byte == (uint8_t)BOOT_READ(token) ? 1u : 0u;
}

static void uart_put_text(const char *text)
{
    while (*text) UzenetPlatformUartPut((uint8_t)*text++);
}

static void uart_put_u32_decimal(uint32_t value)
{
    static char digits[10]; uint8_t n=0u;
    do { digits[n++]=(char)('0'+(value%10u)); value/=10u; }
    while(value && n<sizeof(digits));
    while(n) UzenetPlatformUartPut((uint8_t)digits[--n]);
}

void UzenetBootOpenDefault(void)
{
    UzenetPlatformUartReopen(UZENET_BOOT_BAUD);
    UzenetPlatformUartFlushRx();
}

static uint8_t wait_raw_byte(uint8_t wanted, uint16_t frames)
{
    while(frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            if((uint8_t)r==wanted) return 1u;
        }
        UzenetPlatformWaitFrame();
    }
    return 0u;
}

/* Deferred-link firmware holds the saved link at power-on until PA7 (ESP
 * GPIO0) is held low 150..400 ms after at least 100 ms high. A running
 * link and older firmware ignore the pulse. GPIO0 low while the ESP leaves
 * reset selects its ROM bootloader, so no pulse comes in the first window.
 * Weak: a board may supply its own pin control. */
#ifdef __AVR__
#include <avr/io.h>
__attribute__((weak)) void UzenetPlatformLinkPin(uint8_t low)
{
    /* Open drain: never driven high and no AVR pull-up (the ESP's is 3.3 V). */
    PORTA&=(uint8_t)~_BV(PA7);
    if(low)DDRA|=_BV(PA7); else DDRA&=(uint8_t)~_BV(PA7);
}
#else
__attribute__((weak)) void UzenetPlatformLinkPin(uint8_t low){(void)low;}
#endif
#define UZENET_LINK_PULSE_FRAMES 12u /* 200 ms */
static void link_start_pulse(void)
{
    uint8_t i;
    UzenetPlatformLinkPin(1u);
    for(i=0u;i<UZENET_LINK_PULSE_FRAMES;i++)UzenetPlatformWaitFrame();
    UzenetPlatformLinkPin(0u);
}

UzenetBootResult UzenetBootWaitForLink(uint16_t timeout_frames)
{
    /* SAVETRANSLINK reconnects itself.  A raw 0x37 is safe to retry while the
     * SSL pipe is still coming up; once Room authenticates the client cert it
     * answers 0x38 on the same transparent stream. */
    /* A running link answers in the first, short window. After it, a start
     * pulse before every third window: one sent before the ESP finished
     * booting is not seen. */
    uint8_t windows=0u;
    while(timeout_frames){
        uint16_t window=windows?60u:20u;
        if(window>timeout_frames)window=timeout_frames;
        if(windows%3u==1u)link_start_pulse();
        if(windows<255u)++windows;
        UzenetPlatformUartPut(UZENET_CMD_LINK_PING);
        if(wait_raw_byte(UZENET_EVT_LINK_PONG,window)) return UZENET_BOOT_OK;
        timeout_frames=(uint16_t)(timeout_frames-window);
    }
    return UZENET_BOOT_NO_LINK;
}

UzenetBootResult UzenetBootRetriggerLink(uint16_t timeout_frames)
{
    /* ESP-AT v2.3's CIPRECONNINTV owns reconnect.  There is intentionally no
     * game-side reconnect AT command or hostname. */
    return UzenetBootWaitForLink(timeout_frames);
}

static UzenetBootResult wait_rsvp(uint16_t timeout_frames,UzenetBootReply *reply,
                                  uint8_t expected_bytes)
{
    uint8_t stored=0u,started=0u;
    if(reply) reply->length=0u;
    if(!expected_bytes || expected_bytes>UZENET_BOOT_MAX_RSVP_BYTES)
        return UZENET_BOOT_BAD_REPLY;
    while(timeout_frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            const uint8_t b=(uint8_t)r;
            if(!started){
                if(b!=UZENET_EVT_RSVP_RESULT) continue;
                started=1u;
            }
            if(reply) reply->bytes[stored]=b;
            ++stored;
            if(stored==expected_bytes){ if(reply) reply->length=stored; return UZENET_BOOT_OK; }
        }
        UzenetPlatformWaitFrame();
    }
    return UZENET_BOOT_BAD_REPLY;
}

UzenetBootResult UzenetBootIdentify(const uint8_t rom_id[8],uint16_t auto_filter,
                                    uint8_t probe_mode,uint16_t send_timeout_frames,
                                    uint16_t reply_timeout_frames,UzenetBootReply *reply)
{
    uint8_t i; UzenetBootResult result;
    if(!rom_id) return UZENET_BOOT_SEND_FAILED;
    result=UzenetBootWaitForLink(send_timeout_frames);
    if(result!=UZENET_BOOT_OK) return result;
    UzenetPlatformUartPut(UZENET_CMD_ROM_IDENTIFY);
    for(i=0u;i<8u;i++) UzenetPlatformUartPut(rom_id[i]);
    UzenetPlatformUartPut(UZENET_CMD_SET_AUTO_FILTER);
    UzenetPlatformUartPut((uint8_t)(auto_filter>>8));
    UzenetPlatformUartPut((uint8_t)auto_filter);
    UzenetPlatformUartPut(UZENET_CMD_CHECK_RSVP);
    UzenetPlatformUartPut(probe_mode);
    return wait_rsvp(reply_timeout_frames,reply,
        (probe_mode&UZENET_PROBE_MODE_TCP_GAMEPLAY)?3u:10u);
}

static UzenetBootResult wait_ok(uint16_t timeout_frames)
{
    static const char ok_token[] BOOT_CONST="OK\r\n";
    static const char error_token[] BOOT_CONST="ERROR\r\n";
    static const char fail_token[] BOOT_CONST="FAIL\r\n";
    uint8_t op=0u,ep=0u,fp=0u;
    while(timeout_frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            op=token_step(ok_token,op,b); if(op==0xffu) return UZENET_BOOT_OK;
            ep=token_step(error_token,ep,b); fp=token_step(fail_token,fp,b);
            if(ep==0xffu||fp==0xffu) return UZENET_BOOT_BAUD_FAILED;
        }
        UzenetPlatformWaitFrame();
    }
    return UZENET_BOOT_BAUD_FAILED;
}

static UzenetBootResult wait_passthrough_prompt(uint16_t timeout_frames)
{
    uint8_t op=0u,ep=0u;
    static const char ok[] BOOT_CONST="OK\r\n",err[] BOOT_CONST="ERROR\r\n";
    while(timeout_frames--){
        int16_t r;
        while((r=UzenetPlatformUartGet())>=0){
            uint8_t b=(uint8_t)r;
            if(b=='>') return UZENET_BOOT_OK;
            op=token_step(ok,op,b); ep=token_step(err,ep,b);
            if(ep==0xffu) return UZENET_BOOT_BAUD_FAILED;
        }
        UzenetPlatformWaitFrame();
    }
    (void)op;
    return UZENET_BOOT_BAUD_FAILED;
}

static UzenetBootResult escape_passthrough(uint16_t command_timeout_frames)
{
    /* Use a full guard second on both sides, covering saved passthrough
     * firmware and the emulator's one-second escape detector. */
    for(uint8_t i=0u;i<65u;i++) UzenetPlatformWaitFrame();
    UzenetPlatformUartPut('+'); UzenetPlatformUartPut('+'); UzenetPlatformUartPut('+');
    for(uint8_t i=0u;i<65u;i++) UzenetPlatformWaitFrame();
    UzenetPlatformUartFlushRx();
    uart_put_text("AT\r\n");
    return wait_ok(command_timeout_frames);
}

static UzenetBootResult resume_passthrough(uint16_t timeout_frames)
{
    UzenetPlatformUartFlushRx();
    uart_put_text("AT+CIPSEND\r\n");
    return wait_passthrough_prompt(timeout_frames);
}

UzenetBootResult UzenetBootResumeSavedLink(uint16_t command_frames, uint16_t link_frames)
{
    UzenetBootResult r = escape_passthrough(command_frames);
    if(r != UZENET_BOOT_OK){
        /* If already in AT mode, the previous raw probes/+++ can prefix the
         * first AT line. Its CRLF clears that line; require a clean AT reply. */
        UzenetPlatformUartFlushRx();
        uart_put_text("AT\r\n");
        r = wait_ok(command_frames);
    }
    if(r != UZENET_BOOT_OK) return r;
    r = resume_passthrough(command_frames);
    if(r != UZENET_BOOT_OK) return r;
    return UzenetBootWaitForLink(link_frames);
}

UzenetBootResult UzenetBootSetCurrentBaud(uint32_t baud,uint16_t settle_frames,
                                          uint16_t verify_timeout_frames)
{
    UzenetBootResult r;
    if(baud<300u || baud>1000000UL) return UZENET_BOOT_BAUD_FAILED;
    r=escape_passthrough(verify_timeout_frames); if(r!=UZENET_BOOT_OK) return r;
    uart_put_text("AT+UART_CUR="); uart_put_u32_decimal(baud); uart_put_text(",8,1,0,0\r\n");
    /* Rejected UART_CUR leaves the ESP at the original baud. Do not discard
     * its ERROR and mistake a later permissive emulator AT reply for proof.
     * Accepted firmware may reply at either speed, so only explicit rejection
     * is checked here; the new-speed AT probe remains the success test. */
    static const char error_token[] BOOT_CONST = "ERROR";
    uint8_t error_pos=0u;
    while(settle_frames--){
        UzenetPlatformWaitFrame();
        int16_t byte;
        while((byte=UzenetPlatformUartGet())>=0){
            error_pos=token_step(error_token,error_pos,(uint8_t)byte);
            if(error_pos==0xffu){
                (void)resume_passthrough(verify_timeout_frames);
                return UZENET_BOOT_BAUD_FAILED;
            }
        }
    }
    UzenetPlatformUartReopen(baud); UzenetPlatformUartFlushRx();
    uart_put_text("AT\r\n"); if(wait_ok(verify_timeout_frames)!=UZENET_BOOT_OK) return UZENET_BOOT_BAUD_FAILED;
    if(resume_passthrough(verify_timeout_frames)!=UZENET_BOOT_OK) return UZENET_BOOT_BAUD_FAILED;
    /* AT verification is local, but this proof crosses the browser relay/TLS
     * link. Do not give an Internet reply the short UART-command deadline.
     * WaitForLink retries once per second without repeating the baud switch. */
    return UzenetBootWaitForLink(verify_timeout_frames < 300u ? 300u : verify_timeout_frames);
}

UzenetBootResult UzenetBootRestoreDefaultBaud(uint16_t settle_frames,uint16_t verify_timeout_frames)
{
    return UzenetBootSetCurrentBaud(UZENET_BOOT_BAUD,settle_frames,verify_timeout_frames);
}

const char *UzenetBootResultText(UzenetBootResult result)
{
    switch(result){
        case UZENET_BOOT_OK:return "connected";
        case UZENET_BOOT_NO_LINK:return "saved TLS link unavailable; run UNTool";
        case UZENET_BOOT_LINK_FAILED:return "saved TLS link failed; run UNTool";
        case UZENET_BOOT_SEND_FAILED:return "UzeNet raw send failed";
        case UZENET_BOOT_BAD_REPLY:return "UzeNet did not accept ROM identity";
        case UZENET_BOOT_BAUD_FAILED:return "ESP current-baud switch failed";
        default:return "UzeNet startup failed";
    }
}
