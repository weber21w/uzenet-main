/* Exact 239-block delta against the selected immutable level. Only the
 * redrawable panorama is borrowed: 30,592 baseline + <=32,528 stream bytes.
 * Work buffers live below the network metadata in the inactive renderer. */
extern u8 s240_workspace[];
extern u16 BlockCrc(u16 crc,const void *data,u16 size);
static void JoinStreamRead(u16 at,void *data,u8 size){
    if(size){u32 address=NET_STREAM+at;s240_busy=1;SpiRamReadInto(address>>16,address,data,size);s240_busy=0;}
}
static void JoinStreamWrite(u16 at,void *data,u8 size){
    if(size){u32 address=NET_STREAM+at;s240_busy=1;SpiRamWriteFrom(address>>16,address,data,size);s240_busy=0;}
}
static u8 JoinBaseline(void){
    if(!LinkBaseline())return 0;
    u8 *buffer=s240_workspace+41;
    for(u8 block=0;block<239;++block){
        u16 offset=(u16)block*128;
        if(block<237){
            /* Compact-file addresses of the three mutable runs. The native
             * fixture checks every byte against StateAddress's full mapping. */
            u16 source=offset+(block<60?20512U:block<93?20544U:20864U);
            SpiRamReadInto(0,source,buffer,128);
        }else memset(buffer,0,128);
        SpiRamWriteFrom(0,NET_BASE+offset,buffer,128);
    }
    return 1;
}
/* Changed 32-byte chunks: u16 snapshot offset followed by 32 literal bytes.
 * End marker 0xffff, then zero padding to a UART record. The worst case is
 * 956 records + header/terminator = 32,528 bytes, still within the panorama.
 * This avoids a second byte-run codec in the 60K executable. */
#if defined(__AVR__) && !GAUNTLET_C_REFERENCE
extern u16 JoinCodec(u8 load);
static void JoinStreamRead(u16,void *,u8) __attribute__((used));
static void JoinStreamWrite(u16,void *,u8) __attribute__((used));
asm(".global JoinStreamRead,JoinStreamWrite");
#else
static u16 JoinNext(u16 at){
    u16 next;JoinStreamRead(at,&next,2);return next;
}
static u16 JoinCodec(u8 load){
    u8 *state=s240_workspace+41,*base=state+128;
    u16 at=16,crc=65535,next=65535;
    if(load){next=JoinNext(at);at+=2;}
    for(u16 offset=0;offset<30592;offset+=32){
        u32 address=StateAddress(offset+16);
        SpiRamReadInto(0,NET_BASE+offset,base,32);
        if(load){
            if(next<offset)return 0;
            if(next==offset){
                if(at+34>gn_size)return 0;
                JoinStreamRead(at,base,32);at+=32;
                next=JoinNext(at);at+=2;
            }
            crc=BlockCrc(crc,base,32);
            SpiRamWriteFrom(address>>16,address,base,32);
        }else{
            SpiRamReadInto(address>>16,address,state,32);
            crc=BlockCrc(crc,state,32);
            if(!memcmp(state,base,32))continue;
            *(u16 *)(void *)base=offset;
            JoinStreamWrite(at,base,2);at+=2;
            JoinStreamWrite(at,state,32);at+=32;
        }
    }
    if(load)return next==65535&&crc==gn_crc&&gn_size-at<16;
    memset(state,0,32);state[0]=state[1]=255;
    u16 size=(at+17)&~15U;
    JoinStreamWrite(at,state,size-at);
    memcpy_P(state,state_magic,4);state[4]=gauntlet_level;
    state[5]=gauntlet_asset_crc;state[6]=gauntlet_asset_crc>>8;
    state[7]=size;state[8]=size>>8;state[9]=crc;state[10]=crc>>8;
    JoinStreamWrite(0,state,16);
    return size;
}

#endif
