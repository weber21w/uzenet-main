/* Stock AT command mode only; does not intercept transparent/game bytes. */
#include "un_rx_filter.h"
static uint8_t un_setup_rx_filter(uint8_t count)
{
    uint8_t *text;
    uint16_t mask;
    if(count!=1 || esp_at_get_para_as_str(0,&text)!=ESP_AT_PARA_PARSE_RESULT_OK || !text)
        return ESP_AT_RESULT_CODE_ERROR;
    unsigned length=0;
    while(length<5u && text[length])++length;
    if(!un_rx_filter_parse_hex(text,length,&mask) || !un_rx_filter_set_mask(mask))
        return ESP_AT_RESULT_CODE_ERROR;
    return ESP_AT_RESULT_CODE_OK;
}
static uint8_t un_query_rx_filter(uint8_t *command)
{
    (void)command;
    char reply[10];
    int n=snprintf(reply,sizeof reply,"+F:%04lX\r\n",(unsigned long)un_rx_filter_get_mask());
    esp_at_port_write_data((uint8_t *)reply,n);
    return ESP_AT_RESULT_CODE_OK;
}
static uint8_t un_test_rx_filter(uint8_t *command)
{
    (void)command;
    char reply[10];
    int n=snprintf(reply,sizeof reply,"+F:%04lX\r\n",(unsigned long)UN_RX_FILTER_SUPPORTED);
    esp_at_port_write_data((uint8_t *)reply,n);
    return ESP_AT_RESULT_CODE_OK;
}
static uint8_t un_query_rx_filter_stats(uint8_t *command)
{
    (void)command;
    UnRxFilterStats s;
    un_rx_filter_get_stats(&s);
    char reply[176];
    int n=snprintf(reply,sizeof reply,"+FD:%04lX,%04lX,%lu,%lu,%lu,%lu,%lu,%lu\r\n",
        (unsigned long)un_rx_filter_get_mask(),(unsigned long)UN_RX_FILTER_SUPPORTED,
        (unsigned long)s.group_packets,(unsigned long)s.broadcast_packets,
        (unsigned long)s.multicast_packets,(unsigned long)s.dropped_packets,
        (unsigned long)s.protected_packets,(unsigned long)s.unclassified_packets);
    if(n<0 || (unsigned)n>=sizeof reply)return ESP_AT_RESULT_CODE_ERROR;
    esp_at_port_write_data((uint8_t *)reply,n);
    for(unsigned i=0;i<UN_RX_FILTER_CLASSES;++i){
        n=snprintf(reply,sizeof reply,"+FCLASS:%u,%lu,%lu\r\n",i+1u,
            (unsigned long)s.class_seen[i],(unsigned long)s.class_dropped[i]);
        if(n<0 || (unsigned)n>=sizeof reply)return ESP_AT_RESULT_CODE_ERROR;
        esp_at_port_write_data((uint8_t *)reply,n);
    }
    return ESP_AT_RESULT_CODE_OK;
}
