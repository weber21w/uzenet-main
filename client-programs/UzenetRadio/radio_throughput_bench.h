/* Raw local serial replay only. No Wi-Fi, certificate, server login, flash
 * service or account action. Real renderer, UART, codec, SPI and PCM mixer. */
static void radio_throughput_bench(void)
{
    reset_runtime_workspace();
    SetUserPostVsyncCallback(&radio_vsync_keyboard_poll);
    if(!radio_spi_initialize_128k())for(;;){}
    button_cache_clear();jitter_reset();
    set_station_text((const uint8_t *)"THROUGHPUT TEST",15u);
    set_status_P(PSTR("LOCAL UART REPLAY"));
    set_metadata_text((const uint8_t *)"NO NETWORK CONNECTION",21u);
    /* Seed one second of valid encoded reserve. The real FIFO/CRC reader
     * must be exercised before serial replay begins. */
    uint8_t seed[37]={'A',240u,0x41u,128u,2u};
    memset(seed+5u,0xaau,30u);
    uint16_t crc=ur_audio47_crc(seed,35u);seed[35]=(uint8_t)crc;seed[36]=(uint8_t)(crc>>8);
    for(uint8_t n=0u;n<200u;++n)(void)radio_encoded_store(seed,sizeof seed);
    playback_started=1u;current_bits=received_bits=1u;
    audio_gain=audio_gain_target=RADIO_GAIN_MAX;
    last_safe_bank=audio_ring_epoch=0xffu;
    room_parser.logged_in=1u;bootstrap_owns_uart=0u;streaming_requested=1u;
    draw_ui();refresh_ui();
    UzenetPlatformUartReopen(RADIO_LIVE_BAUD);
    radio_bench_ready=1u;
    uint8_t last_frame=GetVsyncCounter();
    __asm__ __volatile__(".global radio_throughput_ready\nradio_throughput_ready:");
    for(;;){
        if(radio_bench_stall_frames){
            uint8_t started=GetVsyncCounter();
            while((uint8_t)(GetVsyncCounter()-started)<radio_bench_stall_frames)
                service_audio_bank();
            radio_bench_stall_frames=0u;
        }
        pump_uart();service_audio_bank();(void)radio_input_buttons();
        uint8_t now=GetVsyncCounter();
        if((uint8_t)(now-last_frame)>=RADIO_UI_FRAMES){
            last_frame=now;if(!radio_bench_static_ui)refresh_ui();
        }
    }
}
