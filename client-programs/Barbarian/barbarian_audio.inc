/* Two foreground ADPCM2 decoders feed a scanline-rate PCM FIFO. The interrupt
 * never touches SPI; Mode 748 retains exclusive access during active video. */
#include <util/atomic.h>
static void BarbarianAudioBusWait(void){
    extern volatile u8 sync_phase,sync_pulse;
    while((m74_config&M74_CFG_ENABLE) && sync_phase &&
          sync_pulse>=252U-BARB_M748_RENDER_START-BARB_M748_RENDER_LINES &&
          sync_pulse<=252U-BARB_M748_RENDER_START+4U);
}
static void BarbarianAudioResetDecoder(BarbAudioVoice *v){
    v->position=v->start;v->used=v->count=v->bits=0;
    v->accumulator=128;v->slope=2;v->up=v->down=v->neutral=0;
}
static u8 BarbarianAudioSample(BarbAudioVoice *v){
    if(!v->active)return 128;
    if(!v->bits){
        if(v->used==v->count){
            if(v->position==v->end){
                if(v->loop)BarbarianAudioResetDecoder(v);
                else{v->active=0;return 128;}
            }
            u16 left=v->end-v->position;
            v->count=left>16?16:(u8)left;v->used=0;
            BarbarianAudioBusWait();
            BarbarianSpiReadBytes(BARB_SPIROFF_SFX_DATA+v->position,v->cache,v->count);
            v->position+=v->count;
        }
        v->packed=v->cache[v->used++];v->bits=4;
    }
    /* Match dconvert transform 6, including unsigned accumulator wrapping and
     * the original order of neutral decay and precedent slope adjustment. */
    for(u8 step=0;step<2;step++){
        u8 delta=step?v->slope/2:v->slope;
        if(v->packed&(step?1:2)){
            v->accumulator+=delta;v->up++;v->down=0;
        }else{v->accumulator-=delta;v->down++;v->up=0;}
    }
    if(++v->neutral==4){
        v->neutral=v->up=v->down=0;if(v->slope>2)v->slope--;
    }
    if(v->up==2||v->down==2){
        v->neutral=v->up=v->down=0;if(v->slope<16)v->slope++;
    }
    v->packed>>=2;v->bits--;
    return v->accumulator;
}
static void BarbarianAudioRefill(void){
    if(barbAudioBusy||!barbAudioLoaded)return;
    if(!barbAudioVoice[0].active&&!barbAudioVoice[1].active)return;
    barbAudioBusy=1;
    for(u8 quota=0;quota<48;quota++){
        u8 head=barbPcmHead;
        if((u8)(head-barbPcmTail)>=224)break;
        s16 sample=(s16)BarbarianAudioSample(&barbAudioVoice[0])+
                   BarbarianAudioSample(&barbAudioVoice[1]);
        barbPcmBuffer[head]=(u8)(sample/2);
        __asm__ __volatile__("" ::: "memory");
        barbPcmHead=head+1;
    }
    barbAudioBusy=0;
}
static u8 BarbarianSfxPriority(u8 sfx){
    if(sfx==BARB_SFX_DECAPITATED||sfx==BARB_SFX_DEATHFALL||sfx==BARB_SFX_FIRE)return 5;
    if(sfx==BARB_SFX_PREPARE||sfx==BARB_SFX_LAUGH)return 2;
    switch(sfx){
    case BARB_SFX_HIT1:case BARB_SFX_HIT2:case BARB_SFX_HIT3:
    case BARB_SFX_HEADHIT:case BARB_SFX_FOOTCUT:return 4;
    case BARB_SFX_BLOCK1:case BARB_SFX_BLOCK2:case BARB_SFX_BLOCK3:
    case BARB_SFX_GUARD:return 3;
    default:return 1;
    }
}
static void BarbarianMixPlayChannel(s8 channel,u8 sfx,s8 loops){
#if BARB_NET
    if(barbNetReplaying)return;
#endif
    if(!barbAudioLoaded||sfx>=BARB_SFX_COUNT)return;
    u8 slot=255,priority=BarbarianSfxPriority(sfx);
    for(u8 i=0;i<2;i++)if(barbAudioVoice[i].active&&channel>=0&&barbAudioVoice[i].channel==channel)slot=i;
    if(slot==255)for(u8 i=0;i<2;i++)if(!barbAudioVoice[i].active){slot=i;break;}
    if(slot==255){
        slot=barbAudioVoice[0].priority<=barbAudioVoice[1].priority?0:1;
        if(priority<barbAudioVoice[slot].priority)return;
    }
    BarbAudioVoice *v=&barbAudioVoice[slot];
    /* dconvert's flash directory stores end offsets, followed by lengths. */
    v->end=pgm_read_dword(&sfx_dir[(u16)sfx*2]);
    v->start=v->end-pgm_read_dword(&sfx_dir[(u16)sfx*2+1]);
    v->channel=channel;v->priority=priority;v->loop=loops<0;
    BarbarianAudioResetDecoder(v);v->active=1;
}
static void BarbarianMixHaltChannel(s8 channel){
#if BARB_NET
    if(barbNetReplaying)return;
#endif
    for(u8 i=0;i<2;i++)if(channel<0||barbAudioVoice[i].channel==channel)barbAudioVoice[i].active=0;
    if(channel<0){ATOMIC_BLOCK(ATOMIC_RESTORESTATE){barbPcmHead=barbPcmTail;}}
}
void PlaySfx(u8 s){BarbarianMixPlayChannel(-1,s,0);}
static void BarbarianAudioServiceEarly(void){BarbarianAudioRefill();}
static void BarbarianAudioLoad(void){
    if(!barbUzeFirstSector)return;
    u32 remaining=BARB_AUDIO_DATA_BYTES,address=BARB_SPIROFF_SFX_DATA;
    u8 wasEnabled=BarbarianVideoDisableForBulkSpi();
    BarbarianSdStart(SDOFF_SFX_DATA);
    while(remaining){
        u8 count=remaining>BARB_FB_ROW_BYTES?BARB_FB_ROW_BYTES:(u8)remaining;
        for(u8 i=0;i<count;i++)barbLineBuf[i]=BarbarianSdReadU8();
        BarbarianSpiWriteBytes(address,barbLineBuf,count);address+=count;remaining-=count;
    }
    barbAudioLoaded=1;
    BarbarianVideoRestoreAfterBulkSpi(wasEnabled);
}
