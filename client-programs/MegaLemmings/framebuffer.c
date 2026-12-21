#include <string.h>
#ifndef MEGALEMMINGS_HOST
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define pgm_read_byte(p) (*(const u8 *)(p))
#endif
#include "framebuffer.h"

u8 displayBuffer[FB_BYTES];

static inline void put_px(u8 *row, u8 x, u8 c){
	u8 *p=row+(x>>1);
	u8 v=*p;
	c&=15;
	if(x&1) *p=(u8)((v&0xf0)|c);
	else *p=(u8)((v&0x0f)|(c<<4));
}

void FB_Clear(u8 color){
	color&=15;
	memset(displayBuffer,(u8)(color|(color<<4)),FB_BYTES);
}

void FB_Pixel(s16 x, s16 y, u8 color){
	if((u16)x>=FB_WIDTH || (u16)y>=FB_HEIGHT) return;
	put_px(displayBuffer+(u16)y*FB_STRIDE,(u8)x,color);
}

u8 FB_GetPixel(s16 x, s16 y){
	u8 v;
	if((u16)x>=FB_WIDTH || (u16)y>=FB_HEIGHT) return 0;
	v=displayBuffer[(u16)y*FB_STRIDE+((u8)x>>1)];
	return (x&1)?(u8)(v&15):(u8)(v>>4);
}

void FB_HLine(s16 x, s16 y, s16 w, u8 color){
	u8 c,packed;
	u8 *dst;
	if(w<=0 || y<0 || y>=FB_HEIGHT) return;
	if(x<0){ w+=x; x=0; }
	if(x+w>FB_WIDTH) w=FB_WIDTH-x;
	if(w<=0) return;
	c=(u8)(color&15);
	packed=(u8)(c|(c<<4));
	dst=displayBuffer+(u16)y*FB_STRIDE+((u8)x>>1);
	if(x&1){
		*dst=(u8)((*dst&0xf0)|c);
		dst++; x++; w--;
	}
	while(w>=2){ *dst++=packed; w-=2; }
	if(w) *dst=(u8)((*dst&0x0f)|(c<<4));
}

void FB_VLine(s16 x, s16 y, s16 h, u8 color){
	if(h<=0 || x<0 || x>=FB_WIDTH) return;
	if(y<0){ h+=y; y=0; }
	if(y+h>FB_HEIGHT) h=FB_HEIGHT-y;
	while(h-->0) FB_Pixel(x,y++,color);
}

void FB_Line(s16 x0, s16 y0, s16 x1, s16 y1, u8 color){
	s16 dx=(x0<x1)?(x1-x0):(x0-x1);
	s16 sx=(x0<x1)?1:-1;
	s16 dy=(y0<y1)?(y0-y1):(y1-y0);
	s16 sy=(y0<y1)?1:-1;
	s16 err=dx+dy;
	for(;;){
		FB_Pixel(x0,y0,color);
		if(x0==x1 && y0==y1) break;
		{
			s16 e2=(s16)(err<<1);
			if(e2>=dy){ err+=dy; x0+=sx; }
			if(e2<=dx){ err+=dx; y0+=sy; }
		}
	}
}

void FB_FillRect(s16 x, s16 y, s16 w, s16 h, u8 color){
	while(h-->0) FB_HLine(x,y++,w,color);
}

/* Small circles are enough for this mode. The span shapes deliberately favor
 * readability over mathematically perfect circles at 4..8 pixels. */
void FB_FillCircle(s16 cx, s16 cy, u8 d, u8 color){
	u8 row;
	static const u8 spans2[2] PROGMEM={2,2};
	static const u8 spans3[3] PROGMEM={1,3,1};
	static const u8 spans4[4] PROGMEM={2,4,4,2};
	static const u8 spans5[5] PROGMEM={3,5,5,5,3};
	static const u8 spans6[6] PROGMEM={4,6,6,6,6,4};
	static const u8 spans7[7] PROGMEM={3,5,7,7,7,5,3};
	static const u8 spans8[8] PROGMEM={4,6,8,8,8,8,6,4};
	const u8 *spans;
	if(d<2) d=2;
	if(d>8) d=8;
	spans=(d==2)?spans2:(d==3)?spans3:(d==4)?spans4:(d==5)?spans5:(d==6)?spans6:(d==7)?spans7:spans8;
	for(row=0;row<d;row++){
		u8 w=pgm_read_byte(&spans[row]);
		FB_HLine((s16)(cx-(w>>1)),(s16)(cy-(d>>1)+row),w,color);
	}
}
