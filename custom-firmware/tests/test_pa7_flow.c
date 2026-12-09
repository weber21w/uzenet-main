/* Production service/pump, with separate hardware FIFO and shifter models.
 * These prove admissions/byte order, not physical GPIO or RTOS latency. */
#define main bridge_regressions
#include "test_bridge.c"
#undef main
static void request_bytes(uint8_t type) {
    assert(!un_tx_used);un_send(type,0,0);
    in_count=un_tx_used;in_pos=0;memcpy(uart_in,un_tx,in_count);un_tx_used=0;
}
static void enter_paused(void) {
    mock_gpio_level=1;assert(un_enter());assert(un_ack_low);
    mock_ticks+=UN_PA7_ACK_MS+portTICK_PERIOD_MS;un_service();assert(!un_ack_low);
    mock_ticks+=2*portTICK_PERIOD_MS;un_service();
    assert(!out_count && !mock_fifo_count && !mock_shift_valid && un_tx_used);
}
static unsigned pause_cases;
static void pause_boundaries(const uint8_t *expected,unsigned length) {
    unsigned tail=un_session.tx_batch+1;
    for(unsigned cut=0;cut<=length;cut++) {
        unsigned steps=0;out_count=0;un_tx_pos=0;un_tx_used=length;
        memcpy(un_tx,expected,length);mock_gpio_level=0;
        while(out_count<cut) {un_flush_reply();mock_clock_byte();assert(++steps<200);}
        unsigned before=out_count;mock_gpio_level=1;mock_drain();
        assert(out_count-before<=tail);
        unsigned paused=out_count;
        for(unsigned i=0;i<100;i++){mock_ticks+=5;un_service();mock_drain();}
        assert(out_count==paused); /* pause > parser timeout preserves response */
        mock_gpio_level=0;drain_reply();
        assert(out_count==length && !memcmp(uart_out,expected,length));pause_cases++;
    }
    /* One old byte in the shifter, empty FIFO, PAUSE immediately after READY
     * was sampled. This is the exact upper bound when length >= batch. */
    unsigned admitted=length<un_session.tx_batch?length:un_session.tx_batch;
    out_count=0;mock_shift_valid=true;mock_shift_byte=0xab;
    memcpy(un_tx,expected,length);un_tx_pos=0;un_tx_used=length;
    mock_gpio_level=0;mock_pause_after_sample=true;un_flush_reply();mock_drain();
    assert(out_count==admitted+1 && uart_out[0]==0xab && !memcmp(uart_out+1,expected,admitted));
    for(unsigned i=0;i<100;i++){un_service();mock_drain();assert(out_count==admitted+1);}
    mock_gpio_level=0;drain_reply();
    assert(out_count==length+1 && !memcmp(uart_out+1,expected,length));
}
static void run_rate(uint32_t baud,const uint8_t *escaped,unsigned length) {
    uint8_t expected[UN_ENCODED_MAX];UnRx reply={0};unsigned received=0;
    mock_drain();un_exit_locked();out_count=0;mock_baud=baud;
    unsigned reads=mock_baud_reads;enter_paused();
    assert(mock_baud_reads==reads+1);
    unsigned batch=(unsigned)(((uint64_t)baud+9999)/10000);
    if(batch>54)batch=54;
    assert(un_session.tx_batch==batch);
    /* This bound already applies to ENTERED, before a FLOW_INFO exchange. */
    unsigned pending=un_tx_used;memcpy(expected,un_tx,pending);
    pause_boundaries(expected,pending);
    out_count=0;request_bytes(UN_FLOW_INFO);un_service();drain_reply();
    for(unsigned i=0;i<out_count;i++) {unsigned n=un_receive(&reply,uart_out[i]);if(n)received=n;}
    assert(received==5 && reply.data[0]==0x84 && reply.data[1]==2 &&
        reply.data[2]==batch+1 && reply.data[3]==batch && reply.data[4]==40);
    pause_boundaries(escaped,length);
    /* Hardware may return zero/partial admissions. Preserve every byte. */
    for(unsigned limit=1;limit<=batch;limit++) {
        out_count=0;memcpy(un_tx,escaped,length);un_tx_used=length;un_tx_pos=0;
        mock_write_limit=0;un_flush_reply();assert(!out_count && !mock_fifo_count && !un_tx_pos);
        mock_write_limit=limit;drain_reply();
        assert(out_count==length && !memcmp(uart_out,escaped,length));
    }
    mock_write_limit=128;
    /* Later requests cannot overwrite a reply while paused. */
    out_count=0;mock_gpio_level=1;request_bytes(UN_CAPS);un_service();
    assert(un_tx_used && !out_count);pending=un_tx_used;memcpy(expected,un_tx,pending);
    in_pos=0;in_count=4;uart_in[0]=0x7e;uart_in[1]=UN_STATUS;
    uart_in[2]=un_crc8(0,UN_STATUS);uart_in[3]=0x7e;
    un_service();assert(!in_pos && un_tx_used==pending);
    mock_gpio_level=0;drain_reply();assert(out_count==pending && !memcmp(uart_out,expected,pending));
    un_service();drain_reply();assert(in_pos==in_count && out_count>pending);
    /* EXIT's ACK may span multiple batches at low baud. Handback waits. */
    out_count=0;mock_gpio_level=1;request_bytes(UN_EXIT);un_service();
    assert(un_exiting && un_session.active && !out_count);
    un_service();assert(un_session.active && !out_count);
    mock_gpio_level=0;
    for(unsigned step=0;un_session.active;step++) {
        assert(step<100);un_service();mock_drain();
    }
    assert(!un_exiting && mock_gpio_direction==GPIO_MODE_INPUT);
    /* Never query baud from the pump or change the batch during a session. */
    assert(mock_baud_reads==reads+1);
    printf("PASS: baud %u, batch %u, exact modeled pause limit %u bytes\n",baud,batch,batch+1);
}
int main(void) {
    uint8_t escaped[UN_ENCODED_MAX],payload[UN_PAYLOAD_MAX];unsigned length=0;
    assert(!bridge_regressions());mock_drain();un_exit_locked();out_count=0;
    /* Exhaust the formula transitions, including cap and overflow cases. */
    for(uint32_t baud=1;baud<=600000;baud++) {
        unsigned batch=(baud+9999)/10000;if(batch>54)batch=54;
        assert(UN_PA7_TX_BATCH_FOR_BAUD(baud)==batch);
        assert(UN_PA7_RX_TAIL_RESERVE(baud)==batch+1);
    }
    assert(UN_PA7_RX_TAIL_RESERVE(UINT32_MAX)==55);
    /* Build a valid maximum-size record: escaped type, payload AND CRC. */
    for(unsigned mask=0;mask<65536 && length<UN_ENCODED_MAX;mask++) {
        memset(payload,UN_DELIM,sizeof(payload));
        for(unsigned i=0;i<16;i++)if(mask&(1u<<i))payload[i]=UN_ESCAPE;
        un_tx_used=0;un_send(UN_DELIM,payload,sizeof(payload));length=un_tx_used;
    }
    assert(length==UN_ENCODED_MAX);memcpy(escaped,un_tx,length);un_tx_used=0;
    const uint32_t rates[]={1,9600,10000,10001,19200,20000,20001,38400,
        57600,57636,115200,115273,230400,230547,460800,462427,
        539999,540000,540001,921600,1000000,2000000,5000000,UINT32_MAX};
    for(unsigned i=0;i<sizeof(rates)/sizeof(rates[0]);i++)run_rate(rates[i],escaped,length);
    /* A bad rate read cannot ACK entry or seize ownership from stock AT. */
    out_count=0;mock_gpio_level=1;mock_baud_error=true;
    assert(!un_enter() && !un_session.active && !un_ack_low && mock_gpio_direction==GPIO_MODE_INPUT);
    mock_baud_error=false;mock_baud=0;assert(!un_enter() && !un_session.active && !un_ack_low);
    assert(!out_count && !un_tx_used);mock_baud=115200;
    /* Waiting for stock output must not shorten ACK through stale time. */
    mock_drain_delay=200;un_pin_requested=true;
    un_service();assert(un_ack_low && mock_ticks==un_ack_at);
    mock_ticks+=UN_PA7_ACK_MS+portTICK_PERIOD_MS;un_service();mock_gpio_level=0;
    {unsigned before=out_count;un_flush_reply();mock_drain();assert(out_count==before);
     mock_ticks+=2*portTICK_PERIOD_MS;drain_reply();}
    out_count=0;un_send(0x91,payload,sizeof(payload));mock_write_error=true;
    un_service();assert(un_io_failed && !out_count && !mock_fifo_count);
    mock_write_error=false;un_service();assert(!out_count); /* no automatic replay */
    un_exit_locked();
    /* ACK release failure stays silent; late worker/tick wrap preserves pulse. */
    mock_ticks=0xfffffff0u;mock_gpio_level=1;assert(un_enter());
    mock_ticks+=UN_PA7_ACK_MS-1;un_service();assert(un_ack_low);
    mock_ticks+=1+portTICK_PERIOD_MS;mock_gpio_fail_direction=GPIO_MODE_INPUT;un_service();
    assert(un_ack_low && un_io_failed);unsigned before=out_count;
    mock_ticks+=1000;un_service();assert(out_count==before);
    mock_gpio_fail_direction=0;un_service();assert(!un_ack_low);
    mock_gpio_level=0;un_service();assert(out_count==before);
    printf("PASS: automatic batching, %u entry/escaped pause boundaries across %u baud cases, exact races, partial writes, ordered requests, paused EXIT, invalid baud, ACK tick wrap and fail-closed errors\n",
        pause_cases,(unsigned)(sizeof(rates)/sizeof(rates[0])));
    return 0;
}
