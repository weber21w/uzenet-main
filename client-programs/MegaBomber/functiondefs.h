extern int abs();
//extern void srand();
extern int rand();

void KillPlayer(u8 p);
u8 GetPlayerRange(u8 p);
bool IsSolidForFire(u8 t);
u8 player_max_bombs(u8 p);

//TODO VERY DISORGANIZED

void SetMapTile(u8 x, u8 y, u8 t);

void FillScreen(u8 t);
void ResetSpriteCount();
void DoHideSprites();
void RestoreBackground(void);
bool PutSprite(u8 x, u8 y, u8 t, bool flip, u8 pallet);
void DrawOpeningMenu(u8 x, u8 y, u8 w, u8 h, int speed);

u8 GetRoundTimeBits();
void SetRoundTimeBits(u8 t);
u8 GetNumRoundBits();
void SetNumRoundBits(u8 t);

void HideSprites(u8 start, u8 end){
    for(u8 i=start;i<end;i++)
       sprites[i].x = SCREEN_TILES_H*TILE_WIDTH;
    if(start==0 && end==MAX_SPRITES)
       last_spritecount=0;
}

 
static inline void SeedPrng(u8 seed){
   prng=(u16)(0xA500U|seed);
   if(!seed) prng=0xA5C3U;
}

u8 prand(){
   /* 16-bit xorshift (7,9,8): 65,535-state period instead of the old
      255-state byte LFSR.  Return a folded byte so both state halves affect
      block drops, arena openings and deterministic network gameplay. */
   u16 x=prng;
   x^=(u16)(x<<7);
   x^=(u16)(x>>9);
   x^=(u16)(x<<8);
   if(!x) x=0xA5C3U;
   prng=x;
   return (u8)(x^(x>>8));
}

void ClearSprites(){//hides all sprites, resets sprite count
   HideSprites(0,MAX_SPRITES);
   ResetSpriteCount();
}


u8 GetMapTile(u8 x, u8 y);
void SetMapTile(u8 x, u8 y, u8 t);
void Logic();
void Engine();
void Render();
void LoadLevel();
void SwapColors(int start, int length, u8 key, u8 replace);

void RamifyFont(int startoff, u8 numchars);
void CompPrint(u8 x, u8 y,const char *string);
void CompPrintRam(u8 x,u8 y,const char *string);
void CompPrintNum(u8 x, u8 y, u8 val);
void InitStackWatermark();
u16 StackUnused();
u8 StackUnusedCapped();
#if STACK_DIAG
void VideoModeDiagReset(void);
u8 VideoModeDiagPeakTiles(void);
u8 VideoModeDiagMissedFrames(void);
#endif
u8 player_bombs_out(u8 p);
u8 FindBomb(u8 x, u8 y, u8 t);

bool IsSolid(u8 t);
bool IsSolidEx(u8 x, u8 y);
bool IsFire(u8 t);
bool IsHorizontalFire(u8 t);
bool IsVerticalFire(u8 t);
bool IsCenterFire(u8 t);
bool IsBomb(u8 t);
bool IsBlock(u8 t);
void RestoreMapTile(u8 x, u8 y);
void ExplodeBomb(u8 b);
void ThrowBomb(u8 sx, u8 sy, u8 dir, u8 mag, u8 b);
#if MAP == 4
void MinecartReset(void);
#endif
#if MAP == 8
void Map8HopReset(void);
bool Map8HopActive(u8 p);
bool Map8HopTryStart(u8 p);
void Map8HopTick(u8 p);
void Map8HopRender(u8 p);
#endif
#if MAP == 3
bool NinjaTrampActive(u8 p);
void NinjaTrampRender(u8 p);
#endif

#if MAP == 15
bool Map15FallActive(u8 p);
bool Map15TryPunch(u8 p);
#endif



void DrawStaticFrame(u8 x, u8 y, u8 t);

void InGameMenu();


//void debugsound(){TriggerFx(1,0xff,true);};


void DrawSpriteTile(u8 x, u8 y, u8 f, u8 p, u8 offset, u8 overflow);



void print(u8 x,u8 y,const char *string){
	int i=0;
	char c;

	while(true){
		c=pgm_read_byte(&(string[i++]));		
		if(c!=0){
			if(c == ' '){SetTile(x++,y,BLANKT);continue;}
			c=(c&127);
			if(c >= '0' && c <= '9'){c -= 58;}
            else if(c == '!'){SetTile(x++,y,'0'-1);continue;}
			else c -= 65;
					

			SetTile(x++,y,c+ALPHASTART);
		}else{
			break;
		}
	}	
}

void printram(u8 x,u8 y,const char *string){
	int i=0;
	char c;

	while(true){
		c=string[i++];		
		if(c!=0){
			if(c == ' '){SetTile(x++,y,BLANKT);continue;}
			c=(c&127);
			if(c >= '0' && c <= '9'){c -= 58;}
            else c -= 65;
					

			SetTile(x++,y,c+ALPHASTART);
		}else{
			break;
		}
	}	
}

const u8 colormap[] PROGMEM = {0x0F,0x30,0xF0,0xC0,0x37};

u8 printramtilesfancy(u8 x,u8 y,const char *string,u8 ramoff,u8 sc,u8 dc,u8 sc2,u8 dc2){
	int i=0;
	char c;
	u8 t;
    int off=ramoff*64;//get our offset to the ram tile
	while(true){
		c=pgm_read_byte(&(string[i++]));		
		if(c!=0){
		    if(c == ' '){x++;continue;}
			c=((c&127)-32);
            c = (c+ALPHASTART-33)*64;
			for(u8 j=0;j<64;j++){//copy over the data		
			   t = pgm_read_byte(&GuiTiles[c+j]);
			   if(t == sc){ram_tiles[off++] = dc;}
			   else if(t == sc2){ram_tiles[off++] = dc2;}
			   else                        {ram_tiles[off++] = t;}
			}
			vram[(y*30)+x] = ramoff++;//SetTile(x++,y,c+FONTSTART-21);
			x++;
			if(x>29){return ramoff;}//clip it to the screen
		}else{
			break;
		}
	}
	return ramoff;//return what ram tile offset we are at
}

u8 printramtiles(u8 x, u8 y, const char *string,u8 ramoff,u8 sc,u8 dc){
   return printramtilesfancy(x,y,string,ramoff,sc,dc,0,0);
}

u8 printrainbow(u8 x,u8 y,const char *string,u8 ramoff,u8 sc,u8 dc,u8 coff){
	int i=0;
	char c;
	u8 t;
	u8 sc2,dc2;
    int off=ramoff<<6;//get our offset to the ram tile
	while(true){
		c=pgm_read_byte(&(string[i++]));		
		if(c == ' '){x++;continue;}
		if(c!=0){
		   sc2 = 0xFF;//trade white
		   dc2 = pgm_read_byte(&colormap[coff++]);
		   if(coff > 3){coff = 0;}

            if(c >= '0' && c <= '9')
			   c += 7;

			c=((c&127)-32);

			//c = (c+ALPHASTART-33)*64;


			for(u8 j=0;j<64;j++){//copy over the data		
			   t = pgm_read_byte(&GuiTiles[((c+ALPHASTART-33)*64)+j]);
			   if(t == sc){ram_tiles[off++] = dc;}
			   else if(t == sc2){ram_tiles[off++] = dc2;}
			   else                        {ram_tiles[off++] = t;}
			}
			vram[(y*30)+x] = ramoff++;
			x++;
			if(x>29){return ramoff;}//clip it to the screen
		}else{
			break;
		}
	}
	return ramoff;//return what ram tile offset we are at if we had management to care
}

