/* Reuse the SDK mocks; execute the separate follow-up sequence, not the
 * original sequence's main. Packet-level SACK behavior has its own fixture. */
#define CONFIG_UN_NETWORK_BENCH_SACK_HT 1
#define WIFI_PROTOCOL_11N 4
#define main original_sequence_main
#include "test_network_bench.c"
#undef main
int main(void){
 const unsigned order[]={UN_NB_BASELINE,UN_NB_HT20,UN_NB_BG,UN_NB_QOS,UN_NB_AMPDU};
 boot(ESP_RST_POWERON);
 for(unsigned i=0;i<5;i++){
  assert(un_nb.profile==order[i]);wifi_init_config_t cfg={0};cfg.rx_pkt_num=7;un_network_bench_config(&cfg);
  assert(cfg.qos_enable==(i>=2));assert(cfg.ampdu_rx_enable==(i==4));assert(cfg.rx_pkt_num==(i?4:7));
  mock_protocol=i==2?7:3;int calls=protocol_calls;
  un_nb_wifi(WIFI_EVENT_STA_START);un_nb_apply();
  assert(mock_protocol==(i>=3?7:3));
  assert(protocol_calls==calls+(i>=2));
  un_nb_uart_end(ticks,100);tick(300000);
  assert(un_nb_rtc[2].profile==order[i]&&(un_nb_rtc[2].flags&1));
  boot(2);
 }
 assert(un_nb.profile==UN_NB_COUNT);wifi_init_config_t hold={0};un_network_bench_config(&hold);assert(!hold.qos_enable&&!hold.ampdu_rx_enable);
 /* Initialization failures advance through the same bounded follow-up order. */
 boot(ESP_RST_POWERON);
 for(unsigned i=0;i<5;i++){
  assert(un_nb.profile==order[i]);for(unsigned n=0;n<7;n++)boot(2);
  assert(un_nb_rtc[2].profile==order[i]&&(un_nb_rtc[2].flags&32));
 }
 assert(un_nb.profile==UN_NB_COUNT);uint8_t page[24];assert(un_nb_page(5,page)&&page[4]==UN_NB_AMPDU);
 assert(un_nb_uart_amount(500)==500);puts("PASS: SACK baseline -> RX4 -> QoS/BG/RX4 -> QoS/N/RX4 -> QoS/AMPDU/N/RX4 -> baseline hold; unchanged volatile settings, boot failure bounds and RTC results");
}
