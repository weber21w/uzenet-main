#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "uzebox.h"
#include "ui_log.h"
u8 vram[86*24], payload[298];
u8 SpiRamReadU8(u8 bank,u16 address){assert(bank==1 && address<sizeof(payload));return payload[address];}
int main(int argc,char**argv){
    assert(argc==3); FILE*f=fopen(argv[1],"rb");assert(f);
    assert(fread(payload,1,sizeof(payload),f)==sizeof(payload));fclose(f);
    assert(payload[5]==6); memset(vram,32,sizeof(vram)); UiPairQr(126);
    for(unsigned y=0;y<46;y+=2) for(unsigned x=0;x<45;x++){
        u8 tile=vram[(y/2)*86+1+x];assert(tile==32||tile==219||tile==220||tile==223);
        if(x<4||x>=41||y<4||y>=42) assert(tile==219);
    }
    f=fopen(argv[2],"wb");assert(f);assert(fwrite(vram,1,sizeof(vram),f)==sizeof(vram));fclose(f);
    puts("PASS: production QR tile renderer and quiet zone");return 0;
}
