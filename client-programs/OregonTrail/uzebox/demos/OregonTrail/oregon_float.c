#include "oregon_float.h"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#else
#define PROGMEM
#define memcpy_P memcpy
#endif
#define TOP (1ULL<<39)
#define OVER (1ULL<<40)

void OregonFloatLoad(OregonFloat *v,const uint8_t b[5]){
    /* FAC is little endian: guard, four reversed stored mantissa bytes,
     * then three zero bytes. Avoid AVR's 32/64-bit assembly of this value. */
    memset(v,0,sizeof(*v));
    v->exponent=b[0];
    if(v->exponent){
        uint8_t *m=(uint8_t*)&v->mantissa;
        m[1]=b[4];m[2]=b[3];m[3]=b[2];m[4]=b[1]|128u;
        v->negative=b[1]>>7;
    }
}
/* FAC's five little-endian bytes are guard, mantissa low..high. Byte
 * arithmetic avoids unnecessary 64-bit shifts on AVR while retaining the
 * public exact40-bit value used by original-ROM regression vectors. */
static void shift_right(uint8_t m[5],uint8_t high){
    uint8_t carry=high?128u:0;
    for(uint8_t i=5;i;i--){
        uint8_t next=(m[i-1u]&1u)?128u:0;
        m[i-1u]=(m[i-1u]>>1)|carry;carry=next;
    }
}
static void shift_left(uint8_t m[5]){
    uint8_t carry=0;
    for(uint8_t i=0;i<5u;i++){
        uint8_t next=m[i]>>7;m[i]=(m[i]<<1)|carry;carry=next;
    }
}
static void normalize(OregonFloat *v,int16_t exponent){
    uint8_t *m=(uint8_t*)&v->mantissa;
    if(!(m[0]|m[1]|m[2]|m[3]|m[4]|m[5])){v->exponent=0;v->negative=0;return;}
    if(m[5]){shift_right(m,1);m[5]=0;exponent++;}
    while(!(m[4]&128u) && exponent>0){shift_left(m);exponent--;}
    if(exponent<=0){v->mantissa=0;v->negative=0;v->exponent=0;return;}
    v->exponent=(uint8_t)exponent;
}
static void rounded(OregonFloat *v){
    uint8_t *m=(uint8_t*)&v->mantissa;
    if(m[0]&128u)for(uint8_t i=1;i<6u;i++)if(++m[i])break;
    m[0]=0;normalize(v,v->exponent);
}
void OregonFloatStore(OregonFloat *v,uint8_t b[5]){
    rounded(v);b[0]=v->exponent;
    uint32_t m=(uint32_t)(v->mantissa>>8);
    for(uint8_t i=4;i>0;i--){b[i]=(uint8_t)m;m>>=8;}
    b[1]=(uint8_t)((b[1]&127u)|(v->negative?128u:0u));
}
static void add(OregonFloat *v,const uint8_t b[5],uint8_t subtract){
    OregonFloat other;OregonFloatLoad(&other,b);other.negative^=subtract;
    if(!v->exponent){*v=other;return;}
    if(!other.exponent)return;
    uint8_t *x=(uint8_t*)&v->mantissa,*y=(uint8_t*)&other.mantissa;
    uint8_t equal=v->exponent==other.exponent;
    int16_t e=v->exponent>other.exponent?v->exponent:other.exponent;
    uint8_t shift=(uint8_t)(e-v->exponent);
    if(shift>=40u)v->mantissa=0;else while(shift--)shift_right(x,0);
    shift=(uint8_t)(e-other.exponent);
    if(shift>=40u)other.mantissa=0;else while(shift--)shift_right(y,0);
    if(v->negative==other.negative){
        uint16_t carry=equal; /* ROM E855 retains the exponent-subtract carry. */
        for(uint8_t i=0;i<5u;i++){
            uint16_t n=(uint16_t)x[i]+y[i]+carry;x[i]=(uint8_t)n;carry=n>>8;
        }
        x[5]=(uint8_t)carry;
    }else{
        uint8_t reverse=0;
        for(uint8_t i=5;i;i--)if(x[i-1u]!=y[i-1u]){reverse=x[i-1u]<y[i-1u];break;}
        uint8_t borrow=0;
        for(uint8_t i=0;i<5u;i++){
            int16_t n=reverse?(int16_t)y[i]-x[i]-borrow:(int16_t)x[i]-y[i]-borrow;
            x[i]=(uint8_t)n;borrow=n<0;
        }
        if(reverse)v->negative=other.negative;
    }
    normalize(v,e);
}
void OregonFloatAdd(OregonFloat *v,const uint8_t b[5]){add(v,b,0);}
void OregonFloatSubtract(OregonFloat *v,const uint8_t b[5]){add(v,b,1);}
void OregonFloatMultiply(OregonFloat *v,const uint8_t b[5]){
    OregonFloat other;OregonFloatLoad(&other,b);
    int16_t exponent=(int16_t)v->exponent+other.exponent-128;
    uint8_t bytes[5];memcpy(bytes,&v->mantissa,5);uint8_t *product=(uint8_t*)&v->mantissa;
    uint8_t *coefficient=(uint8_t*)&other.mantissa;uint8_t nonzero=v->exponent && other.exponent;
    v->negative^=other.negative;v->mantissa=0;
    if(nonzero){
        uint8_t previous_carry=0;
        for(uint8_t i=0;i<5;i++){
            uint8_t multiplier=bytes[i];
            if(!multiplier){
                /* E9B0 jumps into E8DA with the previous group's carry.
                 * Its zero-byte shortcut shifts NINE bits after another
                 * shortcut (carry0), versus eight after a normal group. */
                uint8_t shifts=previous_carry?8u:9u;
                while(shifts--)shift_right(product,0);
                previous_carry=0;continue;
            }
            for(uint8_t bit=0;bit<8;bit++){
                uint16_t carry=0;
                if(multiplier&1u)for(uint8_t j=1;j<5;j++){
                    uint16_t sum=(uint16_t)product[j]+coefficient[j]+carry;
                    product[j]=(uint8_t)sum;carry=sum>>8;
                }
                shift_right(product,(uint8_t)carry);multiplier>>=1;
            }
            previous_carry=1;
        }
    }
    normalize(v,exponent);
}
void OregonFloatDivide(OregonFloat *v,const uint8_t b[5]){
    OregonFloat other;OregonFloatLoad(&other,b);rounded(v);
    if(!v->exponent || !other.exponent){v->mantissa=0;normalize(v,0);return;}
    int16_t e=(int16_t)v->exponent-other.exponent+129;
    uint32_t remainder=(uint32_t)(v->mantissa>>8),divisor=(uint32_t)(other.mantissa>>8);
    uint8_t shifted=remainder<divisor;
    uint8_t high=shifted?(remainder>>31):0;
    if(shifted){remainder<<=1;e--;}
    v->mantissa=0;uint8_t *q=(uint8_t*)&v->mantissa;
    for(uint8_t i=0;i<40u;i++){
        shift_left(q);
        if(high || remainder>=divisor){q[0]|=1u;remainder-=divisor;}
        high=(uint8_t)(remainder>>31);remainder<<=1;
    }
    /* ROM EAD5 retains two quotient-extension bits; its final left
     * normalization leaves one when the unnormalized ratio is below one. */
    q[0]&=shifted?128u:192u;v->negative^=other.negative;normalize(v,e);
}

void OregonFloatFromInteger(OregonFloat *v,int32_t integer){
    v->negative=integer<0;v->mantissa=(uint64_t)(integer<0?-(int64_t)integer:integer)<<8;
    normalize(v,160);
}
int32_t OregonFloatFloor(const OregonFloat *v){
    if(!v->exponent)return 0;
    uint8_t shift=168u-v->exponent;
    if(shift>=40u)return v->negative?-1:0;
    uint8_t m[5],fraction=0;memcpy(m,&v->mantissa,5);
    while(shift--){fraction|=m[0]&1u;shift_right(m,0);}
    uint32_t integer=0;
    for(uint8_t i=4;i;i--)integer=(integer<<8)|m[i-1u];
    if(v->negative){if(fraction)integer++;return (int32_t)(0u-integer);}
    return (int32_t)integer;
}

void OregonNumberInteger(uint8_t out[5],int32_t n){
    uint8_t negative=n<0,exponent=160;
    uint32_t m=negative?0u-(uint32_t)n:(uint32_t)n;
    if(!m){memset(out,0,5);return;}
    while(!(m&0x80000000UL)){m<<=1;exponent--;}
    out[0]=exponent;
    for(uint8_t i=4;i;i--){out[i]=(uint8_t)m;m>>=8;}
    out[1]=(out[1]&127u)|(negative?128u:0u);
}
int8_t OregonNumberCompare(const uint8_t a[5],const uint8_t b[5]){
    uint8_t an=a[0]?(a[1]&128u):0,bn=b[0]?(b[1]&128u):0;
    if(an!=bn)return an?-1:1;
    for(uint8_t i=0;i<5u;i++)if(a[i]!=b[i])return ((a[i]>b[i])!=!!an)?1:-1;
    return 0;
}
__attribute__((noinline)) void OregonNumberOperation(uint8_t out[5],const uint8_t a[5],const uint8_t b[5],uint8_t op){
    /* BASIC evaluates the right operand into FAC for multiplication. The
     * ROM's zero-byte shortcut makes that operand order observable. */
    if(op==2u){const uint8_t *left=a;a=b;b=left;}
    OregonFloat v;OregonFloatLoad(&v,a);
    if(op==0)OregonFloatAdd(&v,b);
    else if(op==1)OregonFloatSubtract(&v,b);
    else if(op==2)OregonFloatMultiply(&v,b);
    else OregonFloatDivide(&v,b);
    OregonFloatStore(&v,out);
}
static __attribute__((noinline,noclone)) void decimal_step(OregonFloat *v,uint8_t divide){
    uint8_t stored[5],ten[5];OregonFloatStore(v,stored);OregonFloatLoad(v,stored);
    OregonNumberInteger(ten,10);
    if(divide)OregonFloatDivide(v,ten);
    else{
        /* EA39 uses4*x+x then doubles, avoiding E97F's byte shortcut. */
        uint8_t *m=(uint8_t*)&v->mantissa;uint16_t carry=0;
        for(uint8_t i=0;i<5;i++){uint16_t n=(uint16_t)m[i]*10u+carry;m[i]=(uint8_t)n;carry=n>>8;}
        while(carry){shift_right(m,carry&1u);carry>>=1;v->exponent++;}
    }
}
static uint32_t text_digits(const uint8_t value[5],int8_t *decimal_scale){
    if(!value[0]){*decimal_scale=0;return 0;}
    /* ED0A/ED0F/ED14 and EE64, from the original FOUT. EA39/EA55
     * round the incoming FAC before multiplying/dividing by ten. */
    static const uint8_t limits[4][5] PROGMEM={
        {0x9b,0x3e,0xbc,0x1f,0xfd},{0x9e,0x6e,0x6b,0x27,0xfd},
        {0x9e,0x6e,0x6b,0x28,0x00},{0x80,0x00,0x00,0x00,0x00}
    };
    uint8_t low[5],high[5],n[5];memcpy_P(low,limits[0],5);memcpy_P(high,limits[1],5);
    OregonFloat f;OregonFloatLoad(&f,value);int8_t scale=0;
    if(f.exponent<=128u){memcpy_P(n,limits[2],5);OregonFloatMultiply(&f,n);scale=-9;}
    for(;;){
        OregonFloat copy=f;OregonFloatStore(&copy,n);int8_t upper=OregonNumberCompare(n,high);
        if(!upper)break;
        if(upper>0){decimal_step(&f,1);scale++;continue;}
        if(OregonNumberCompare(n,low)<=0){decimal_step(&f,0);scale--;continue;}
        memcpy_P(n,limits[3],5);OregonFloatAdd(&f,n);break;
    }
    uint32_t digits=(uint32_t)OregonFloatFloor(&f);
    /* FOUT strips decimal trailing zeroes before FIN reads the text. */
    while(digits && digits%10u==0){digits/=10u;scale++;}
    *decimal_scale=scale;return digits;
}
void OregonNumberTextRoundtrip(uint8_t out[5],const uint8_t value[5]){
    int8_t scale;uint32_t digits=text_digits(value,&scale);OregonFloat f;
    OregonFloatFromInteger(&f,(int32_t)digits);
    while(scale<0){decimal_step(&f,1);scale++;}
    while(scale>0){decimal_step(&f,0);scale--;}
    OregonFloatStore(&f,out);
}
void OregonNumberToText(char out[16],const uint8_t value[5]){
    int8_t scale;uint32_t digits=text_digits(value,&scale);char reversed[10];uint8_t length=0,n=0;
    do{reversed[length++]=(char)('0'+digits%10u);digits/=10u;}while(digits);
    int8_t point=(int8_t)length+scale;
    if(point>=-1 && point<=9){
        if(point<=0){out[n++]='.';for(int8_t i=point;i<0;i++)out[n++]='0';}
        for(uint8_t i=0;i<length;i++){
            if(i && i==point)out[n++]='.';
            out[n++]=reversed[length-1u-i];
        }
        for(int8_t i=length;i<point;i++)out[n++]='0';
    }else{
        out[n++]=reversed[length-1u];
        if(length>1u)out[n++]='.';
        for(uint8_t i=1;i<length;i++)out[n++]=reversed[length-1u-i];
        out[n++]='E';int8_t exponent=point-1;out[n++]=exponent<0?'-':'+';
        if(exponent<0)exponent=-exponent;
        out[n++]=(char)('0'+exponent/10);out[n++]=(char)('0'+exponent%10);
    }
    if(!value[0]){out[0]='0';n=1;}
    out[n]=0;
}
void OregonNumberFromText(uint8_t out[5],const char *text){
    OregonFloat f;OregonFloatFromInteger(&f,0);uint8_t negative=0,decimal=0;int8_t places=0,exponent=0;
    while(*text==' ')text++;
    if(*text=='-' || *text=='+'){negative=*text=='-';text++;}
    for(;;){
        if(*text==' '){text++;continue;}
        if(*text>='0' && *text<='9'){
            decimal_step(&f,0);uint8_t digit[5],stored[5];OregonFloatStore(&f,stored);OregonFloatLoad(&f,stored);
            OregonNumberInteger(digit,*text++-'0');OregonFloatAdd(&f,digit);places+=decimal;continue;
        }
        if(*text=='.' && !decimal){decimal=1;text++;continue;}
        break;
    }
    if(*text=='E'){
        text++;while(*text==' ')text++;uint8_t sign=0;
        if(*text=='-' || *text=='+'){sign=*text=='-';text++;}
        while(*text>='0' && *text<='9'){exponent=exponent*10+(*text++-'0');if(exponent>99)break;}
        if(sign)exponent=-exponent;
    }
    exponent-=places;
    while(exponent<0){decimal_step(&f,1);exponent++;}
    while(exponent>0){decimal_step(&f,0);exponent--;}
    f.negative=negative;OregonFloatStore(&f,out);
}
