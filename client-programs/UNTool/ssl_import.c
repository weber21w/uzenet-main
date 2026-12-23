#include "ssl_import.h"
#include "platform_sd.h"
#include "spiram.h"
#include "flash_text.h"
#include <string.h>

/* Small sequential reader: SD errors are distinct from the expected EOF. */
typedef struct {u16 left; u8 at,count,error,data[64];} Reader;
typedef struct {u16 count,expected,length;u8 first,length_bytes;} Der;
typedef struct {u8 bits,padding,ended;u16 value,count;Der der;} Base64;
static u8 space(s16 c){return c==' '||c=='\t'||c=='\r'||c=='\n';}
static s16 get(Reader* r){
    if(r->at==r->count){
        if(!r->left)return -1;
        r->count=r->left>sizeof(r->data)?sizeof(r->data):r->left;r->at=0;
        if(EspSdRead(r->data,r->count)!=r->count){r->error=1;return -1;}
        r->left-=r->count;
    }
    return r->data[r->at++];
}
static s16 next(Reader* r){s16 c;do{c=get(r);}while(space(c));return c;}
static u8 match(Reader* r,PGM_P text){
    u8 c;while((c=pgm_read_byte(text++)))if(next(r)!=c)return 0;
    return 1;
}
static u8 write_byte(u16* used,u8 value){
    if(*used>=UZENET_CERT_MAX_SIZE)return 0;
    SpiRamWriteU8(SSL_IMPORT_BANK,SSL_IMPORT_BASE+(*used)++,value);return 1;
}
static u8 write_text(u16* used,PGM_P text){
    u8 c;while((c=pgm_read_byte(text++)))if(!write_byte(used,c))return 0;
    return 1;
}
static void put16(u16 address,u16 value){
    SpiRamWriteU8(SSL_IMPORT_BANK,address,value);
    SpiRamWriteU8(SSL_IMPORT_BANK,address+1,value>>8);
}
static u8 digit(u8 c){
    if(c>='A'&&c<='Z')return c-'A';
    if(c>='a'&&c<='z')return c-'a'+26;
    if(c>='0'&&c<='9')return c-'0'+52;
    return c=='+'?62:c=='/'?63:255;
}
/* Check Base64 padding and the outer DER sequence length, not cryptographic
 * authenticity. Only the subsequent mutual TLS/Room proof verifies identity. */
static u8 der_byte(Der* d,u8 c){
    if(!d->count){if(c!=0x30)return 0;}
    else if(d->count==1){
        if(c<128){d->expected=2+c;d->first=1;}
        else{d->length_bytes=c&127;if(!d->length_bytes||d->length_bytes>2)return 0;}
    }else if(!d->first){
        if(d->count==2&&!c)return 0;
        d->length=(d->length<<8)|c;
        if(!--d->length_bytes){
            if(d->length<128||d->length>UZENET_CERT_MAX_SIZE)return 0;
            d->expected=d->count+1+d->length;d->first=1;
        }
    }
    d->count++;return !d->first||d->count<=d->expected;
}
/* Produce at most one decoded byte for each input character. */
static u8 b64_byte(Base64* b,u8 c,s16* out){
    *out=-1;
    if(c=='='){
        if(b->bits!=2&&b->bits!=4)return 0;
        if(b->value||++b->padding>2)return 0;
        b->ended=1;return 1;
    }
    u8 value=digit(c);if(value==255||b->ended)return 0;
    b->value=(b->value<<6)|value;b->bits+=6;b->count++;
    if(b->bits>=8){
        b->bits-=8;*out=b->value>>b->bits;
        b->value&=(1u<<b->bits)-1;
    }
    return 1;
}
static u8 b64_end(const Base64* b){
    if(!b->count)return 0;
    return b->bits==0?!b->padding:b->bits==2?b->padding==1:b->bits==4&&b->padding==2;
}
static SslImportResult bundle(Reader* r,s16 first,u8 encoded,UzenetCertImages* images){
    Base64 b={0};u16 used=0;s16 c=first;
    while(c>=0){
        if(encoded){
            s16 out;
            if(!space(c)){
                if(!b64_byte(&b,c,&out))return SSL_IMPORT_FORMAT;
                if(out>=0&&!write_byte(&used,out))return SSL_IMPORT_SIZE;
            }
        }else if(!write_byte(&used,c))return SSL_IMPORT_SIZE;
        c=get(r);
    }
    if(r->error)return SSL_IMPORT_IO;
    if(encoded&&!b64_end(&b))return SSL_IMPORT_FORMAT;
    return UzenetCertValidateSpi(SSL_IMPORT_BANK,SSL_IMPORT_BASE,used,images)==UZCERT_OK?SSL_IMPORT_OK:SSL_IMPORT_FORMAT;
}
static SslImportResult pem(Reader* r,UzenetCertImages* images){
    u16 used=0;u8 seen=0;
    /* First '-' has already been consumed. Accept either cert/key order. */
    do{
        if(!match(r,PSTR("----BEGIN")))return SSL_IMPORT_FORMAT;
        s16 c=next(r);u8 kind,key_fmt=0;
        if(c=='C'){
            kind=2;if(!match(r,PSTR("ERTIFICATE-----")))return SSL_IMPORT_FORMAT;
        }else if(c=='E'){
            kind=3;key_fmt=2;if(!match(r,PSTR("CPRIVATEKEY-----")))return SSL_IMPORT_FORMAT;
        }else if(c=='R'){
            kind=3;if(!match(r,PSTR("SAPRIVATEKEY-----")))return SSL_IMPORT_FORMAT;
        }else if(c=='P'){
            kind=3;key_fmt=1;if(!match(r,PSTR("RIVATEKEY-----")))return SSL_IMPORT_FORMAT;
        }else return SSL_IMPORT_FORMAT; /* Password-protected keys are unsupported. */
        u8 flag=kind==2?1:2;if(seen&flag)return SSL_IMPORT_FORMAT;seen|=flag;
        u16 start=used;if((u32)used+12>=UZENET_CERT_MAX_SIZE)return SSL_IMPORT_SIZE;
        used+=12;
        PGM_P begin=kind==2?PSTR("-----BEGIN CERTIFICATE-----\n"):key_fmt==2?PSTR("-----BEGIN EC PRIVATE KEY-----\n"):key_fmt==1?PSTR("-----BEGIN PRIVATE KEY-----\n"):PSTR("-----BEGIN RSA PRIVATE KEY-----\n");
        PGM_P end=kind==2?PSTR("-----END CERTIFICATE-----\n"):key_fmt==2?PSTR("-----END EC PRIVATE KEY-----\n"):key_fmt==1?PSTR("-----END PRIVATE KEY-----\n"):PSTR("-----END RSA PRIVATE KEY-----\n");
        if(!write_text(&used,begin))return SSL_IMPORT_SIZE;
        Base64 b={0};u8 column=0;
        while((c=next(r))>=0&&c!='-'){
            s16 out;if(!b64_byte(&b,c,&out)|| (out>=0&&!der_byte(&b.der,out)))return SSL_IMPORT_FORMAT;
            if(!write_byte(&used,c))return SSL_IMPORT_SIZE;
            if(++column==64){if(!write_byte(&used,'\n'))return SSL_IMPORT_SIZE;column=0;}
        }
        if(c!='-'||!b64_end(&b)||!b.der.first||b.der.count!=b.der.expected)return SSL_IMPORT_FORMAT;
        if(!match(r,kind==2?PSTR("----ENDCERTIFICATE-----"):key_fmt==2?PSTR("----ENDECPRIVATEKEY-----"):key_fmt==1?PSTR("----ENDPRIVATEKEY-----"):PSTR("----ENDRSAPRIVATEKEY-----")))return SSL_IMPORT_FORMAT;
        if(column&&!write_byte(&used,'\n'))return SSL_IMPORT_SIZE;
        if(!write_text(&used,end))return SSL_IMPORT_SIZE;
        u16 size=used-start-12;
        while(used&3)if(!write_byte(&used,0xFF))return SSL_IMPORT_SIZE;
        u16 address=SSL_IMPORT_BASE+start;
        put16(address,0xF1F1);put16(address+2,1);put16(address+4,used-start-8);put16(address+6,0);
        put16(address+8,kind);put16(address+10,size);
        if(kind==2){images->cert_address=address;images->cert_size=used-start;}
        else{images->key_address=address;images->key_size=used-start;}
        c=next(r);
        if(c<0)break;
        if(c!='-')return SSL_IMPORT_FORMAT;
    }while(1);
    if(r->error)return SSL_IMPORT_IO;
    return !(seen&1)?SSL_IMPORT_MISSING_CERT:!(seen&2)?SSL_IMPORT_MISSING_KEY:SSL_IMPORT_OK;
}
SslImportResult SslImportRead(UzenetCertImages* images){
    Reader r={0};SslImportResult result;
    if(!images)return SSL_IMPORT_FORMAT;
    memset(images,0,sizeof(*images));
    if(!EspSdOpen(SSL_IMPORT_PATH))return SSL_IMPORT_NOT_FOUND;
    /* Size is authoritative: a failed/short sector read cannot look like EOF. */
    u32 size=EspSdFileSizeByRead(SSL_IMPORT_PATH);
    if(!size||size>SSL_IMPORT_FILE_MAX)return SSL_IMPORT_SIZE;
    r.left=size;
    s16 c=next(&r);
    if(c==0xEF){
        if(get(&r)!=0xBB||get(&r)!=0xBF)c=-2;
        else c=next(&r);
    }
    if(c==-2)result=SSL_IMPORT_FORMAT;
    else if(c=='-')result=pem(&r,images);
    else result=bundle(&r,c,c!='U',images);
    if(r.error)result=SSL_IMPORT_IO;
    volatile u8* p=r.data;for(u8 n=0;n<sizeof(r.data);n++)p[n]=0;
    if(result!=SSL_IMPORT_OK){memset(images,0,sizeof(*images));SslImportClear();}
    return result;
}
void SslImportClear(void){
    for(u16 n=0;n<UZENET_CERT_MAX_SIZE;n++)SpiRamWriteU8(SSL_IMPORT_BANK,SSL_IMPORT_BASE+n,0);
}
PGM_P SslImportResultText(SslImportResult result){
    static const char text[] PROGMEM=
        "Identity file format checked\0"
        "SSL.CRT not found in SD root\0"
        "SSL.CRT too large / empty (max 8 KiB)\0"
        "SSL.CRT SD read failed\0"
        "Invalid SSL.CRT / unsupported key format\0"
        "SSL.CRT is missing the client certificate\0"
        "SSL.CRT is missing the private key\0"
        "Need at least 128 KiB working SPI RAM";
    return FlashText(text,result,7);
}
