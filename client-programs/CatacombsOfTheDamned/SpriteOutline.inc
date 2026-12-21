// Expand each distinct source column once, then combine outline masks a byte
// at a time. Three rotating columns preserve the original delayed horizontal
// sampling, including its restart at an occlusion boundary and two tail columns.
typedef struct SpriteOutlineColumn{
	uint8_t opaque[8];
	uint8_t white[8];
}SpriteOutlineColumn;

#if defined(__AVR__)
// Reuse the 17 end positions in-place as 17 three-byte runs. Convert backward
// so writing a run cannot overwrite an end position that is still needed.
extern void SpriteOutline_PrepareRunsAvr(uint8_t *, uint8_t);
#define SpriteOutline_PrepareRuns SpriteOutline_PrepareRunsAvr
extern void SpriteOutline_ExpandAvr(SpriteOutlineColumn *, uint16_t, uint16_t,
        const uint8_t *);
extern void SpriteOutline_BlendAvr(uint8_t *, const SpriteOutlineColumn *,
        const SpriteOutlineColumn *, const SpriteOutlineColumn *, uint8_t, uint8_t);
#define SpriteOutline_Expand(c,o,w,e,t) SpriteOutline_ExpandAvr(c,o,w,e)
#else
static void SpriteOutline_Expand(SpriteOutlineColumn *column, uint16_t opaque,
		uint16_t white, const uint8_t *ends, uint8_t top){
	memset(column, 0, sizeof(*column));
	for(uint8_t v = 0; v < 17; ++v){
		uint8_t end = ends[v];
		uint16_t readMask = pgm_read_word(scaleDrawReadMasks + (v & 15));
		if(end > top && (opaque & readMask)){
			uint8_t page = top >> 3;
			uint8_t lastPage = (end - 1) >> 3;
			uint8_t mask = (uint8_t)~(pgm_read_byte(scaleDrawWriteMasks + (top & 7)) - 1);
			uint8_t lastMask = (uint8_t)((pgm_read_byte(scaleDrawWriteMasks + ((end - 1) & 7)) << 1) - 1);
			while(page < lastPage){
				column->opaque[page] |= mask;
				if(white & readMask) column->white[page] |= mask;
				++page; mask = 0xff;
			}
			mask &= lastMask;
			column->opaque[page] |= mask;
			if(white & readMask) column->white[page] |= mask;
		}
		top = end;
	}
	// Store the final fill and centre-column clear masks. Repeated output
	// columns then only OR the neighbouring fill masks into the clear mask.
	uint8_t previousOpaque = 0, previousWhite = 0;
	for(uint8_t page = 0; page < 8; ++page){
		uint8_t o = column->opaque[page], w = column->white[page];
		column->opaque[page] = (o << 1) | (previousOpaque >> 7) |
			w | (w << 2) | (previousWhite >> 6);
		column->white[page] = (w << 1) | (previousWhite >> 7);
		previousOpaque = o; previousWhite = w;
	}
}

#endif

static void DrawScaledOutline(const uint16_t* data, int8_t x, int8_t y,
		uint8_t halfSize, uint8_t inverseCameraDistance, uint8_t shiftAmount, bool invert){
	uint8_t size = 2 * halfSize;
	uint8_t reduced = (halfSize - 1) >> shiftAmount;
	const uint8_t *lut = scaleLUT + reduced * reduced;
	uint8_t i0 = x < 0 ? (uint8_t)-x : 0;
	uint8_t i1 = x + size > DISPLAY_WIDTH ? (uint8_t)(DISPLAY_WIDTH - x) : size;
	uint8_t j0 = y < 0 ? (uint8_t)-y : 0;
	uint8_t j1 = y + size > DISPLAY_HEIGHT ? (uint8_t)(DISPLAY_HEIGHT - y) : size;
	uint8_t top = y < 0 ? 0 : y;
	uint8_t firstPage = top >> 3;
	uint8_t endPage = (top + j1 - j0 + 7) >> 3;
	uint8_t outX = x < 0 ? 0 : x;
	uint8_t cachedU = 255;
	bool wasVisible = false;
	SpriteOutlineColumn columns[3];
#if defined(__AVR__)
	uint8_t rowEnds[51];
#else
	uint8_t rowEnds[17];
#endif
	SpriteOutlineColumn *left = columns, *middle = columns + 1, *right = columns + 2;
	if(j1 <= j0 + 2) return;
	// Build clipped vertical runs once for the whole sprite. Some large sizes
	// sample the next LUT's initial row zero at the end; retain that legacy
	// wrap as a seventeenth run so the edge pixels remain exactly unchanged.
	uint8_t row = 0, end = top;
	for(uint8_t j = j0; j < j1 - 2; ++j){
		uint8_t v = pgm_read_byte(lut + (j >> shiftAmount));
		if(v < row) while(row < 16) rowEnds[row++] = end;
		while(row < v) rowEnds[row++] = end;
		++end;
	}
	while(row < 17) rowEnds[row++] = end;
#if defined(__AVR__)
	SpriteOutline_PrepareRuns(rowEnds, top);
#endif
	for(uint8_t i = i0; i < i1; ++i, ++outX){
		bool visible = Renderer_wBuffer[outX] < inverseCameraDistance;
		if(visible){
			SpriteOutlineColumn *next = left;
			left = middle; middle = right; right = next;
			if(i >= i1 - 2){
				if(!wasVisible) break;
				memset(right, 0, sizeof(*right));
			}else{
				uint8_t u = pgm_read_byte(lut + (i >> shiftAmount));
				if(u == cachedU){
					memcpy(right, middle, sizeof(*right));
				}else{
					uint16_t opaque = pgm_read_word(data + u * 2);
					uint16_t white = pgm_read_word(data + u * 2 + 1);
					if(invert) white = ~white;
					SpriteOutline_Expand(right, opaque, white & opaque,
						rowEnds, top);
					cachedU = u;
				}
				if(!wasVisible){
					memset(left, 0, sizeof(*left));
					memcpy(middle, right, sizeof(*middle));
				}
			}
			uint8_t *dst = Screen_GetBuffer() + outX + (uint16_t)firstPage * DISPLAY_WIDTH;
#if defined(__AVR__)
            SpriteOutline_BlendAvr(dst, left, middle, right, firstPage, endPage - firstPage);
#else
			for(uint8_t page = firstPage; page < endPage; ++page){
				uint8_t clear = middle->opaque[page] | left->white[page] | right->white[page];
				*dst = (*dst & (uint8_t)~clear) | middle->white[page];
				dst += DISPLAY_WIDTH;
			}
#endif
		}
		wasVisible = visible;
	}
}
