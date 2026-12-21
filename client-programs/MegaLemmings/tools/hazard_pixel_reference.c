/* Isolated AVR C baseline for the former inlined sparse-pixel loop.
 * This measures the worker, not whole-frame or raster performance. */
#include <stdint.h>
typedef uint8_t u8;
typedef uint16_t u16;
void HazardPixelReference(u8 *row,u8 y,u8 phase,const u8 *rec,u8 n){
    u8 i;
    if(!row) return;
    phase&=3u;
    for(i=0;i<n;i++){
        u8 x=(u8)(rec[i*2u]&127u),fire=(u8)(rec[i*2u]&128u),len=rec[i*2u+1u],k;
        u8 off=fire?(u8)((phase+(y<<1))&7u):(u8)(((phase<<1)+y)&7u);
        u8 color=fire?((phase&1u)?8u:10u):((phase&1u)?7u:12u);
        if(x<96u && len){
            if((u16)x+len>96u) len=(u8)(96u-x);
            for(k=off;k<len;k=(u8)(k+8u)){
                u8 px=(u8)(x+k),*p=&row[px>>1],v=*p;
                u8 old=(px&1u)?(u8)(v&15u):(u8)(v>>4);
                if(old!=1u) *p=(px&1u)?(u8)((v&240u)|color):(u8)((v&15u)|(color<<4));
            }
        }
    }
}
