#define main bridge_regression
#include "test_bridge.c"
#undef main
int main(void){
    bridge_regression();
    /* Reproduce the observed unsigned -899 us with the SDK's split read. */
    mock_clock_split=true;mock_clock_base=100000;mock_clock_ccount_us=999;
    uint32_t before=(uint32_t)esp_timer_get_time();
    mock_clock_tick_pending=true;
    assert((uint32_t)esp_timer_get_time()-before==UINT32_MAX-898);
    /* The actual firmware helper defers that interrupt until its snapshot
     * is complete; subsequent samples include the tick with no lost time. */
    mock_clock_base=100000;mock_clock_ccount_us=999;
    before=(uint32_t)un_diag_time_us();mock_clock_tick_pending=true;
    assert((uint32_t)un_diag_time_us()==before);
    assert((uint32_t)un_diag_time_us()-before==101);
    assert(!mock_clock_critical_depth && !mock_clock_tick_pending);
    /* Page 2 must use the same protected clock for an ongoing PA7 pause. */
    memset(&un_diagnostics,0,sizeof un_diagnostics);
    mock_clock_base=100000;mock_clock_ccount_us=999;
    un_diag_pause(&un_diagnostics,(uint32_t)un_diag_time_us(),1);
    mock_clock_tick_pending=true;uint8_t timing[24];
    assert(un_diag_page(2,timing) && !timing[0] && !timing[16]);
    assert(un_diag_page(2,timing) && timing[0]==101 && timing[16]==101);
    /* A 32-bit microsecond rollover is legitimate and remains supported. */
    mock_clock_base=(uint64_t)UINT32_MAX-50;mock_clock_ccount_us=0;
    before=(uint32_t)un_diag_time_us();mock_clock_ccount_us=100;
    assert((uint32_t)un_diag_time_us()-before==100);
    assert(un_diag_time_us()>UINT32_MAX);
    mock_clock_split=false;memset(&un_diagnostics,0,sizeof un_diagnostics);
    uint8_t page[24];
    assert(un_diag_page(3,page) && page[0]==(uint8_t)-63 && page[1]==6 && (page[3]&7)==7);
    wifi_event_sta_disconnected_t ev={201};un_diag_wifi(0,WIFI_EVENT,WIFI_EVENT_STA_DISCONNECTED,&ev);
    un_diag_wifi(0,WIFI_EVENT,WIFI_EVENT_STA_CONNECTED,0);
    assert(un_diag_page(3,page) && page[4]==1 && page[8]==1 && page[12]==201);
    UnDiagnostics d={0};un_diag_pause(&d,UINT32_MAX-9,1);un_diag_pause(&d,10,0);
    assert(d.pause_max==20 && d.pause_total==20);
    un_diag_service(&d,UINT32_MAX-9);un_diag_service(&d,10);assert(d.service_gap==20);
    mock_reset_reason=ESP_RST_POWERON;un_diag_init();
    un_diag_fault(0x1234);un_diag_fault(0x5678);mock_reset_reason=3;un_diag_init();
    assert(un_previous_fault==0x1234 && !un_boot_record.fault);
    un_boot_record.check^=1;un_diag_init();assert(!un_previous_fault && un_boot_record.boots==1);
    un_tx_used=un_tx_pos=0;un_exit_locked();
    /* AT+UNDIAG? is gone: the host now asks for each page in a binary frame.
     * All 11 pages answer in order with 24 bytes, and there is no twelfth. */
    out_count=0;
    for(unsigned n=0;n<=UN_DIAG_TOTAL_PAGES;n++){
        uint8_t ask=n,direct[24];UnRx rx={0};uint8_t size=0;
        int present=un_diag_page(n,direct);assert(present==(n<UN_DIAG_TOTAL_PAGES));
        un_tx_used=0;assert(un_diag_control(UN_DIAGNOSTIC,&ask,1));
        for(unsigned i=0;i<un_tx_used;i++)size=un_receive(&rx,un_tx[i])?:size;
        if(!present){assert(size==2 && rx.data[0]==UN_ERROR && rx.data[1]==n);continue;}
        assert(size==25 && rx.data[0]==UN_DIAGNOSTIC_REPLY && !memcmp(rx.data+1,direct,24));
    }
    un_tx_used=0;assert(!un_diag_control(UN_DIAGNOSTIC,0,0) && !un_tx_used && !out_count);
    assert(un_diag_page(4,page));
    unsigned stack_calls=mock_stack_queries;TaskHandle_t saved_task=un_task_handle;
    un_task_handle=NULL;assert(!un_diag_page(7,page) && mock_stack_queries==stack_calls);
    un_task_handle=saved_task;mock_stack_free=768;
    assert(un_diag_page(7,page) && mock_stack_queries==stack_calls+1);
    uint32_t stack_values[6]={0x314b5453,3072,768,0,0x80000006,0x80000007};
    for(unsigned i=0;i<6;i++)for(unsigned j=0;j<4;j++)assert(page[4*i+j]==(uint8_t)(stack_values[i]>>(8*j)));
    mock_wifi_read_error=1;assert(un_diag_page(7,page));
    for(unsigned i=16;i<24;i++)assert(!page[i]);
    mock_wifi_read_error=0;
    mock_stack_free=1024;stack_calls=mock_stack_queries;
    uint8_t echo[]={0x7e,0x7d,0,255};un_tx_used=0;
    assert(un_diag_control(UN_ECHO,echo,sizeof echo));UnRx parser={0};uint8_t got=0;
    for(unsigned i=0;i<un_tx_used;i++)got=un_receive(&parser,un_tx[i])?:got;
    assert(got==5 && parser.data[0]==UN_ECHO_REPLY && !memcmp(parser.data+1,echo,4));
    /* Observe invalid frames once at their closing delimiter, no double count. */
    uint32_t crc=un_diagnostics.crc,malformed=un_diagnostics.malformed;
    UnRx rx={0};uint8_t bad[]={0x7e,8,0,0x7e,0x7e,0x7d,0x7e};
    for(unsigned i=0;i<sizeof bad;i++)un_receive(&rx,bad[i]);
    assert(un_diagnostics.crc==crc+1 && un_diagnostics.malformed==malformed+1);
    un_uart_error(UART_FRAME_ERR);un_uart_error(UART_PARITY_ERR);un_uart_error(UART_BUFFER_FULL);
    assert(un_diagnostics.framing && un_diagnostics.parity && un_diagnostics.buffer_full);
    assert(sizeof(UnServiceProfile)==48);
    uint32_t maximum=0;un_diag_elapsed(&maximum,UINT32_MAX-9,10);assert(maximum==20);
    un_diag_elapsed(&maximum,10,19);assert(maximum==20);
    memset(&un_profile,0,sizeof un_profile);un_profile_sample();mock_heap8=8000;un_profile_sample();
    mock_heap8=12000;un_profile_sample();assert(un_profile.min_heap8==8000 && un_profile.samples==3);
    uint8_t expected[24];
    un_profile.uart=1;un_profile.boot=2;un_profile.receive=3;un_profile.schedule=4;un_profile.endpoint=5;un_profile.lock_wait=6;
    for(unsigned i=0;i<6;i++)un_diag_put32(expected+4*i,i+1);
    assert(un_diag_page(5,page) && !memcmp(expected,page,24));
    un_profile.recv_call=7;un_profile.send_call=8;un_profile.mac=9;un_profile.flush=10;
    for(unsigned i=0;i<4;i++)un_diag_put32(expected+4*i,i+7);
    un_diag_put32(expected+16,8000);un_diag_put32(expected+20,3);
    assert(un_diag_page(6,page) && !memcmp(expected,page,24));
    /* Real worker hooks with a clock advancing during its phases. */
    memset(&un_profile,0,sizeof un_profile);enter_ready();
    un_tx_used=un_tx_pos=0;in_pos=in_count=out_count=0;mock_profile_step=17;
    un_service();assert(un_profile.samples && un_profile.uart>=17 && un_profile.lock_wait>=17);
    un_send(UN_ECHO_REPLY,(uint8_t[]){42},1);un_flush_reply();assert(un_profile.flush>=17);
    mock_drain();un_exit_locked();
    UnServiceProfile saved=un_profile;un_service();assert(!memcmp(&saved,&un_profile,sizeof saved));
    mock_profile_step=mock_profile_clock=0;mock_heap8=14000;
    assert(mock_stack_queries==stack_calls); /* No stack scan on worker path. */
    /* The same fixed11-page query carries frozen teardown evidence, while
     * all NFR1 pages and packet framing remain unchanged. */
    for(unsigned i=0;i<UN_CLOSE_WORDS;i++)un_close_previous[i]=0x12340000+i;
    un_close_previous[0]=UN_CLOSE_MAGIC;
    for(unsigned n=0;n<2;n++){
        for(unsigned i=0;i<6;i++)un_diag_put32(expected+4*i,un_close_previous[6*n+i]);
        assert(un_diag_page(5+n,page) && !memcmp(expected,page,24));
    }
    memset(un_close_previous,0,sizeof un_close_previous);
    puts("PASS service profile: actual worker/flush hooks, inactive exclusion, byte heap samples, pages, max and wrap");
    puts("PASS diagnostics: reset/breadcrumb checksum, Wi-Fi events, encoded pages, echo, CRC/malformed/UART counters atomic clock snapshots and microsecond rollover");
}
