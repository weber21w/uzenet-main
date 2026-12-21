#include "font.h"
#include "framebuffer.h"

#ifndef MEGALEMMINGS_HOST
#include <avr/pgmspace.h>
#else
#ifndef PROGMEM
#define PROGMEM
#endif
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif

/* Each glyph is five rows, low three bits are pixels left-to-right. */
static const u8 PROGMEM glyphs[][5]={
/* A-Z */
{2,5,7,5,5},{6,5,6,5,6},{3,4,4,4,3},{6,5,5,5,6},{7,4,6,4,7},
{7,4,6,4,4},{3,4,5,5,3},{5,5,7,5,5},{7,2,2,2,7},{1,1,1,5,2},
{5,5,6,5,5},{4,4,4,4,7},{5,7,7,5,5},{5,7,7,7,5},{2,5,5,5,2},
{6,5,6,4,4},{2,5,5,7,3},{6,5,6,5,5},{3,4,2,1,6},{7,2,2,2,2},
{5,5,5,5,7},{5,5,5,5,2},{5,5,7,7,5},{5,5,2,5,5},{5,5,2,2,2},
{7,1,2,4,7},
/* 0-9 */
{7,5,5,5,7},{2,6,2,2,7},{6,1,7,4,7},{6,1,3,1,6},{5,5,7,1,1},
{7,4,6,1,6},{3,4,7,5,7},{7,1,1,2,2},{7,5,7,5,7},{7,5,7,1,6},
/* punctuation: - / : . ! < > */
{0,0,7,0,0},{1,1,2,4,4},{0,2,0,2,0},{0,0,0,0,2},{2,2,2,0,2},
{1,2,4,2,1},{4,2,1,2,4},
/* '  "  (  )  ,  ?  %  &  *  _ */
{2,2,0,0,0},{5,5,0,0,0},{1,2,2,2,1},{4,2,2,2,4},{0,0,0,2,4},
{6,1,2,0,2},{5,1,2,4,5},{2,5,2,5,3},{0,5,2,5,0},{0,0,0,0,7}
};

static u8 glyphIndex(char c){
    if(c>='a'&&c<='z') c=(char)(c-'a'+'A');
    if(c>='A'&&c<='Z') return (u8)(c-'A');
    if(c>='0'&&c<='9') return (u8)(26+c-'0');
    if(c=='-') return 36;
    if(c=='/') return 37;
    if(c==':') return 38;
    if(c=='.') return 39;
    if(c=='!') return 40;
    if(c=='<') return 41;
    if(c=='>') return 42;
    if(c=='\'') return 43;
    if(c=='"') return 44;
    if(c=='(') return 45;
    if(c==')') return 46;
    if(c==',') return 47;
    if(c=='?') return 48;
    if(c=='%') return 49;
    if(c=='&') return 50;
    if(c=='*') return 51;
    if(c=='_') return 52;
    return 255;
}

static void drawChar(s16 x,s16 y,char c,u8 color){
    u8 gi=glyphIndex(c),ry;
    if(gi==255) return;
    for(ry=0;ry<5;ry++){
        u8 row=pgm_read_byte(&glyphs[gi][ry]);
        if(row&4u) FB_Pixel(x,(s16)(y+ry),color);
        if(row&2u) FB_Pixel((s16)(x+1),(s16)(y+ry),color);
        if(row&1u) FB_Pixel((s16)(x+2),(s16)(y+ry),color);
    }
}

static void drawChar2x(s16 x,s16 y,char c,u8 color){
    u8 gi=glyphIndex(c),ry;
    if(gi==255) return;
    for(ry=0;ry<5;ry++){
        u8 row=pgm_read_byte(&glyphs[gi][ry]);
        s16 py=(s16)(y+(s16)ry*2);
        if(row&4u) FB_FillRect(x,py,2,2,color);
        if(row&2u) FB_FillRect((s16)(x+2),py,2,2,color);
        if(row&1u) FB_FillRect((s16)(x+4),py,2,2,color);
    }
}

u8 Font_Width(const char *s){ u8 n=0; while(*s++){ if(n<63) n++; } return n?(u8)(n*4u-1u):0; }
u8 Font_WidthP(const char *s){ u8 n=0; while(pgm_read_byte(s++)){ if(n<63) n++; } return n?(u8)(n*4u-1u):0; }
u8 Font_Width2xP(const char *s){ u8 w=Font_WidthP(s); return (u8)(w*2u); }

void Font_Text(s16 x,s16 y,const char *s,u8 color){
    char c;
    while((c=*s++)!=0){ if(c!=' ') drawChar(x,y,c,color); x+=4; }
}
void Font_TextP(s16 x,s16 y,const char *s,u8 color){
    char c;
    while((c=(char)pgm_read_byte(s++))!=0){ if(c!=' ') drawChar(x,y,c,color); x+=4; }
}
void Font_Text2xP(s16 x,s16 y,const char *s,u8 color){
    char c;
    while((c=(char)pgm_read_byte(s++))!=0){ if(c!=' ') drawChar2x(x,y,c,color); x+=8; }
}
void Font_Number(s16 x,s16 y,u16 value,u8 minDigits,u8 color){
    char buf[6]; u8 n=0,i;
    do{ buf[n++]=(char)('0'+(value%10u)); value/=10u; }while(value && n<5);
    while(n<minDigits && n<5) buf[n++]='0';
    for(i=0;i<n;i++) drawChar((s16)(x+(n-1u-i)*4u),y,buf[i],color);
}
