#include <avr/pgmspace.h>
#include <spiram.h>
#include <string.h>
#include "raft_dialog_render.h"
#include "raft_dialog_time.h"
#include "ui/oregon_ui.h"
#include "resource_cache.h"
#include "data/generated/runtime/runtime_blob.inc"
#include "data/generated/sd/runtime_cache.inc"

#ifdef __AVR__
extern void OregonRaftPaintGlyphRows(uint16_t address,uint16_t mask,uint8_t phase,const uint8_t *rows,uint8_t count);
#else
/* Portable reference for host verification. The release uses raft_glyph.S. */
static void OregonRaftPaintGlyphRows(uint16_t address,uint16_t mask,uint8_t phase,const uint8_t *rows,uint8_t count){
    while(count--){
        uint8_t bytes[2];SpiRamReadInto(0,address,bytes,2);uint16_t bits=(uint16_t)*rows++<<phase;
        bytes[0]=(bytes[0]&~(mask&127u))|(bits&127u);
        bytes[1]=(bytes[1]&~((mask>>7)&127u))|((bits>>7)&127u);
        SpiRamWriteFrom(0,address,bytes,2);address+=40u;
    }
}
#endif

/* MECC paints only a glyph's stored bounding rows and advance-width pixels.
 * On vertical wrap, old pixels outside that rectangle remain visible. The
 * extracted eight-row glyphs preserve their original top/height boundaries. */
static void word(uint16_t x,uint8_t y,const char *text){
    uint8_t column=x/7u,phase=x%7u;
    while(*text){
        uint8_t letter=(uint8_t)*text++,advance;
        if(letter==' '){advance=6;goto next_character;}
        uint8_t ch=letter-32u,glyph[8];
        OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_MECC_FONT_ADVANCE_OFFSET+ch,&advance,1);
        OregonCacheRead(OTCACHE_UZEBLOB_OFFSET+OTBLOB_MECC_FONT_ROWS_OFFSET+(uint16_t)ch*8u,glyph,8);
        uint8_t top=0,end=8;
        while(top<end && !glyph[top])top++;
        while(end>top && !glyph[end-1u])end--;
        uint16_t mask=((1u<<advance)-1u)<<phase;
        OregonRaftPaintGlyphRows((uint16_t)(y+top)*40u+column,mask,phase,glyph+top,end-top);
next_character:
        phase+=advance+2u;
        while(phase>=7u){phase-=7u;column++;}
    }
}

static void notify(OregonRaftDialogCallback callback,void *context,
    const OregonRaftDialogStep *step,uint8_t finished){
    if(callback)callback(step,finished,context);
}
static void rectangle_edge(uint8_t inset,uint8_t edge,uint8_t bottom){
    uint8_t left=28u+inset,right=237u-inset,top=44u-inset,end=bottom-4u+inset;
    if(!edge){
        uint8_t value;uint16_t a=(uint16_t)top*40u+4u;
        SpiRamReadInto(0,a,&value,1);value|=1u<<inset;SpiRamWriteU8(0,a,value);return;
    }
    if(edge==1u || edge==3u){
        uint8_t row[30],y=edge==1u?top:end;
        SpiRamReadInto(0,(uint16_t)y*40u+4u,row,30);
        row[0]|=(uint8_t)(0x7fu<<inset)&0x7fu;memset(row+1,127,28);
        row[29]|=(1u<<(7u-inset))-1u;
        SpiRamWriteFrom(0,(uint16_t)y*40u+4u,row,30);
    }else{
        uint8_t x=edge==2u?right:left,column=x/7u,mask=1u<<(x%7u);
        for(uint8_t y=top;y<=end;y++){
            uint8_t value;uint16_t a=(uint16_t)y*40u+column;
            SpiRamReadInto(0,a,&value,1);value|=mask;SpiRamWriteU8(0,a,value);
        }
    }
}
static uint16_t width(const char *text){
    uint16_t w=0;while(*text)w+=OregonRaftDialogAdvance(*text++)+2u;
    return w?w-2u:0;
}
static void paint_line(char *text,uint8_t y){
    uint16_t x=36;
    while(*text){
        if(*text==' '){x+=8;text++;continue;}
        char *end=text;while(*end && *end!=' ')end++;
        char saved=*end;*end=0;word(x,y,text);x+=width(text)+2u;*end=saved;text=end;
    }
}
static uint8_t line(char *text,uint8_t y,uint8_t bottom,uint8_t logical,
    OregonRaftDialogStep *step,OregonRaftDialogCallback callback,void *context){
    char *base=text,*start=text;uint16_t x=36;step->total=strlen(text)+1u;step->logical=logical;
    while(*text){
        if(*text==' '){x+=8;text++;continue;}
        char *end=text;while(*end && *end!=' ')end++;
        char saved=*end;*end=0;uint16_t w=width(text);*end=saved;
        if(x+w>229u){
            uint16_t buffered=x-36u;char *trigger=text;
            while(*trigger && buffered<=195u)buffered+=OregonRaftDialogAdvance(*trigger++)+2u;
            step->consumed=trigger-base;step->kind=RAFT_DIALOG_LINE;step->text=start;step->y=y;
            char held=*text;*text=0;
            notify(callback,context,step,0);paint_line(start,y);notify(callback,context,step,1);
            *text=held;start=text;x=36;y+=9;
        }
        if(y+8u>bottom)y=46;
        x+=w+2u;text=end;
    }
    step->consumed=step->total;step->kind=RAFT_DIALOG_LINE;step->text=start;step->y=y;
    notify(callback,context,step,0);paint_line(start,y);notify(callback,context,step,1);
    return y+9u;
}
static char *quantity(char *out,uint16_t value){
    char digits[5];uint8_t size=0;
    do{digits[size++]=(char)('0'+value%10u);value/=10u;}while(value);
    while(size)*out++=digits[--size];
    *out++=' ';return out;
}
void OregonRaftDrawLossDialogTimed(const OregonPartyState *party,uint8_t type,
    const OregonRaftLoss *loss,OregonRaftDialogCallback callback,void *context){
    uint8_t records=0;
    if(!loss->destroyed){
        for(uint8_t i=0;i<5;i++)records+=!!(loss->drowned&(1u<<i));
        for(uint8_t i=0;i<7;i++)records+=loss->items[i]!=0;
    }
    OregonRaftDialogStep step={0};step.records=records;step.kind=RAFT_DIALOG_CLEAR;
    uint8_t bottom=70u+9u*records;
    for(uint8_t y=40;y<=bottom;){
        uint8_t n=bottom-y+1u;if(n>32u)n=32u;step.y=y;step.index=y+n-40u;
        notify(callback,context,&step,0);OregonUiFillByteRect(4,y,30,n,0);notify(callback,context,&step,1);y+=n;
    }
    for(uint8_t inset=1;inset<=3;inset++)for(uint8_t edge=0;edge<5;edge++){
        step.kind=edge?RAFT_DIALOG_EDGE:RAFT_DIALOG_POINT;step.index=(inset-1u)*5u+edge;
        notify(callback,context,&step,0);rectangle_edge(inset,edge,bottom);notify(callback,context,&step,1);
    }
    char text[64];
    strcpy_P(text,OregonRaftDialogHeader(type,loss->destroyed));
    if(records)strcat_P(text,oregon_raft_loss_suffix);
    uint8_t logical=0,y=line(text,46,bottom,logical++,&step,callback,context);
    if(!loss->destroyed){
        for(uint8_t i=0;i<5;i++)if(loss->drowned&(1u<<i)){
            strcpy_P(text,oregon_raft_dialog_spaces);strcat(text,party->names[i]);strcat_P(text,oregon_raft_dialog_drowned);y=line(text,y,bottom,logical++,&step,callback,context);
        }
        for(uint8_t i=0;i<7;i++)if(loss->items[i]){
            strcpy_P(text,oregon_raft_dialog_spaces);char *out=quantity(text+3,loss->items[i]);
            strcpy_P(out,loss->items[i]==1u?oregon_raft_singular[i]:oregon_raft_plural[i]);y=line(text,y,bottom,logical++,&step,callback,context);
        }
    }
    step.kind=RAFT_DIALOG_FOOTER_CLEAR;step.text=0;notify(callback,context,&step,0);
    OregonUiFillByteRect(0,182,40,10,0);notify(callback,context,&step,1);
    strcpy_P(text,oregon_raft_footer);
    /* The source centers the advance including the final HSP, unlike the
     * generic UI width helper, which removes that final inter-character gap. */
    uint16_t x=(280u-width(text)-2u)/2u;
    step.kind=RAFT_DIALOG_FOOTER;step.text=text;step.y=184;notify(callback,context,&step,0);
    word(x,184,text);notify(callback,context,&step,1);
}

void OregonRaftDrawLossDialog(const OregonPartyState *party,uint8_t type,const OregonRaftLoss *loss){
    OregonRaftDrawLossDialogTimed(party,type,loss,0,0);
}
