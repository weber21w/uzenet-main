#include "raft_s24.h"
#include <string.h>
#include "raft_progress_time.h"
#include "raft_dialog_time.h"
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#ifndef pgm_read_byte
#define pgm_read_byte(p) (*(const uint8_t *)(p))
#endif
#ifndef pgm_read_dword
#define pgm_read_dword(p) (*(const uint32_t *)(p))
#endif
#endif
#include "data/generated/raft/progress_coefficients.inc"
static int32_t weight(const int32_t *table,uint8_t i){return (int32_t)pgm_read_dword(table+i);}
static int32_t text_weight(uint8_t i){return OregonRaftReadS24(raft_progress_text+i);}
static uint32_t predict(const int32_t *table,const uint16_t *values,uint8_t count){
    int32_t sum=0;for(uint8_t i=0;i<count;i++)sum+=weight(table,i)*values[i];
    return (uint32_t)((sum+128)/256);
}
void OregonRaftProgressReset(OregonRaftProgressTime *state,uint8_t variables,uint8_t records){
    memset(state,0,sizeof(*state));state->variables=variables;state->records=records;
}
uint8_t OregonRaftProgressGlyphRows(const char *text){
    uint8_t rows=0;while(*text)rows+=pgm_read_byte(raft_progress_height+(uint8_t)*text++-32u);
    return rows;
}
uint32_t OregonRaftProgressEstimate(OregonRaftProgressTime *s,const OregonRaftDialogStep *step){
    uint8_t v=s->variables,z=s->records;
    uint16_t border[5]={1,v,z,(uint16_t)v*z,(uint16_t)z*z};uint32_t cycles;
    if(step->kind==RAFT_DIALOG_CLEAR){
        uint32_t start=predict(raft_progress_clear_start,border,5),end=predict(raft_progress_border[0],border,5);
        cycles=start+(end-start)*step->index/(31u+9u*z);
    }else if(step->kind==RAFT_DIALOG_POINT || step->kind==RAFT_DIALOG_EDGE){
        cycles=predict(raft_progress_border[step->index+1u],border,5);
    }else if(step->kind==RAFT_DIALOG_LINE){
        if(step->logical!=s->logical){s->previous_chars+=s->total;s->logical=step->logical;}
        s->total=step->total;s->lines++;s->wrapped+=step->y==46u && s->lines>1u;
        uint16_t x=36;
        for(const char *p=step->text;*p;p++){
            uint8_t ch=(uint8_t)*p-32u,phase=x%7u,advance=OregonRaftDialogAdvance(*p),height=pgm_read_byte(raft_progress_height+ch);
            s->glyph_cycles+=text_weight(14u+phase)*height;
            if(phase+advance>7u)s->glyph_cycles+=text_weight(21u+phase)*height;
            s->glyph_cycles+=text_weight(28u+ch);x+=advance+2u;
        }
        uint8_t bits=0,y=step->y;while(y){bits+=y&1u;y>>=1;}
        uint8_t logical=s->logical;
        uint16_t values[14]={1,v,z,s->lines,logical,(uint16_t)logical*logical,(uint16_t)logical*v,
            step->consumed,s->previous_chars,s->previous_chars+step->consumed,
            step->consumed==step->total,step->y,bits,s->wrapped};
        int32_t sum=s->glyph_cycles;
        for(uint8_t i=0;i<14u;i++)sum+=text_weight(i)*values[i];
        cycles=predict(raft_progress_border[15],border,5)+(uint32_t)((sum+128)/256);
    }else if(step->kind==RAFT_DIALOG_FOOTER_CLEAR){
        uint16_t values[6]={1,v,z,(uint16_t)v*z,(uint16_t)z*z,z!=0};
        cycles=s->last+predict(raft_progress_footer,values,6);
    }else return s->last;
    s->last=cycles;return cycles;
}
