/* Ordered line operations, queued in external SPI RAM. The interrupt uses a
 * 512-byte paired-page RX ring and two fixed 32-clock receive slots. */
#include <stdint.h>
#include <string.h>
#include "stream.h"
#include "memory.h"
#include "../uos_spi.h"
#include "../cursor.h"
#include "../gfx/uos_gfx.h"
#define STRIDE 62u
#define HEIGHT 160u
#define SLOT 82u
enum { RAW=0,RLE=1,FILL=2,COPY=3,TEXT=4 };
uint16_t uos_stream_received,uos_stream_applied;
uint8_t uos_stream_slots;
uint8_t uos_stream_error;
uint16_t uos_stream_bad_seq;
static uint32_t queue_base;
static uint16_t frame_base;
static uint8_t damage_top=160,damage_bottom;
static void damage(uint8_t y){if(y<damage_top)damage_top=y;if(y>damage_bottom)damage_bottom=y;}
uint8_t UosStreamDamage(uint8_t *top,uint8_t *bottom){
    if(damage_top==160)return 0;
    *top=damage_top;*bottom=damage_bottom;damage_top=160;damage_bottom=0;return 1;
}
void UosStreamSetBase(uint16_t base){frame_base=base;}
static uint8_t current[80],line[62],length,position;
static uint8_t sx,sy,dx,dy,width,rows,copy_y,reverse;
static uint8_t text_mode,text_start,text_colors;
static uint16_t get16(const uint8_t *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t slot_addr(uint16_t seq){return queue_base+(uint16_t)(seq&(uos_stream_slots-1u))*SLOT;}
void UosStreamReset(void){uos_stream_received=uos_stream_applied=0;length=position=rows=0;damage_top=160;damage_bottom=0;}
uint8_t UosStreamInit(void){
    uos_stream_slots=uos_memory.banks>=64?128:64;
    queue_base=UosMemoryAlloc((uint16_t)uos_stream_slots*SLOT);
    UosStreamReset();return queue_base!=0;
}
void UosStreamPoll(uint8_t *p){
    uint16_t ack=uos_stream_applied;
    p[0]=(uint8_t)ack;p[1]=(uint8_t)(ack>>8);
    p[2]=uos_stream_slots; /* p[3] is the viewport set by DesktopStreamPoll. */
}
static uint8_t valid(const uint8_t *p,uint8_t n){
    uint8_t i=8,op,y,x,count,end,decoded,token,k;
    if(n<=8 || n>80)return 0;
    while(i<n){
        op=p[i++];
        if(op==TEXT){
            if((uint16_t)i+4u>n)return 0;
            y=p[i++];x=p[i++];token=p[i++];count=p[i++];
            if(y>=20 || !count || (uint16_t)x+count>31 || token>15 || (uint16_t)i+count>n)return 0;
            for(k=0;k<count;k++)if(p[i+k]<32 || p[i+k]>126)return 0;
            i+=count;continue;
        }
        if(op==COPY){
            if((uint16_t)i+6u>n)return 0;
            if(!p[i+4] || !p[i+5] || (uint16_t)p[i]+p[i+4]>STRIDE ||
               (uint16_t)p[i+2]+p[i+4]>STRIDE || (uint16_t)p[i+1]+p[i+5]>HEIGHT ||
               (uint16_t)p[i+3]+p[i+5]>HEIGHT)return 0;
            i+=6;continue;
        }
        if(op>FILL || (uint16_t)i+3u>n)return 0;
        y=p[i++];x=p[i++];count=p[i++];
        if(y>=HEIGHT || !count || (uint16_t)x+count>STRIDE)return 0;
        if(op==RAW){if((uint16_t)i+count>n)return 0;i+=count;}
        else if(op==FILL){if(i>=n)return 0;++i;}
        else{
            if(i>=n)return 0;
            k=p[i++];if(!k || (uint16_t)i+k>n)return 0;end=i+k;decoded=0;
            while(i<end){
                token=p[i++];k=(token&127u)+1u;
                if((uint16_t)decoded+k>count)return 0;
                decoded+=k;
                if(token&128u){if(i>=end)return 0;++i;}
                else{if((uint16_t)i+k>end)return 0;i+=k;}
            }
            if(decoded!=count)return 0;
        }
    }
    return i==n;
}
uint8_t UosStreamReceive(const uint8_t *p,uint8_t n){
    uint16_t seq=get16(p+2);uint32_t addr;
    if(!valid(p,n)){uos_stream_error=1;return 0;}
    if(seq!=(uint16_t)(uos_stream_received+1u)){
        /* Only already received sequences can be duplicate retransmissions. */
        if((uint16_t)(uos_stream_received-seq)<uos_stream_slots)return 1;
        uos_stream_error=2;uos_stream_bad_seq=seq;return 0;
    }
    if((uint16_t)(seq-uos_stream_applied)>uos_stream_slots){uos_stream_error=3;return 0;}
    addr=slot_addr(seq);
    if(!UosMemoryWrite(addr,p,n) || !UosMemoryWrite(addr+80,&n,1))return 0;
    uos_stream_received=seq;return 1;
}
void UosStreamService(void){
    uint16_t budget=300,addr,src;uint8_t op,y,x,n,token,k,out,end;
    if((!length && uos_stream_received==uos_stream_applied) || !UosSpiCanStart())return;
    UosCursorHide();
    /* Bounded work between UART drains, including long COPY rectangles. */
    while(budget>=150 && !uos_spi_video_request && !uos_spi_video_active){
        if(!length){
            uint32_t q=slot_addr(uos_stream_applied+1u);
            if(budget<232)break; /* Queue read plus a maximum COPY row. */
            if(uos_stream_received==uos_stream_applied)break;
            UosMemoryRead(q,current,80);UosMemoryRead(q+80,&length,1);position=8;budget-=82;
        }
        if(!rows && current[position]==TEXT){
            ++position;sy=current[position++]*8u;dx=current[position++]*2u;
            text_colors=current[position++];width=current[position++]*2u;
            text_start=position;position+=width/2u;rows=8;copy_y=0;text_mode=1;
        }else if(!rows && current[position]==COPY){
            ++position;sx=current[position++];sy=current[position++];dx=current[position++];dy=current[position++];
            width=current[position++];rows=current[position++];reverse=dy>sy;copy_y=reverse?rows-1u:0;text_mode=0;
        }
        if(rows && text_mode){
            uint8_t cell,gx,glyph[5],color,px,shift;
            memset(line,((text_colors>>2)&3u)*0x55u,width);
            for(cell=0;cell<width/2u;cell++){
                UosGfxGlyph((char)current[text_start+cell],glyph);
                for(gx=0;gx<5;gx++)if(glyph[gx]&(1u<<copy_y)){
                    px=cell*8u+gx+1u;shift=(3u-(px&3u))*2u;color=text_colors&3u;
                    line[px>>2]=(line[px>>2]&~(3u<<shift))|(color<<shift);
                }
            }
            UosSpiWrite(0,frame_base+(uint16_t)(sy+copy_y)*STRIDE+dx,line,width);
            damage(sy+copy_y);
            ++copy_y;--rows;budget-=width+8u;
        }else if(rows){
            src=(uint16_t)(sy+copy_y)*STRIDE+sx;addr=(uint16_t)(dy+copy_y)*STRIDE+dx;
            UosSpiRead(0,frame_base+src,line,width);UosSpiWrite(0,frame_base+addr,line,width);budget-=2u*width+12u;
            damage(dy+copy_y);
            if(reverse)--copy_y;else ++copy_y;
            --rows;
        }else{
            op=current[position++];y=current[position++];x=current[position++];n=current[position++];
            if(op==RAW){memcpy(line,current+position,n);position+=n;}
            else if(op==FILL)memset(line,current[position++],n);
            else{
                end=position+1u+current[position];++position;out=0;
                while(position<end){
                    token=current[position++];k=(token&127u)+1u;
                    if(token&128u){memset(line+out,current[position++],k);out+=k;}
                    else{memcpy(line+out,current+position,k);out+=k;position+=k;}
                }
            }
            UosSpiWrite(0,frame_base+(uint16_t)y*STRIDE+x,line,n);budget-=n+8u;
            damage(y);
        }
        if(position==length && !rows){++uos_stream_applied;length=0;}
    }
    UosCursorShow();
}
