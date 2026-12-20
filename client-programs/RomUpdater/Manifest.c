#include <avr/pgmspace.h>
#include "Manifest.h"
#include "Source.h"
#include "RomUpdater.h"
#include "spiram.h"
#include <string.h>
#include <stdlib.h>
static u16 pos,end;
static u16 count;
static u8 binary;
static char peek(void){ return pos<end ? SpiRamReadU8(1,MANIFEST_BASE+pos) : 0; }
static void ws(void){ while(peek()==' '||peek()=='\r'||peek()=='\n'||peek()=='\t') ++pos; }
static u8 take(char c){ ws(); if(peek()!=c) return 0; ++pos; return 1; }
static u8 string(char *out,u8 cap){
    u8 n=0;
    if(!take('"')) return 0;
    while(peek()!='"'){
        char c=peek(); ++pos;
        if(c=='\\'){ c=peek(); ++pos; if(c!='/'&&c!='"'&&c!='\\') return 0; }
        if(c<32||c>126||n+1>=cap) return 0;
        out[n++]=c;
    }
    ++pos; out[n]=0; return 1;
}
static u8 number(u32 *out){
    u32 v=0; u8 n=0; ws();
    if(peek()=='0'){ ++pos; *out=0; return 1; }
    while(peek()>='0'&&peek()<='9'){
        u8 d=peek()-'0'; ++pos;
        if(v>429496729UL || (v==429496729UL && d>5)) return 0;
        v=v*10+d; ++n;
    }
    *out=v; return n!=0;
}
static void put32(u8 *p,u32 v){ for(u8 i=0;i<4;i++){ p[i]=v; v>>=8; } }
static u8 entry(void){
    char key[16],value[128],id[9]={0},file[13]={0},title[29]={0};
    u32 build=0,size=0,crc=0;
    u8 seen=0,bit;
    if(count>=64 || !take('{')) return 0;
    do{
        if(!string(key,sizeof(key))||!take(':')) return 0;
        if(!strcmp_P(key,PSTR("build"))||!strcmp_P(key,PSTR("file_size"))){
            u32 n; if(!number(&n)) return 0;
            if(!strcmp_P(key,PSTR("build"))){ bit=2;build=n; }else{ bit=4;size=n; }
        }else{
            if(!string(value,sizeof(value))) return 0;
            if(!strcmp_P(key,PSTR("id"))){ bit=1; if(strlen(value)!=8) return 0; strcpy(id,value); }
            else if(!strcmp_P(key,PSTR("file_name"))){ bit=8; if(strlen(value)>12) return 0; for(u8 i=0;value[i];i++)if(value[i]>='a'&&value[i]<='z')value[i]-=32; strcpy(file,value); }
            else if(!strcmp_P(key,PSTR("title"))){ bit=16; if(strlen(value)>28) return 0; strcpy(title,value); }
            else if(!strcmp_P(key,PSTR("crc32"))){
                bit=32; if(strlen(value)!=8) return 0;
                for(u8 i=0;i<8;i++){
                    char c=value[i]; u8 d;
                    if(c>='0'&&c<='9') d=c-'0'; else if(c>='a'&&c<='f') d=c-'a'+10;
                    else if(c>='A'&&c<='F') d=c-'A'+10; else return 0;
                    crc=(crc<<4)|d;
                }
            }else if(!strcmp_P(key,PSTR("download_url"))){
                bit=64; if(!value[0]) return 0;
                for(u8 i=0;value[i];i++) if(value[i]<=32||value[i]=='"'||value[i]=='\\'||value[i]=='#') return 0;
                SpiRamWriteFrom(0,URL_BASE+(u16)count*128,value,strlen(value)+1);
            }else return 0;
        }
        if(seen&bit) return 0; seen|=bit;
    }while(take(','));
    if(!take('}')||seen!=127||size<61952UL||size>2147483647UL||!title[0]) return 0;
    /* Refuse duplicate identities and destination files. */
    for(u16 i=0;i<count;i++){
        char prev[13];
        SpiRamReadInto(0,META_BASE+(u16)i*24,prev,8);
        if(!memcmp(prev,id,8)) return 0;
        SpiRamReadInto(0,0x4800u+(u16)i*64+22,prev,13);
        if(!strcmp(prev,file)) return 0;
    }
    u8 packet[67]; u8 fn=strlen(file),tn=strlen(title);
    packet[0]='E';packet[1]=count;packet[2]=0;packet[3]=0;memcpy(packet+4,id,8);
    put32(packet+12,build);put32(packet+16,size);put32(packet+20,crc);
    packet[24]=fn;packet[25]=tn;memcpy(packet+26,file,fn);memcpy(packet+26+fn,title,tn);
    Source_Frame(packet,26+fn+tn);
    SpiRamWriteFrom(0,META_BASE+(u16)count*24,packet+4,20);
    ++count; return 1;
}
static u8 parse_binary(u16 length){
    u8 rec[64],packet[67];
    SpiRamReadInto(1,0,rec,10);
    if(memcmp(rec,"RUCAT3\0\0",8))return 0;
    u16 n=rec[8]|((u16)rec[9]<<8);
    if(n>US_ROM_MAX_ENTRIES || length!=10u+n*64u)return 0;
    binary=1;
    for(count=0;count<n;count++){
        SpiRamReadInto(1,10u+count*64u,rec,64);
        if(rec[34] || rec[63] || rec[21] || (rec[20]&~7u))return 0;
        for(u16 j=0;j<count;j++){
            char old[13];SpiRamReadInto(0,0x4800u+j*64u,old,8);
            if(!memcmp(old,rec,8))return 0;
            SpiRamReadInto(0,0x4800u+j*64u+22u,old,13);
            if(!strcmp(old,(char *)rec+22))return 0;
        }
        u8 fn=strlen((char *)rec+22),tn=strlen((char *)rec+35);
        packet[0]='E';packet[1]=count;packet[2]=count>>8;packet[3]=rec[20];
        memcpy(packet+4,rec,12);memcpy(packet+16,rec+16,4);memcpy(packet+20,rec+12,4);
        packet[24]=fn;packet[25]=tn;memcpy(packet+26,rec+22,fn);memcpy(packet+26+fn,rec+35,tn);
        Source_Frame(packet,26+fn+tn);
        if(RomUpdater_Count()!=count+1)return 0;
    }
    u8 done[3]={'L',(u8)count,(u8)(count>>8)};Source_Frame(done,3);
    return RomUpdater_CatalogReady();
}
u8 Manifest_Parse(u16 length){
    char key[16],value[32];u8 seen=0;
    pos=0;end=length;count=0;binary=0;
    if(SpiRamReadU8(1,0)=='R') return parse_binary(length);
    if(!length||length>MANIFEST_MAX||!take('{')) return 0;
    do{
        if(!string(key,sizeof(key))||!take(':')) return 0;
        if(!strcmp_P(key,PSTR("format"))){
            if((seen&1)||!string(value,sizeof(value))||strcmp_P(value,PSTR("UZENET-ROM-MANIFEST"))) return 0;seen|=1;
        }else if(!strcmp_P(key,PSTR("format_version"))){
            u32 v;if((seen&2)||!number(&v)||v!=1) return 0;seen|=2;
        }else if(!strcmp_P(key,PSTR("roms"))){
            if((seen&4)||!take('[')) return 0;seen|=4;
            if(!take(']')){ do{ if(!entry()) return 0; }while(take(',')); if(!take(']')) return 0; }
        }else return 0;
    }while(take(','));
    if(!take('}')||seen!=7) return 0; ws(); if(pos!=end) return 0;
    u8 done[3]={'L',(u8)count,(u8)(count>>8)};Source_Frame(done,3);return RomUpdater_CatalogReady();
}
u16 Manifest_Find(const u8 *id,u32 build){
    u8 meta[12];
    for(u16 i=0;i<count;i++){
        SpiRamReadInto(0,META_BASE+(u16)i*24,meta,12);
        u32 b=(u32)meta[8]|((u32)meta[9]<<8)|((u32)meta[10]<<16)|((u32)meta[11]<<24);
        if(!memcmp(meta,id,8)&&b==build) return i;
    }
    return 65535;
}

u8 Manifest_DownloadInfo(const u8 *id,u32 build,char *url,u32 *size){
    if(!binary){
        u16 i=Manifest_Find(id,build);if(i==65535u)return 0;
        u8 meta[20];SpiRamReadInto(0,META_BASE+i*24u,meta,20);
        *size=(u32)meta[12]|((u32)meta[13]<<8)|((u32)meta[14]<<16)|((u32)meta[15]<<24);
        SpiRamReadInto(0,URL_BASE+i*128u,url,128);url[127]=0;return 1;
    }
    for(u16 i=0;i<count;i++){
        u8 rec[35];SpiRamReadInto(0,0x4800u+i*64u,rec,35);
        u32 b=(u32)rec[8]|((u32)rec[9]<<8)|((u32)rec[10]<<16)|((u32)rec[11]<<24);
        if(!memcmp(rec,id,8)&&b==build){
            *size=(u32)rec[16]|((u32)rec[17]<<8)|((u32)rec[18]<<16)|((u32)rec[19]<<24);
            memcpy(url,rec+22,13);return 1;
        }
    }
    return 0;
}
