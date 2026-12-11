#ifndef RADIO_CONTROLLER_WORK_H
#define RADIO_CONTROLLER_WORK_H

/* Mouse waits may be extended. ADPCM is limited to one packet per controller
 * transaction. Cheap PCM may complete in each bounded wait batch, including
 * its inline spectrum wrapper; both callbacks touch only PCM/SPI, never the
 * controller bus. UI/control-message dispatch stays in the main pump. */
static inline void radio_controller_work(void)
{
    service_audio_bank();
    if(bootstrap_owns_uart)return;
    for(uint8_t count=0u;count<8u;++count){
        if(!room_parser.logged_in)return;
        /* An empty frame dispatches from its length byte. Defer it as well as
         * all non-audio message completion until the normal foreground pump. */
        if(room_parser.frame_state==ROOM_WAIT_LEN && RadioUartPeek()==0)return;
        if(room_parser.frame_state==ROOM_WAIT_PAYLOAD &&
           (uint8_t)(room_parser.frame_pos+1u)>=room_parser.frame_len){
            uint8_t prefix=room_parser.frame_payload[0]==UR_MSG_AUDIO_SPECTRUM32 ? UR_AUDIO_SPECTRUM32_PREFIX : room_parser.frame_payload[0]==UR_MSG_AUDIO_SPECTRUM ? UR_AUDIO_SPECTRUM_PREFIX : 0u;
            if(room_parser.frame_tunnel!=UR_TUNNEL_RADIO ||
               room_parser.frame_len<prefix+UR_AUDIO_HEADER ||
               room_parser.frame_payload[prefix]!=UR_MSG_AUDIO)return;
            uint8_t pcm=(room_parser.frame_payload[prefix+2u]&UR_AUDIO_BITS_MASK)==8u;
#ifdef RADIO_NATIVE47
            pcm|=room_parser.frame_payload[prefix+2u]>=0x41u && room_parser.frame_payload[prefix+2u]<=0x44u;
void radio_controller_idle(void)
{
    radio_controller_work();
    /* These minimum mouse waits deliberately service audio and bounded UART
     * work. Finishing that batch is progress, even with more RX queued.
     * Publish after the work, so a genuinely stalled callback still blanks. */
    radio_frame_complete();
}

#endif
            if(controller_audio_decoded && !pcm)return;
            controller_audio_decoded=1u;
            const int16_t byte=RadioUartRead();
            if(byte>=0)ur_room_parser_feed(&room_parser,(uint8_t)byte);
            return; /* At most one completion per wait, including PCM. */
        }
        const int16_t byte = RadioUartRead();
        if(byte < 0)return;
        ur_room_parser_feed(&room_parser, (uint8_t)byte);
    }
}

void radio_controller_idle(void)
{
    radio_controller_work();
    /* These minimum mouse waits deliberately service audio and bounded UART
     * work. Finishing that batch is progress, even with more RX queued.
     * Publish after the work, so a genuinely stalled callback still blanks. */
    radio_frame_complete();
}

#endif
