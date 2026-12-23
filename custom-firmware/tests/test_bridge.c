/* Host test of the actual ESP UART bridge with a mocked UART/AT/RTOS boundary.
 * Exercises concurrent TCP output, byte ownership and stock-path preservation;
 * does not claim to emulate the closed Espressif AT core or physical Wi-Fi. */
#include <assert.h>
#include <stdint.h>
#include <stdbool.h>
#include <stdio.h>
#include <string.h>
#include <pthread.h>
#define CONFIG_UN_ENABLE 1
#define CONFIG_IDF_TARGET_ESP8266 1
#define ESP_OK 0
typedef int esp_err_t;
#define GPIO_NUM_0 0
#define GPIO_MODE_INPUT 1
#define GPIO_MODE_OUTPUT_OD 2
#define GPIO_PULLUP_ENABLE 1
#define GPIO_INTR_DISABLE 0
typedef struct {unsigned pin_bit_mask;int mode,pull_up_en,intr_type;} gpio_config_t;
static struct {int tx,rx,cts,rts;} s_at_uart_port_pin={1,3,-1,-1};
static uint8_t uart_out[8192],uart_in[256];static unsigned out_count,in_count,in_pos,notified;
static int mock_gpio_level=1;
static int mock_gpio_direction=GPIO_MODE_INPUT,mock_gpio_fail_direction;
static bool mock_pause_after_sample;
static uint8_t mock_fifo[128],mock_shift_byte;
static unsigned mock_fifo_count,mock_write_limit=128;
static bool mock_shift_valid,mock_write_error,mock_old_tx_pending;
static unsigned mock_drain_delay;
static uint32_t mock_baud=115200;
#if defined(CONFIG_UN_BOOT_STREAM) || !defined(UN_NET_HOST_TEST)
static unsigned mock_us_delays;
static void ets_delay_us(unsigned us){mock_us_delays+=us;}
#endif
#ifndef CONFIG_UN_BOOT6_HOST
static unsigned mock_baud_changes;
static int uart_set_baudrate(int port,uint32_t baud){(void)port;mock_baud=baud;mock_baud_changes++;return ESP_OK;}
#endif
#ifdef CONFIG_UN_BOOT_STREAM
static unsigned mock_at_write_limit=UINT32_MAX;
#endif
static unsigned mock_baud_reads;
static bool mock_baud_error;
static int uart_get_baudrate(int port,uint32_t *baud) {
    (void)port;mock_baud_reads++;*baud=mock_baud;return mock_baud_error?-1:ESP_OK;
}
static void mock_clock_byte(void) {
    if(mock_shift_valid) {assert(out_count<sizeof(uart_out));uart_out[out_count++]=mock_shift_byte;mock_shift_valid=false;}
    if(mock_fifo_count) {mock_shift_byte=mock_fifo[0];mock_shift_valid=true;memmove(mock_fifo,mock_fifo+1,--mock_fifo_count);}
}
static void mock_drain(void) {while(mock_fifo_count || mock_shift_valid)mock_clock_byte();}
static esp_err_t uart_wait_tx_done(int port,uint32_t ticks){(void)port;(void)ticks;mock_drain();return ESP_OK;}
static unsigned mock_uart_status(void) {return mock_fifo_count<<16;}
#define UART_CONF1(port) ((port)+0x100)
#define UART_RX_TOUT_EN UINT32_C(0x80000000)
#define UART_RX_TOUT_THRHD 127U
#define UART_RX_TOUT_THRHD_S 24
static uint32_t mock_uart_conf1=UINT32_C(0x8a123456);
static unsigned mock_conf1_writes;
#define READ_PERI_REG(address) ((address)==UART_CONF1(0)?mock_uart_conf1:mock_uart_status())
#define WRITE_PERI_REG(address,value) do { \
    assert((address)==UART_CONF1(0) && mock_clock_critical_depth); \
    mock_uart_conf1=(value);mock_conf1_writes++; \
} while(0)
#define UART_STATUS(port) (port)
#define UART_TXFIFO_CNT_S 16
#define UART_TXFIFO_CNT 255
static const int esp_at_uart_port=0;
static int uart_tx_chars(int port,const char *p,unsigned n) {
    (void)port;assert(!mock_fifo_count && n<=sizeof(mock_fifo));
    if(mock_write_error)return -1;
    if(n>mock_write_limit)n=mock_write_limit;
    memcpy(mock_fifo,p,n);mock_fifo_count=n;
    if(!mock_shift_valid && n)mock_clock_byte();
    return (int)n;
}
static int gpio_config(const gpio_config_t *cfg) {assert(cfg->pin_bit_mask==1 && cfg->mode==GPIO_MODE_INPUT);return ESP_OK;}
static int gpio_set_level(int pin,int level) {assert(pin==0 && level==0);return ESP_OK;}
static int gpio_set_direction(int pin,int mode) {
    assert(pin==0 && (mode==GPIO_MODE_INPUT || mode==GPIO_MODE_OUTPUT_OD));
    if(mock_gpio_fail_direction==mode)return -1;
    mock_gpio_direction=mode;return ESP_OK;
}
static int gpio_get_level(int pin) {
    assert(pin==0);int level=mock_gpio_level && mock_gpio_direction==GPIO_MODE_INPUT;
    if(mock_pause_after_sample){mock_gpio_level=1;mock_pause_after_sample=false;}
    return level;
}
static bool esp_at_port_recv_data_notify(int32_t n,uint32_t timeout) {(void)timeout;notified+=(unsigned)n;return true;}
static int32_t at_port_read_data(uint8_t *p,int32_t n) {
    unsigned avail=in_count-in_pos;
    if(n<0 || (unsigned)n>avail)n=(int32_t)avail;
    if(p)memcpy(p,uart_in+in_pos,(unsigned)n);
    in_pos+=(unsigned)n;return n;
}
static int32_t at_port_get_data_length(void) {return (int32_t)(in_count-in_pos);}
static void (*mock_at_write_hook)(void);
static int32_t at_port_write_data(uint8_t *p,int32_t n) {
    if(mock_at_write_hook)mock_at_write_hook();
    mock_drain();
#ifdef CONFIG_UN_BOOT_STREAM
    if(n>0 && (unsigned)n>mock_at_write_limit)n=(int32_t)mock_at_write_limit;
#endif
    assert(n>=0 && out_count+(unsigned)n<=sizeof(uart_out));
    memcpy(uart_out+out_count,p,(unsigned)n);out_count+=(unsigned)n;return n;
}
#include "freertos/semphr.h"
static bool at_port_wait_write_complete(int32_t timeout) {
    (void)timeout;mock_ticks+=mock_drain_delay;mock_drain_delay=0;
    if(mock_old_tx_pending)return false;
    mock_drain();return true;
}
#define ESP_AT_RESULT_CODE_ERROR 1
#define ESP_AT_RESULT_CODE_OK 0
#define esp_at_port_write_data at_port_write_data
typedef struct {
    const char *name;
    void *test;
    uint8_t (*query)(uint8_t *);
    void *setup,*execute;
} esp_at_cmd_struct;
static bool esp_at_custom_cmd_array_regist(esp_at_cmd_struct *commands,int count){
    assert(count==2 && !strcmp(commands[0].name,"+UZFW") && !strcmp(commands[1].name,"+UNDIAG"));
    return true;
}
#include "stubs/diag_mock.h"
static uint32_t mock_rx_filter_mask;
bool un_rx_filter_set_mask(uint32_t mask){mock_rx_filter_mask=mask;return true;}
uint32_t un_rx_filter_get_mask(void){return mock_rx_filter_mask;}
#include "../firmware/un_esp.inc"
static void drain_reply(void) {
    unsigned steps=0;
    while(un_tx_used){un_flush_reply();mock_drain();assert(++steps<100);}
    mock_drain();
}
static void enter_ready(void) {
    mock_gpio_level=1;assert(un_enter());assert(un_ack_low && mock_gpio_direction==GPIO_MODE_OUTPUT_OD);
    mock_ticks+=UN_PA7_ACK_MS+portTICK_PERIOD_MS;un_service();
    assert(!un_ack_low && mock_gpio_direction==GPIO_MODE_INPUT);
    mock_ticks+=2*portTICK_PERIOD_MS;
    mock_gpio_level=0;drain_reply();
}
static uint8_t tcp_data[700];
static void *tcp_writer(void *unused) {
    (void)unused;assert(un_at_write(tcp_data,sizeof(tcp_data))==sizeof(tcp_data));return 0;
}
int main(void) {
    pthread_t writer;uint8_t read[4];unsigned i,entry_end,exit_end;
    un_platform_init();assert(!un_ready && !un_enter());
#ifdef CONFIG_UN_LAZY_CLIENT
    assert(!un_client_ready()); /* No game allocation during normal startup. */
#endif
    /* A failed sampler must not leave a mode that can never be entered. */
    mock_timer_start_result=0;un_start();assert(!un_ready && !un_enter());
    assert(!(un_session.capabilities&UN_CAP_GPIO_ENTRY));
    mock_timer_start_result=pdPASS;un_start();assert(un_ready);
    assert(un_session.capabilities&UN_CAP_GPIO_ENTRY);
    out_count=0;
    /* Literal payload is untouched outside UN mode, including escape/AT text. */
    {uint8_t plain[]={0,0x7e,'+','+','+','A','T','+','U','N',255};
     assert(un_at_write(plain,sizeof(plain))==sizeof(plain));
     assert(out_count==sizeof(plain) && !memcmp(uart_out,plain,sizeof(plain)));}
    /* AT+UN is ordinary upstream input: the extension never intercepts it.
     * This test supplies no custom-command API, so registration cannot compile. */
    {const char commands[]="AT+UN\r\nAT+UN?\r\nAT+UN=?\r\n";
     memcpy(uart_in,commands,sizeof(commands)-1);in_count=sizeof(commands)-1;in_pos=0;
     assert(un_at_available()==(int32_t)in_count);assert(un_uart_notify(in_count,0));
     assert(notified==in_count);assert(!un_enter());
     for(i=0;i<in_count;i++){assert(un_at_read(read,1)==1);assert(read[0]==commands[i]);}
     assert(!un_session.active);}
    /* Timer only queues the request; the worker performs the UART handoff. */
    mock_ticks=0;un_gpio_sample(NULL);mock_ticks=100;un_gpio_sample(NULL);
    mock_gpio_level=0;mock_ticks=101;un_gpio_sample(NULL);
    mock_gpio_level=1;mock_ticks=134;un_gpio_sample(NULL);
    assert(un_pin_requested && !un_session.active);un_pin_requested=false;
    {unsigned before=out_count,register_writes=mock_conf1_writes;
     mock_old_tx_pending=true;assert(!un_enter() && !un_session.active && mock_gpio_direction==GPIO_MODE_INPUT);
     mock_old_tx_pending=false;
     mock_gpio_fail_direction=GPIO_MODE_OUTPUT_OD;assert(!un_enter() && !un_session.active);
     mock_gpio_fail_direction=0;
     assert(mock_conf1_writes==register_writes && mock_uart_conf1==UINT32_C(0x8a123456));
     assert(un_enter());assert(un_ack_low && mock_gpio_direction==GPIO_MODE_OUTPUT_OD);
     assert(mock_uart_conf1==UINT32_C(0x81123456));
     mock_ticks+=UN_PA7_ACK_MS-1;un_service();assert(un_ack_low && out_count==before);
     mock_ticks+=1+portTICK_PERIOD_MS;un_service();assert(!un_ack_low && gpio_get_level(0));
     assert(out_count==before && un_tx_used); /* released = paused, including ENTERED */
     mock_ticks+=1000;un_service();assert(out_count==before);
     mock_gpio_level=0;drain_reply();}
    assert(un_session.active && un_session.source==2);entry_end=out_count;
    /* AT readers and notification delivery are gated; custom input remains
     * available only through the bridge's raw read path. */
    in_pos=0;in_count=4;
    assert(un_at_available()==0 && un_at_read(read,4)==0 && in_pos==0);
    {unsigned before=notified;assert(un_uart_notify(4,0) && notified==before);}
    un_session.rx.flags=1;un_session.rx.count=3;
    un_uart_overflow();assert(!un_session.rx.count && un_io_failed);
    /* Explicit reset recovery is needed after this fault; clear only in test
     * to exercise the independent normal EXIT and concurrency paths below. */
    un_io_failed=false;
    in_pos=in_count;
    for(i=0;i<sizeof(tcp_data);i++)tcp_data[i]=(uint8_t)i;
    assert(!pthread_create(&writer,0,tcp_writer,0));
    for(i=0;i<1000;i++) {
        unsigned count;
        xSemaphoreTake(un_tx_lock,portMAX_DELAY);count=un_session.count;xSemaphoreGive(un_tx_lock);
        if(count==UN_DEFERRED_BYTES)break;
        vTaskDelay(1);
    }
    assert(i<1000 && out_count==entry_end); /* No plaintext leak while active. */
    assert(!un_at_wait(0)); /* Buffered legacy output isn't physically drained. */
    xSemaphoreTake(un_rx_lock,portMAX_DELAY);xSemaphoreTake(un_tx_lock,portMAX_DELAY);
    un_tx_used=0;un_send(0x83,0,0);drain_reply();exit_end=out_count;
    un_exit_locked();
    assert(mock_uart_conf1==UINT32_C(0x8a123456) && !mock_clock_critical_depth);
    xSemaphoreGive(un_tx_lock);xSemaphoreGive(un_rx_lock);
    pthread_join(writer,0);
    assert(!un_session.active && un_session.count==0);
    assert(out_count-exit_end==sizeof(tcp_data));
    assert(!memcmp(uart_out+exit_end,tcp_data,sizeof(tcp_data)));
    assert(un_at_wait(0));
    enter_ready();assert(un_session.source==2 && un_session.generation==2);
    assert(!un_enter() && un_session.active && un_session.generation==2);
    /* Active low/high transitions are readiness, never another entry pulse. */
    mock_gpio_level=1;mock_ticks+=100;un_gpio_sample(NULL);
    mock_gpio_level=0;mock_ticks+=100;un_gpio_sample(NULL);
    mock_gpio_level=1;mock_ticks+=33;un_gpio_sample(NULL);assert(!un_pin_requested);
    mock_gpio_level=0;
    un_exit_locked();
    /* Preserve all128 thresholds with timeout enabled and disabled, including
     * values not representable through uart_set_rx_timeout(). Restoring only
     * our fields must not undo an unrelated threshold/flow-control update. */
    for(unsigned setting=0;setting<256;setting++) {
        uint32_t original=((uint32_t)setting<<24)|(UINT32_C(0x123456)^setting);
        mock_uart_conf1=original;
        enter_ready();assert(mock_uart_conf1==((original&UINT32_C(0x00ffffff))|UINT32_C(0x81000000)));
        unsigned writes=mock_conf1_writes;
        assert(!un_enter() && mock_conf1_writes==writes);
        mock_uart_conf1^=UINT32_C(0x00a500);
        un_exit_locked();
        assert(mock_uart_conf1==(original^UINT32_C(0x00a500)) && !mock_clock_critical_depth);
    }
    enter_ready(); /* Preserve this fixture's active-session handoff. */
    puts("PASS: all256 RX timeout states restore exactly; failed/repeated entry and unrelated UART fields preserved");
    puts("PASS: PA7 ACK/ownership, paused entry, busy/failure handling, unchanged AT/TCP, pending RX protection, concurrent TCP backpressure/order and active pin pulses ignored by entry detector");
    return 0;
}
