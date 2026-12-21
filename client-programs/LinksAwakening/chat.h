/* Text and two completed banner images live in external RAM. The scanout
 * swaps only complete images; the normal HUD remains intact underneath. */
volatile u8 live_banner;
volatile u8 chat_keyboard;
static void ChatPoll(void){if(chat_keyboard)KeyboardPoll();}
u8 banner_attributes[20];
static u8 banner_build,banner_column,banner_time,banner_join,banner_err;
static u8 chat_edit,chat_length,chat_send,chat_sequence,chat_pending,chat_head,chat_offset,chat_slot;
static u8 chat_receive,chat_received,chat_ack,chat_control;
#define CHAT_TEXT 0xf010
#define CHAT_TX 0xf780
#define CHAT_EDIT 0xf800
#define CHAT_QUEUE 0xf880
#define CHAT_LIMIT 127
#define CHAT_SLOTS 8
volatile u8 chat_dropped;
static u8 ChatGlyph(u8 c){
    if(c>='a' && c<='z')c-=32;
    return c>='A' && c<='Z'?c-'A':c>='0' && c<='9'?0x70+c-'0':c==':'?0x42:c=='!'?0x3d:c=='?'?0x3c:c=='.'?0x3b:c==','?0x3a:c=='-'?0x3f:c=='\''?0x40:0x7e;
}
static void BannerBegin(void){banner_build=live_banner==0xf1?0xf4:0xf1;banner_column=0;}
static void BannerJoined(void){
    banner_join=1;
}
static void ChatReset(void){
    chat_edit=chat_length=chat_send=chat_delay=chat_ack=chat_received=chat_pending=0;
    chat_receive=255;live_banner=banner_build=banner_time=banner_join=chat_head=chat_offset=chat_dropped=0;chat_slot=255;
}
static void ChatText(u16 address,u8 count){
    /* Main-loop only: LinkFrame also runs inside SD loads and cannot borrow
       the tile cache. Show the end of the composer on the same single row. */
    memset(pixels[0],' ',20);
    if(count)SpiRamReadInto(1,address,pixels[0],count);
    SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();
}
static void ChatPage(void){
    u8 prefix=chat_offset?0:7,used=0;
    u16 address=CHAT_QUEUE+(u16)chat_head*128+chat_offset;
    memset(pixels[0],' ',20);
    if(prefix){SpiRamReadInto(1,0xf000,pixels[0],5);pixels[0][5]=':';}
    while(used<20-prefix && chat_offset+used<CHAT_LIMIT){
        u8 c=SpiRamReadU8(1,address+used);if(!c)break;
        pixels[0][prefix+used++]=c;
    }
    chat_offset+=used;
    if(chat_offset==CHAT_LIMIT || !SpiRamReadU8(1,address+used))chat_offset=255;
    SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();
}
static void ChatPacket(u8 type,u8 *p){
    if(p[0]!=(u8)link_token || p[1]!=(u8)(link_token>>8))return;
    u8 control=p[2],index=control&63,sequence=control>>6;
    if(type==7){
        if(chat_send && sequence==chat_sequence && index==chat_send-1){
            if((u16)chat_send*2>chat_length)chat_send=0;else ++chat_send;
            chat_delay=0;
        }
        return;
    }
    if((p[3] && (p[3]<32 || p[3]>126)) || (p[4] && (p[4]<32 || p[4]>126)) || (!p[3] && p[4]) || (index==63 && p[4]))return;
    if(sequence!=chat_receive){
        if(index)return;
        chat_receive=sequence;chat_received=0;
        chat_slot=chat_pending<CHAT_SLOTS?(chat_head+chat_pending)&7:255;
        if(chat_slot==255 && chat_dropped<255)++chat_dropped;
    }
    if(index>chat_received)return;
    if(index==chat_received){
        if(chat_slot!=255)SpiRamWriteFrom(1,CHAT_QUEUE+(u16)chat_slot*128+index*2,p+3,2);
        ++chat_received;
        if(!p[3] || !p[4]){
            if(chat_slot!=255)++chat_pending;
            chat_slot=255; /* duplicates ACK, but never enqueue twice */
        }
    }

    chat_ack=1;chat_control=control;link_age=0;
}
static u8 ChatTransmit(volatile u8 *p,volatile u8 *type){
    if(chat_ack){chat_ack=0;*type=7;p[2]=chat_control;p[3]=p[4]=0;}
    else if(chat_send && !chat_delay){
        *type=6;p[2]=(chat_sequence<<6)|(chat_send-1);
        p[3]=SpiRamReadU8(1,CHAT_TX+(chat_send-1)*2);
        p[4]=SpiRamReadU8(1,CHAT_TX+(chat_send-1)*2+1);chat_delay=8;
    }else return 0;
    p[0]=link_token;p[1]=link_token>>8;return 1;
}
static void ChatKey(u8 key){
    if(!link_ready || !link_named || screen!=4)return;
    if(key==13){
        if(!chat_edit){
            if(chat_send)return;
            chat_edit=1;chat_length=0;
            chat_offset=0;ChatText(CHAT_EDIT,0);
        }else{
            chat_edit=0;
            if(chat_length){
                pixels[0][0]=pixels[0][1]=0;
                SpiRamWriteFrom(1,CHAT_EDIT+chat_length,pixels[0],chat_length==127?1:2);
                SpiRamReadInto(1,CHAT_EDIT,pixels,128);SpiRamWriteFrom(1,CHAT_TX,pixels,128);
                chat_sequence=(chat_sequence+1)&3;chat_send=1;chat_delay=0;
            }
            banner_time=180;
        }
    }else if(chat_edit){
        if(key==27){chat_edit=0;live_banner=banner_build=banner_time=0;return;}
        if(key==8){if(chat_length){u8 c=' ';--chat_length;SpiRamWriteFrom(1,CHAT_EDIT+chat_length,&c,1);}}
        else if(chat_length<CHAT_LIMIT && (key==' ' || ChatGlyph(key)!=0x7e)){
            SpiRamWriteFrom(1,CHAT_EDIT+chat_length,&key,1);++chat_length;
        }else return;
        ChatText(CHAT_EDIT+(chat_length>20?chat_length-20:0),chat_length>20?20:chat_length);
    }
}
static void ChatFrame(void){
#if CHAIN_IMAGE != 3 && CHAIN_IMAGE != 4 && CHAIN_IMAGE != 5 && CHAIN_IMAGE != 6
    ChatKey(KeyboardGetKey(true));
    if(screen!=4){live_banner=0;return;}
    if(banner_join && !chat_edit){
        banner_join=0;memset(pixels[0],' ',20);SpiRamReadInto(1,0xf000,pixels[0],5);
        memcpy_P(pixels[0]+5,PSTR(" HAS JOINED"),11);
        SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();
    }else if(banner_err && !chat_edit){
        u8 e=banner_err;banner_err=0;memset(pixels[0],' ',20);
        memcpy_P(pixels[0],PSTR("UZENET ERR "),11);
        pixels[0][11]=(u8)('0'+(e/10u)%10u);pixels[0][12]=(u8)('0'+e%10u);
        SpiRamWriteFrom(1,CHAT_TEXT,pixels[0],20);BannerBegin();
    }
    if(chat_pending && !chat_edit && link_named && !banner_build && !banner_time){
        if(chat_offset==255){chat_head=(chat_head+1)&7;--chat_pending;chat_offset=0;}
        if(chat_pending)ChatPage();
    }
#else
    /* Cross-program networking is disabled; keep transition-error banners. */
    if(screen!=4){live_banner=0;return;}
#endif
    if(!banner_build){if(!chat_edit && banner_time && !--banner_time)live_banner=0;return;}
    /* One glyph per frame, before pixels[] is used by the sprite compositor. */
    u8 glyph=ChatGlyph(SpiRamReadU8(1,CHAT_TEXT+banner_column));
    SpiRamReadInto(1,0x6000+(u16)glyph*32,pixels[0],32);
    for(u8 y=0;y<8;++y)SpiRamWriteFrom(1,((u16)banner_build<<8)+(u16)y*80+banner_column*4,pixels[0]+y*4,4);
    if(++banner_column==20){live_banner=banner_build;banner_build=0;banner_time=180;}
}
