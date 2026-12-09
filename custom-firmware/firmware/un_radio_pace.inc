/* Only built in a separately packaged Radio pacing comparison image. */
#include "un_radio_pace.h"
static UnRadioArm un_radio_arm;
static UnRadioPace un_radio_pacer;
static volatile uint32_t un_radio_epoch;
static volatile uint8_t un_radio_partial_pending;
static uint32_t un_radio_tx_epoch;
static void un_radio_pace_connection_reset(void)
{
    /* Caller holds RX lock. TX state belongs exclusively to writer mutex. */
    un_radio_arm_reset(&un_radio_arm);++un_radio_epoch;un_radio_partial_pending=0;
}
static uint32_t un_radio_clock(void *unused){(void)unused;return (uint32_t)un_diag_time_us();}
static int un_radio_output(void *unused,const uint8_t *p,size_t n)
{
    (void)unused;
    while(n){
        int32_t done=at_port_write_data((uint8_t *)p,(int32_t)n);
        if(done<=0 || (size_t)done>n)return 0;
        p+=done;n-=(size_t)done;
    }
    return 1;
}
static int un_radio_drain(void *unused){(void)unused;return at_port_wait_write_complete(1000);}
static void un_radio_delay(void *unused,uint32_t us)
{
    (void)unused;
    const uint32_t tick_us=portTICK_PERIOD_MS*1000u;
    uint32_t start=(uint32_t)un_diag_time_us(),elapsed=0;
    /* A FreeRTOS delay may begin just before a tick. Recheck the clock so
     * the physical release never precedes the requested minimum. */
    while(elapsed<us){
        uint32_t ticks=(us-elapsed+tick_us-1u)/tick_us;
        vTaskDelay(ticks);
#ifdef UN_TEST_RADIO_ADVANCE_TICKS
        UN_TEST_RADIO_ADVANCE_TICKS(ticks);
#endif
        elapsed=(uint32_t)un_diag_time_us()-start;
    }
}
static int32_t un_radio_write(uint8_t *p,int32_t n,uint8_t enabled,uint32_t epoch)
{
    /* No RX or TX bridge locks are held here; the existing legacy-writer
     * fence keeps custom gameplay/boot ownership out until this call ends. */
    if(epoch!=un_radio_tx_epoch){un_radio_pace_reset(&un_radio_pacer);un_radio_tx_epoch=epoch;}
    if(!enabled)return at_port_write_data(p,n);
    const UnRadioPaceIO io={NULL,un_radio_clock,un_radio_output,un_radio_drain,un_radio_delay};
    return un_radio_pace_feed(&un_radio_pacer,&io,p,(size_t)n);
}
