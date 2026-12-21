/* Original Decode from audio/game_audio.c. */
static void EffectDecodeReference(const u8 **cursor,u8 *wait,u8 *state,u8 channels){
    const u8 *p=*cursor;
    *wait=EffectByte(p++);u8 mask=EffectByte(p++);
    for(u8 c=0;c<4;++c,mask>>=1,channels>>=1)if(mask&1){
        if(channels&1){
            u8 *dst=state+(c==3?4:0);
            for(u8 i=0;i<4;++i)dst[i]=EffectByte(p+i);
        }
        p+=4;
    }
    *cursor=p;
}
