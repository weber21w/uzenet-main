#include "UzeboxPlatform.h"
#include <string.h>

uint16_t beginColourFrame() {
    // Use the complete blank interval for drawing. Simulation and UART service
    // run in the preceding field; the next scanout sees one complete image.
    ClearVsyncFlag();
    if(Platform.mode==UzeboxPlatform::OnlineFour) {
        while(!GetVsyncFlag())Platform.serviceNetwork(true);
    } else WaitVsync(1);
    return GetVsyncCounter();
}
#ifdef __AVR__
extern "C" void ColourClearPlanes(uint8_t low,uint8_t high);
extern "C" void ColourFillRows0(uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t);
extern "C" void ColourFillRows1(uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t);
extern "C" void ColourFillRows2(uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t);
extern "C" void ColourFillRows3(uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t);
#endif
void clearColour(uint8_t colour) {
#ifdef __AVR__
    ColourClearPlanes((colour&1)?255:0,(colour&2)?255:0);
#else
    memset(sBuffer,(colour&1)?255:0,COLOUR_PLANE_SIZE);
    memset(sBuffer+COLOUR_PLANE_SIZE,(colour&2)?255:0,COLOUR_PLANE_SIZE);
#endif
}
void clearDisplay(uint8_t colour){clearColour(colour?2:0);}
// Byte masks avoid variable shifts in the many small HUD and tile blits.
static const uint8_t alignMultiplier[8] PROGMEM={0,128,64,32,16,8,4,2};
static const uint8_t endMask[8] PROGMEM={255,128,192,224,240,248,252,254};
static const uint8_t startMask[8] PROGMEM={255,127,63,31,15,7,3,1};
void clearHud(){memset(hudTiles,39,29);}
void drawHudText(const char* text,uint8_t column) {
    while(*text && column<28) {
        char c=*text++;
        uint8_t tile=c=='!'?0:c=='-'?1:c==':'?2:
            c>='0'&&c<='9'?3+c-'0':c>='A'&&c<='Z'?13+c-'A':39;
        hudTiles[column++]=tile;
    }
}
void setGrassScroll(int16_t cameraY) {
    for(uint8_t y=0;y<DISPLAYHEIGHT;y++)colourGrass[y]=((cameraY+y)/16)&1?0x18:0x20;
}
template<uint8_t Colour> __attribute__((always_inline)) static inline void paint(uint8_t* low,uint8_t mask) {
    if(Colour&1)*low|=mask;else *low&=~mask;
    uint8_t* high=low+COLOUR_PLANE_SIZE;
    if(Colour&2)*high|=mask;else *high&=~mask;
}
#ifdef __AVR__
extern "C" {
void ColourBlitColumn0(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitColumn1(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitColumn2(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitColumn3(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitRows0(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitRows1(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitRows2(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourBlitRows3(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
}
extern "C" {
void ColourClipRows0(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourClipRows1(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourClipRows2(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
void ColourClipRows3(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
}
template<uint8_t Colour> static void clippedMask(int16_t x,uint8_t y,const uint8_t* source,uint8_t w,uint8_t h) {
    uint8_t stride=(w+7)/8,shift=(uint8_t)x&7;
    uint8_t lastMask=pgm_read_byte(endMask+(w&7));
    uint8_t multiplier=pgm_read_byte(alignMultiplier+shift);
    uint8_t tail=shift+(w&7?w&7:8)>8;
    int8_t first=x>=0?x/8:-((-x+7)/8);
    uint8_t skip=first<0?-first:0,limit=stride+tail;
    if(first+limit>DISPLAYWIDTH/8)limit=DISPLAYWIDTH/8-first;
    uint8_t* dest=sBuffer+(uint16_t)y*(DISPLAYWIDTH/8)+first+skip;
    if(Colour==0)ColourClipRows0(source,dest,h,stride,multiplier,lastMask,tail,skip,limit);
    if(Colour==1)ColourClipRows1(source,dest,h,stride,multiplier,lastMask,tail,skip,limit);
    if(Colour==2)ColourClipRows2(source,dest,h,stride,multiplier,lastMask,tail,skip,limit);
    if(Colour==3)ColourClipRows3(source,dest,h,stride,multiplier,lastMask,tail,skip,limit);
}
template<uint8_t Colour> static void fastMask(uint8_t x,uint8_t y,const uint8_t* source,uint8_t w,uint8_t h) {
    uint8_t stride=(w+7)/8,shift=x&7;
    uint8_t lastMask=pgm_read_byte(endMask+(w&7));
    uint8_t multiplier=pgm_read_byte(alignMultiplier+shift);
    uint8_t tail=shift+(w&7?w&7:8)>8;
    uint8_t* dest=sBuffer+(uint16_t)y*(DISPLAYWIDTH/8)+x/8;
    if(stride==1) {
        if(Colour==0)ColourBlitColumn0(source,dest,h,stride,multiplier,lastMask,tail);
        if(Colour==1)ColourBlitColumn1(source,dest,h,stride,multiplier,lastMask,tail);
        if(Colour==2)ColourBlitColumn2(source,dest,h,stride,multiplier,lastMask,tail);
        if(Colour==3)ColourBlitColumn3(source,dest,h,stride,multiplier,lastMask,tail);
        return;
    }
    if(Colour==0)ColourBlitRows0(source,dest,h,stride,multiplier,lastMask,tail);
    if(Colour==1)ColourBlitRows1(source,dest,h,stride,multiplier,lastMask,tail);
    if(Colour==2)ColourBlitRows2(source,dest,h,stride,multiplier,lastMask,tail);
    if(Colour==3)ColourBlitRows3(source,dest,h,stride,multiplier,lastMask,tail);
}
#else
template<uint8_t Colour> static void fastMask(uint8_t x,uint8_t y,const uint8_t* source,uint8_t w,uint8_t h) {
    uint8_t stride=(w+7)/8;
    uint8_t lastMask=pgm_read_byte(endMask+(w&7));
    uint8_t shift=x&7;
    uint8_t multiplier=pgm_read_byte(alignMultiplier+shift);
    bool lastSpills=shift+(w&7?w&7:8)>8;
    uint8_t* line=sBuffer+(uint16_t)y*(DISPLAYWIDTH/8)+x/8;
    if(stride==1) {
        while(h--) {
            uint8_t bits=pgm_read_byte(source++)&lastMask;
            if(bits) {
                if(!shift)paint<Colour>(line,bits);
                else {
                    uint16_t aligned=(uint16_t)bits*multiplier;
                    paint<Colour>(line,aligned>>8);
                    if(lastSpills)paint<Colour>(line+1,(uint8_t)aligned);
                }
            }
            line+=DISPLAYWIDTH/8;
        }
        return;
    }
    while(h--) {
        for(uint8_t col=0;col<stride;col++) {
            uint8_t bits=pgm_read_byte(source++);
            if(col==stride-1)bits&=lastMask;
            if(!bits)continue;
            if(!shift)paint<Colour>(line+col,bits);
            else {
                uint16_t aligned=(uint16_t)bits*multiplier;
                paint<Colour>(line+col,aligned>>8);
                if(col<stride-1 || lastSpills)paint<Colour>(line+col+1,(uint8_t)aligned);
            }
        }
        line+=DISPLAYWIDTH/8;
    }
}
#endif
template<uint8_t Colour> static void maskImpl(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h) {
    if(!w||!h||x>=DISPLAYWIDTH||y>=DISPLAYHEIGHT||x+w<=0||y+h<=0)return;
    uint8_t stride=(w+7)/8;
    if(y<0){data+=(uint16_t)(-y)*stride;h+=y;y=0;}
    if(y+h>DISPLAYHEIGHT)h=DISPLAYHEIGHT-y;
    if(x>=0 && x+w<=DISPLAYWIDTH) {
        fastMask<Colour>(x,y,data,w,h);return;
    }
#ifdef __AVR__
    clippedMask<Colour>(x,y,data,w,h);return;
#endif
    uint8_t firstRow=y<0?-y:0,lastRow=y+h>DISPLAYHEIGHT?DISPLAYHEIGHT-y:h;
    int16_t firstByte=x>=0?x/8:-((-x+7)/8);
    uint8_t shift=(uint8_t)x&7;
    uint8_t multiplier=pgm_read_byte(alignMultiplier+shift);
    for(uint8_t row=firstRow;row<lastRow;row++) {
        const uint8_t* source=data+row*stride;
        uint8_t* line=sBuffer+(y+row)*(DISPLAYWIDTH/8);
        for(uint8_t col=0;col<stride;col++) {
            int16_t dest=firstByte+col;
            uint8_t bits=pgm_read_byte(source++);
            if(col==stride-1 && (w&7))bits&=pgm_read_byte(endMask+(w&7));
            if(!bits)continue;
            if(!shift) {
                if(dest>=0 && dest<DISPLAYWIDTH/8)paint<Colour>(line+dest,bits);
            } else {
                uint16_t aligned=(uint16_t)bits*multiplier;
                if(dest>=0 && dest<DISPLAYWIDTH/8)paint<Colour>(line+dest,aligned>>8);
                if(dest>=-1 && dest<DISPLAYWIDTH/8-1)paint<Colour>(line+dest+1,(uint8_t)aligned);
            }
        }
    }
}
void drawColourMask(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h,uint8_t colour) {
    switch(colour&3) {
    case 0:maskImpl<0>(x,y,data,w,h);break;
    case 1:maskImpl<1>(x,y,data,w,h);break;
    case 2:maskImpl<2>(x,y,data,w,h);break;
    case 3:maskImpl<3>(x,y,data,w,h);break;
    }
}
// Text, menus and field lines are all white, so only that blitter ships.
void drawBitmap(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h) {
    maskImpl<2>(x,y,data,w,h);
}
void drawColourPixel(int16_t x,int16_t y,uint8_t colour) {
    if((uint16_t)x>=DISPLAYWIDTH||(uint16_t)y>=DISPLAYHEIGHT)return;
    uint8_t* dest=sBuffer+y*(DISPLAYWIDTH/8)+x/8;uint8_t mask=128u>>(x&7);
    switch(colour&3){case 0:paint<0>(dest,mask);break;case 1:paint<1>(dest,mask);break;case 2:paint<2>(dest,mask);break;case 3:paint<3>(dest,mask);break;}
}
void drawPixel(int16_t x,int16_t y,uint8_t colour){drawColourPixel(x,y,colour?2:0);}
template<uint8_t Colour> static void rectImpl(int16_t x,int16_t y,uint8_t w,uint8_t h) {
    int16_t endX=x+w,endY=y+h;
    if(x<0)x=0;if(y<0)y=0;
    if(endX>DISPLAYWIDTH)endX=DISPLAYWIDTH;if(endY>DISPLAYHEIGHT)endY=DISPLAYHEIGHT;
    if(x>=endX||y>=endY)return;
#ifdef __AVR__
    uint8_t first=x/8,last=(endX-1)/8;
    uint8_t* dest=sBuffer+y*(DISPLAYWIDTH/8)+first;
    uint8_t left=pgm_read_byte(startMask+(x&7)),right=pgm_read_byte(endMask+(endX&7));
    if(Colour==0)ColourFillRows0(dest,endY-y,last-first+1,left,right);
    if(Colour==1)ColourFillRows1(dest,endY-y,last-first+1,left,right);
    if(Colour==2)ColourFillRows2(dest,endY-y,last-first+1,left,right);
    if(Colour==3)ColourFillRows3(dest,endY-y,last-first+1,left,right);
#else
    uint8_t first=x/8,last=(endX-1)/8;
    if(!(x&7) && !(endX&7)) {
        uint8_t bytes=(endX-x)/8;
        for(uint8_t row=y;row<endY;row++) {
            uint8_t* line=sBuffer+row*(DISPLAYWIDTH/8)+first;
            memset(line,(Colour&1)?255:0,bytes);
            memset(line+COLOUR_PLANE_SIZE,(Colour&2)?255:0,bytes);
        }
        return;
    }
    for(uint8_t row=y;row<endY;row++) {
        uint8_t* line=sBuffer+row*(DISPLAYWIDTH/8);
        for(uint8_t col=first;col<=last;col++) {
            uint8_t mask=255;
            if(col==first)mask&=255u>>(x&7);
            if(col==last)mask&=255u<<(7-((endX-1)&7));
            paint<Colour>(line+col,mask);
        }
    }
#endif
}
void fillColourRect(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t colour) {
    switch(colour&3){case 0:rectImpl<0>(x,y,w,h);break;case 1:rectImpl<1>(x,y,w,h);break;case 2:rectImpl<2>(x,y,w,h);break;case 3:rectImpl<3>(x,y,w,h);break;}
}
__attribute__((noinline)) void fillRect(int16_t x,int16_t y,uint8_t w,uint8_t h,uint8_t colour){fillColourRect(x,y,w,h,colour?2:0);}

// Figures are rows of runs: colour in the top two bits (clear, black, white,
// team), length below. Zero ends a row and 0x40 repeats the row before it.
// The white team's kit has pinstripes, and black above row `cap`.
void drawFigure(int16_t x,int16_t y,const uint8_t* data,uint8_t kit,uint8_t cap,bool mirror) {
    static const uint8_t stripes[4] PROGMEM={0x77,0xbb,0xdd,0xee};
    uint8_t row=pgm_read_byte(data++),rows=pgm_read_byte(data++);
    uint8_t stripe=pgm_read_byte(stripes+(x&3));
    const uint8_t* previous=data;
    for(;rows--;++row) {
        const uint8_t* run=data;bool repeat=pgm_read_byte(data)==0x40;
        if(repeat){run=previous;++data;}else previous=data;
        int16_t at=x,top=y+row;
        bool visible=top>=0 && top<DISPLAYHEIGHT;
        uint8_t* line=sBuffer+(visible?top*(DISPLAYWIDTH/8):0);
        while(uint8_t value=pgm_read_byte(run++)) {
            uint8_t length=value&63,colour=value>>6;
            int16_t from=mirror?at-length:at,to=from+length;
            at=mirror?from:to;
            if(!colour || !visible)continue;
            if(from<0)from=0;
            if(to>DISPLAYWIDTH)to=DISPLAYWIDTH;
            if(from>=to)continue;
            uint8_t low=0,high=255;
            if(colour==1)high=0;
            else if(colour==3){if(kit)low=255;else high=row<cap?0:stripe;}
            uint8_t first=(uint8_t)from/8,last=(uint8_t)(to-1)/8;
            uint8_t mask=pgm_read_byte(startMask+(from&7));
            for(uint8_t col=first;col<=last;++col) {
                if(col==last)mask&=pgm_read_byte(endMask+(to&7));
                uint8_t* dest=line+col;
                *dest=(*dest&~mask)|(low&mask);dest+=COLOUR_PLANE_SIZE;
                *dest=(*dest&~mask)|(high&mask);
                mask=255;
            }
        }
        if(!repeat)data=run;
    }
}

#ifdef __AVR__
extern "C" void ColourBlitSpriteRows(const uint8_t*,uint8_t*,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t,uint8_t);
#endif
static inline void alphaByte(uint8_t* dest,uint8_t mask,uint8_t low,uint8_t high) {
    *dest=(*dest&~mask)|(low&mask);
    dest+=COLOUR_PLANE_SIZE;
    *dest=(*dest&~mask)|(high&mask);
}
void drawColourSprite(int16_t x,int16_t y,const uint8_t* data,uint8_t w,uint8_t h,uint8_t kit) {
    if(!w||!h||x>=DISPLAYWIDTH||y>=DISPLAYHEIGHT||x+w<=0||y+h<=0)return;
    uint8_t stride=(w+7)/8,shift=(uint8_t)x&7;
    uint8_t multiplier=pgm_read_byte(alignMultiplier+shift);
    uint8_t lastMask=pgm_read_byte(endMask+(w&7));
#ifdef __AVR__
    if(x>=0 && x+w<=DISPLAYWIDTH && y>=0 && y+h<=DISPLAYHEIGHT) {
        ColourBlitSpriteRows(data,sBuffer+y*(DISPLAYWIDTH/8)+x/8,h,stride,multiplier,lastMask,shift+(w&7?w&7:8)>8,kit);
        return;
    }
#endif
    uint8_t first=y<0?-y:0,last=y+h>DISPLAYHEIGHT?DISPLAYHEIGHT-y:h;
    int16_t firstByte=x>=0?x/8:-((-x+7)/8);
    for(uint8_t row=first;row<last;row++) {
        const uint8_t* source=data+row*stride*5;
        uint8_t* line=sBuffer+(y+row)*(DISPLAYWIDTH/8);
        for(uint8_t col=0;col<stride;col++) {
            uint8_t mask=pgm_read_byte(source),low=kit==1?pgm_read_byte(source+1):0,high=pgm_read_byte(source+2+kit);
            source+=5;
            if(col==stride-1)mask&=lastMask;
            low&=mask;high&=mask;
            if(!mask)continue;
            int16_t dest=firstByte+col;
            if(!shift) {if(dest>=0&&dest<DISPLAYWIDTH/8)alphaByte(line+dest,mask,low,high);}
            else {
                uint16_t m=(uint16_t)mask*multiplier,l=(uint16_t)low*multiplier,r=(uint16_t)high*multiplier;
                if(dest>=0&&dest<DISPLAYWIDTH/8)alphaByte(line+dest,m>>8,l>>8,r>>8);
                if(dest>=-1&&dest<DISPLAYWIDTH/8-1)alphaByte(line+dest+1,m,l,r);
            }
        }
    }
}
