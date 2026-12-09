/* Run the actual full relay+BL6 bridge regression with on-demand client RAM. */
#include <stddef.h>
#include <stdlib.h>
#define CONFIG_UN_LAZY_CLIENT 1
static void *lazy_calloc(size_t,size_t);
static void lazy_free(void *);
static void lazy_trial(void);
#define UN_CLIENT_CALLOC lazy_calloc
#define UN_CLIENT_FREE lazy_free
#define UN_CLIENT_TEST_HOOK lazy_trial
#include "test_net_boot_bridge.c"

static unsigned lazy_allocations,lazy_frees,lazy_attempts;
static int lazy_fail;
static void *lazy_allocation;
static void *lazy_calloc(size_t count,size_t size){
    assert(count==1 && size==sizeof(UrClient) && !lazy_allocation);
    ++lazy_attempts;
    if(lazy_fail)return NULL;
    lazy_allocation=calloc(count,size);assert(lazy_allocation);++lazy_allocations;
    return lazy_allocation;
}
static void lazy_free(void *pointer){
    assert(pointer==lazy_allocation && !un_session.active && un_socket<0);
    assert(!un_capture && !un_ticket_pending && !un_control_used && !un_inject_count);
    for(size_t i=0;i<sizeof(UrClient);i++)assert(!((const unsigned char *)pointer)[i]);
    free(pointer);lazy_allocation=NULL;++lazy_frees;
}
static void lazy_trial(void){
    assert(un_client_ready());uc_reset(&un_client);
    un_net_poll();assert(!un_client_ready() && !lazy_allocation);
    unsigned attempts=lazy_attempts,allocations=lazy_allocations;
    un_at_status(1);mock_baud=447443;mock_gpio_level=1;
    out_count=in_count=in_pos=un_tx_used=un_tx_pos=0;
    for(unsigned i=0;i<100;++i)un_service();
    assert(lazy_attempts==attempts); /* No idle worker allocation. */
    uint8_t plain[]={0,0x7e,'+','+','+',255};
    assert(un_at_write(plain,sizeof plain)==sizeof plain && out_count==sizeof plain);
    assert(!memcmp(uart_out,plain,sizeof plain) && lazy_attempts==attempts);
    memcpy(uart_in,plain,sizeof plain);in_count=sizeof plain;
    assert(!un_enter() && lazy_attempts==attempts); /* Pending stock bytes. */
    uint8_t got[sizeof plain];assert(un_at_read(got,sizeof got)==sizeof got);
    assert(!memcmp(got,plain,sizeof plain));
    lazy_fail=1;unsigned writes=mock_conf1_writes;
    assert(!un_enter() && !un_client_ready() && !un_session.active);
    assert(mock_gpio_direction==GPIO_MODE_INPUT && mock_conf1_writes==writes);
    assert(lazy_attempts==attempts+1 && lazy_allocations==allocations);
    lazy_fail=0;out_count=0;enter_ready();
    assert(un_client_ready() && lazy_allocations==allocations+1);
    uc_note_failure(&un_client,1,7,0);memset(un_client.key,0xa5,sizeof un_client.key);
    un_client.state=UC_TICKET;un_capture=un_ticket_pending=true;
    memcpy(un_control,"UN",2);un_control_used=2;
    un_tx_used=un_tx_pos=0;un_exit_locked();
    unsigned frees=lazy_frees;un_net_poll();
    assert(un_client_ready() && lazy_frees==frees);
    uint8_t close_byte;assert(un_at_read(&close_byte,1)==1 && close_byte==UR_CLOSE);
    un_net_poll();assert(un_client_ready());
    assert(un_at_write((uint8_t *)"C",1)==1);un_net_poll();assert(un_client_ready());
    assert(un_at_write((uint8_t *)"X",1)==1);un_net_poll();
    assert(!un_client_ready() && lazy_frees==frees+1);
    enter_ready();assert(un_client.failure.source==1 && un_client.failure.reason==7);
    for(unsigned i=0;i<sizeof un_client.key;i++)assert(!un_client.key[i]);
    endpoint_cmd(UE_LAST_FAILURE,(uint8_t[]){1},1);assert(!un_client.failure.source);
    un_tx_used=un_tx_pos=0;un_exit_locked();un_net_poll();assert(!un_client_ready());
    enter_ready();assert(!un_client.failure.source);
    un_tx_used=un_tx_pos=0;un_exit_locked();un_net_poll();assert(!un_client_ready());
    assert(lazy_allocations==lazy_frees && !lazy_allocation);
    in_count=in_pos=out_count=0;un_at_status(0);mock_baud=115200;
    puts("PASS lazy client: idle passthrough without allocation, failed entry preserves pins/bytes, CLOSE fence lifetime, zeroed release, failure retention/clear and re-entry");
}
