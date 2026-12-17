#include "Engine.h"
#include "../Uzebox/Generated/ColourAssets.inc.h"
extern const uint8_t* const baseballTiles=bgTiles;
extern const uint8_t* const baseballMap=bgTileMap;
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
			drawBitmap(x, y, data, glyphWidth, glyphHeight, colour);
			x += spacing;
		}
	}
}
