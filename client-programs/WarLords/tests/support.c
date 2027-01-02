#include <assert.h>
#include <string.h>
#include <uzebox.h>
u8 vram[768],ram_tiles[1536],spi[65536];
struct SpriteStruct sprites[4];
volatile uint8_t uart_rx_faults;
uint16_t test_fields;u16 test_pads[2];
uint8_t UCSR0A,UCSR0B,UCSR0C,UBRR0H,UBRR0L,PORTA,DDRA,PORTD,DDRD;
void SetTile(u8 x,u8 y,u8 t){assert(x<32 && y<24);vram[y*32+x]=(u8)(t+RAM_TILES_COUNT);}
void ClearVram(void){memset(vram,RAM_TILES_COUNT,sizeof vram);}
void SetUserRamTilesCount(u8 n){assert(n==8);}
void WaitVsync(u8 n){test_fields+=n;}
static const u16 *field_script;static u8 field_script_count;
void Test_FieldReads(const u16 *values,u8 count){field_script=values;field_script_count=count;}
u16 GetVsyncCounter(void){if(field_script_count){field_script_count--;return *field_script++;}return test_fields;}
u16 ReadJoypad(u8 p){return p<2?test_pads[p]:0;}
void SetTileTable(const char*p){(void)p;}void SetSpritesTileTable(const char*p){(void)p;}
void SetFontTilesIndex(u8 n){(void)n;}void SetUserPreVsyncCallback(void(*f)(void)){(void)f;}
void FadeIn(u8 n,bool b){(void)n;(void)b;}
void SetSpriteVisibility(bool b){(void)b;}
void Print(u8 x,u8 y,PGM_P p){(void)x;(void)y;(void)p;}
void PrintByte(u8 x,u8 y,u8 n,bool b){(void)x;(void)y;(void)n;(void)b;}
void PrintChar(u8 x,u8 y,char c){(void)x;(void)y;(void)c;}
u8 SpiRamInit(void){return 1;}
u8 mmc_init(u8*p){(void)p;return 0;}
void SpiRamWriteFrom(u8 bank,u16 a,void*p,u16 n){assert(bank==0 && (unsigned)a+n<=sizeof spi);memcpy(spi+a,p,n);}
void SpiRamReadInto(u8 bank,u16 a,void*p,u16 n){assert(bank==0 && (unsigned)a+n<=sizeof spi);memcpy(p,spi+a,n);}
u16 SpiRamReadU16(u8 bank,u16 a){(void)bank;u16 n;memcpy(&n,spi+a,2);return n;}

void SpiRamWriteU16(u8 bank,u16 a,u16 n){(void)bank;memcpy(spi+a,&n,2);}
void SetUserPostVsyncCallback(void(*f)(void)){(void)f;}

u8 SpiRamReadU8(u8 bank,u16 a){(void)bank;return spi[a];}

void SpiRamWriteU8(u8 bank,u16 a,u8 n){(void)bank;spi[a]=n;}
