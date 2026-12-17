#include "Engine.h"
#include "../Uzebox/Generated/ColourAssets.inc.h"
extern const uint8_t* const baseballTiles=bgTiles;
extern const uint8_t* const baseballMap=bgTileMap;
// There is no brown to spare, so dirt is red dithered over the grass. Only the
// high plane changes, and the pattern is fixed to the field, not the screen.
#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
static void ditherRow(uint8_t* line,int16_t from,int16_t to,uint8_t pattern){
 if(from<0)from=0;
 if(to>DISPLAYWIDTH)to=DISPLAYWIDTH;
 if(from>=to)return;
 uint8_t first=(uint8_t)from/8,last=(uint8_t)(to-1)/8,mask=pattern&(uint8_t)(255u>>(from&7)),end=pattern&(uint8_t)(255u<<(7-((to-1)&7)));
 if(first==last){line[first]|=mask&end;return;}
 line[first]|=mask;
 while(++first<last)line[first]|=pattern;
 line[last]|=end;
}
#ifdef UZEBOX
__attribute__((optimize("Os")))
#endif
void drawDirt(){
 int16_t centre=128-engine.camera.x;uint8_t* line=sBuffer+COLOUR_PLANE_SIZE;
 for(uint8_t y=0;y<DISPLAYHEIGHT;++y,line+=DISPLAYWIDTH/8){
  int16_t row=engine.camera.y+y-114;
  if(row<0 || row>=(int16_t)sizeof infieldDirt/3)continue;
  const uint8_t* widths=infieldDirt+row*3;
  uint8_t outer=pgm_read_byte(widths),inner=pgm_read_byte(widths+1),mound=pgm_read_byte(widths+2);
  uint8_t pattern=(engine.camera.x+engine.camera.y+y)&1?0x55:0xaa;
  ditherRow(line,centre-outer,centre-inner,pattern);ditherRow(line,centre+inner,centre+outer,pattern);
  if(mound)ditherRow(line,centre-mound,centre+mound,pattern);
 }
}
const Font smallFont PROGMEM={smallFontData,5,8,6,6};
const Font largeFont PROGMEM={largeFontData,15,16,15,6};
Renderer::Renderer(){largeMessage=nullptr;largeMessageCounter=0;largeMessageX=0;}
void Renderer::drawPerson(int index){
 Person& p=engine.people[index];int x=p.x-engine.camera.x-8,y=p.y-engine.camera.y-14;
 const uint8_t* crop=playerCrop+p.displayFrame*6;
 uint16_t offset=pgm_read_word(crop);x+=pgm_read_byte(crop+2);y+=pgm_read_byte(crop+3);
 drawColourSprite(x,y,playerSprites+offset*5,pgm_read_byte(crop+4),pgm_read_byte(crop+5),p.team);
}
// Keep one compact text path; pixel compositing still uses the fast blitters.
#ifdef UZEBOX
__attribute__((optimize("Os"),noinline,noclone))
#endif
void Renderer::drawNumber(uint16_t value, int16_t x, int16_t y)
{
	char digits[5],*p=digits+4;*p=0;
	do{*--p='0'+value%10;value/=10;}while(value);
	drawText(smallFont,p,x,y,1,true);
}

void Renderer::drawText(const Font& font, const char* text, int16_t x, int16_t y, uint8_t colour, bool isRAMString)
{
	const uint8_t* fontData = (const uint8_t*) pgm_read_ptr(&font.fontData);
	uint8_t glyphWidth = pgm_read_byte(&font.width);
	uint8_t glyphHeight = pgm_read_byte(&font.height);
	uint8_t spaceWidth = pgm_read_byte(&font.spaceWidth);
	uint8_t spacing = pgm_read_byte(&font.spacing);
	#ifdef UZEBOX
    int pitch=((glyphWidth+7)/8)*glyphHeight;
#else
    int pitch = (glyphWidth * glyphHeight) >> 3;
#endif

	while (1)
	{
		char c;
		
		if (isRAMString)
			c = *text;
		else
			c = pgm_read_byte(text);

		if (!c)
			break;
		text++;

		if (c == ' ')
		{
			x += spaceWidth;
		}
		else
		{
			int index = 0;

			if (c == '!')
				index = 0;
			else if (c == '-')
				index = 1;
			else if (c == ':')
				index = 2;
			else if (c >= '0' && c <= '9')
				index = 3 + (c - '0');
			else if (c >= 'A' && c <= 'Z')
				index = 13 + (c - 'A');

#ifdef UZEBOX
            if(glyphWidth==15)index=pgm_read_byte(largeFontMap+index);
#endif
			const uint8_t* data = fontData + (pitch * index);
			drawBitmap(x, y, data, glyphWidth, glyphHeight);
			x += spacing;
		}
	}
}
