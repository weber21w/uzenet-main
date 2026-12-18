/* Offline Wolf3D IMF / AdLib SFX renderer. No part of this tool enters the ROM.
 * Nuked OPL3 remains in OPL2 compatibility mode. Output: signed LE16 mono.
 * IMF timing follows ID_SD.C (700 Hz); AdLib effect notes run at 140 Hz. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "vendor/nuked-opl3/opl3.h"
static opl3_chip chip;
static const uint32_t rate=45540; /* exact 3x the game's 15180 Hz */
static uint64_t ticks, samples;
static uint16_t le16(const uint8_t *p){return p[0]|((uint16_t)p[1]<<8);}
static uint32_t le32(const uint8_t *p){return le16(p)|((uint32_t)le16(p+2)<<16);}
static void advance(FILE *out,unsigned n,unsigned hz){
    ticks+=n;uint64_t target=ticks*rate/hz;
    while(samples<target){
        int16_t stereo[2];OPL3_GenerateResampled(&chip,stereo);
        int v=((int32_t)stereo[0]+stereo[1])/2;
        fputc(v&255,out);fputc((v>>8)&255,out);samples++;
    }
}
int main(int argc,char **argv){
    if(argc!=4){fprintf(stderr,"Usage: render_opl imf|sfx input output.pcm\n");return 2;}
    FILE *in=fopen(argv[2],"rb");if(!in)return 2;
    fseek(in,0,SEEK_END);long size=ftell(in);rewind(in);
    if(size<2||size>1000000){fclose(in);return 2;}
    uint8_t *data=malloc(size);if(!data||fread(data,1,size,in)!=(size_t)size)return 2;fclose(in);
    FILE *out=fopen(argv[3],"wb");if(!out)return 2;
    OPL3_Reset(&chip,rate);OPL3_WriteReg(&chip,1,0x20);OPL3_WriteReg(&chip,0xbd,0);
    if(!strcmp(argv[1],"imf")){
        unsigned length=le16(data);if(!length||length%4||length+2>(unsigned)size)return 3;
        /* Preserve the first pass as intro, loop the second with warmed-up OPL state. */
        for(unsigned pass=0;pass<2;pass++){
            for(unsigned p=2;p<length+2;p+=4){
                OPL3_WriteReg(&chip,data[p],data[p+1]);advance(out,le16(data+p+2),700);
            }
            printf("%llu\n",(unsigned long long)samples);
        }
    }else if(!strcmp(argv[1],"sfx")){
        if(size<23)return 3;unsigned length=le32(data);if(!length||length+23>(unsigned)size)return 3;
        const uint8_t regs[]={0x20,0x40,0x60,0x80,0xe0};
        for(unsigned i=0;i<5;i++){
            OPL3_WriteReg(&chip,regs[i],data[6+i*2]);
            OPL3_WriteReg(&chip,regs[i]+3,data[7+i*2]);
        }
        OPL3_WriteReg(&chip,0xc0,0); /* original driver ignores instrument nConn */
        for(unsigned p=23;p<23+length;p++){
            if(data[p]){OPL3_WriteReg(&chip,0xa0,data[p]);OPL3_WriteReg(&chip,0xb0,((data[22]&7)<<2)|0x20);}
            else OPL3_WriteReg(&chip,0xb0,0);
            advance(out,1,140);
        }
        OPL3_WriteReg(&chip,0xb0,0);advance(out,21,140);
    }else return 2;
    free(data);if(fclose(out))return 4;return 0;
}
