/* Minimal ATmega644 instruction runner for checking translated game code on
 * the host: no peripherals, data space 0x0000-0x10ff. GPL-3.0-or-later. */
#include <stdint.h>
#include <string.h>
uint16_t flash[32768];uint16_t ring[4096];uint32_t ringn;uint8_t mem[0x1200];uint32_t cycles,steps;uint32_t fault;
#define R mem
#define S mem[0x5f]
#define SPL_ mem[0x5d]
#define SPH_ mem[0x5e]
static uint8_t rd(uint16_t a){if(a>=0x1100){fault=0x10000|a;return 0;}return mem[a];}
static void wr(uint16_t a,uint8_t v){if(a>=0x1100||a<0x5d){fault=0x20000|a;return;}mem[a]=v;}
static void fl(uint8_t m,uint8_t v){S=(S&~m)|v;}
static uint8_t nzs(uint8_t r,uint8_t v){uint8_t f=0;if(!r)f|=2;if(r&128)f|=4;if(v)f|=8;if(((f>>2)^(f>>3))&1)f|=16;return f;}
static uint8_t add(uint8_t a,uint8_t b,uint8_t c){uint16_t r=a+b+c;uint8_t q=r;uint8_t v=(~(a^b)&(a^q))>>7;fl(0x3f,nzs(q,v)|(r>>8)|((((a&15)+(b&15)+c)&16)?32:0));return q;}
static uint8_t sub(uint8_t a,uint8_t b,uint8_t c,int keepz){uint8_t q=a-b-c;uint8_t v=((a^b)&(a^q))>>7;uint8_t f=nzs(q,v)|((uint16_t)b+c>a)|(((b&15)+c>(a&15))?32:0);if(keepz&&!q&&!(S&2))f&=~2;fl(0x3f,f);return q;}
static uint8_t lg(uint8_t q){fl(0x1e,nzs(q,0));return q;}
static void push(uint8_t v){uint16_t s=SPL_|SPH_<<8;wr(s,v);s--;SPL_=s;SPH_=s>>8;}
static uint8_t pop(void){uint16_t s=(SPL_|SPH_<<8)+1;SPL_=s;SPH_=s>>8;return rd(s);}
static int two(uint16_t o){return (o&0xfe0e)==0x940c||(o&0xfe0e)==0x940e||(o&0xfc0f)==0x9000;}
#define W(n) (R[n]|R[(n)+1]<<8)
static void sw(int n,uint16_t v){R[n]=v;R[n+1]=v>>8;}
/* call the word address pc; returns 0 when it has returned */
uint32_t run(uint16_t pc,uint32_t limit){
    uint16_t stop=SPL_|SPH_<<8;push(0xff);push(0xff);fault=0;
    for(uint32_t n=0;n<limit;n++){
        uint16_t o=flash[pc&32767];uint16_t at=pc++;if(!at)return fault=0x60000000u;ring[ringn++&4095]=at;steps++;cycles++;
        int d=o>>4&31,r=(o&15)|(o>>5&16),di=16+(o>>4&15);uint8_t k=(o&15)|(o>>4&0xf0);
        switch(o>>12){
        case 0:
            if(!o)break;
            if((o&0xff00)==0x100){R[(o>>4&15)*2]=R[(o&15)*2];R[(o>>4&15)*2+1]=R[(o&15)*2+1];break;}
            if((o&0xfc00)==0x400){sub(R[d],R[r],S&1,1);break;}
            if((o&0xfc00)==0x800){R[d]=sub(R[d],R[r],S&1,1);break;}
            if((o&0xfc00)==0xc00){R[d]=add(R[d],R[r],0);break;}
            goto bad;
        case 1:
            if((o&0xc00)==0){if(R[d]==R[r]){int t=two(flash[pc]);pc+=1+t;cycles+=1+t;}break;}
            if((o&0xc00)==0x400){sub(R[d],R[r],0,0);break;}
            if((o&0xc00)==0x800){R[d]=sub(R[d],R[r],0,0);break;}
            R[d]=add(R[d],R[r],S&1);break;
        case 2:
            switch(o>>10&3){case 0:R[d]=lg(R[d]&R[r]);break;case 1:R[d]=lg(R[d]^R[r]);break;case 2:R[d]=lg(R[d]|R[r]);break;default:R[d]=R[r];}break;
        case 3:sub(R[di],k,0,0);break;
        case 4:R[di]=sub(R[di],k,S&1,1);break;
        case 5:R[di]=sub(R[di],k,0,0);break;
        case 6:R[di]=lg(R[di]|k);break;
        case 7:R[di]=lg(R[di]&k);break;
        case 8:case 10:{int q=(o&7)|(o>>7&0x18)|(o>>8&0x20);uint16_t a=(o&8?W(28):W(30))+q;cycles++;if(o&0x200)wr(a,R[d]);else R[d]=rd(a);break;}
        case 9:
            if((o&0xfc00)==0x9c00){uint16_t p=R[d]*R[r];sw(0,p);fl(3,(p>>15)|(p?0:2));cycles++;break;}
            if((o&0xfe00)==0x9000||(o&0xfe00)==0x9200){
                int st=o&0x200,m=o&15;uint16_t a;cycles++;
                if(m==0){a=flash[pc++];if(st)wr(a,R[d]);else R[d]=rd(a);break;}
                if(m==15){if(st)push(R[d]);else R[d]=pop();break;}
                if(!st&&(m==4||m==5)){a=W(30);uint16_t w=flash[a>>1];cycles++;R[d]=a&1?w>>8:w;if(m==5)sw(30,a+1);break;}
                {int b=m>=12?26:(m>=8&&m<=10?28:(m<=2?30:-1));int mode=m&3;if(b<0)goto bad;a=W(b);if(mode==2){a--;sw(b,a);}if(st)wr(a,R[d]);else R[d]=rd(a);if(mode==1)sw(b,a+1);break;}
            }
            if((o&0xfe00)==0x9400){
                uint8_t v=R[d],c=S&1;
                switch(o&15){
                case 0:R[d]=~v;lg(R[d]);fl(1,1);break;
                case 1:R[d]=sub(0,v,0,0);break;
                case 2:R[d]=v<<4|v>>4;break;
                case 3:R[d]=v+1;fl(0x1e,nzs(v+1,v==127));break;
                case 10:R[d]=v-1;fl(0x1e,nzs(v-1,v==128));break;
                case 5:R[d]=v>>1|(v&128);fl(0x1f,nzs(R[d],0)|(v&1));break;
                case 6:R[d]=v>>1;fl(0x1f,nzs(R[d],v&1)|(v&1));break;
                case 7:R[d]=v>>1|c<<7;fl(0x1f,nzs(R[d],0)|(v&1));break;
                case 8:
                    if(o==0x9508){uint8_t h=pop(),l=pop();pc=h<<8|l;cycles+=3;if(pc==0xffff){if((SPL_|SPH_<<8)!=stop)fault=0x30000;return fault;}break;}
                    if(o==0x95c8){uint16_t a=W(30),w=flash[a>>1];R[0]=a&1?w>>8:w;cycles+=2;break;}
                    if((o&0xff8f)==0x9408){S|=1<<(o>>4&7);break;}
                    if((o&0xff8f)==0x9488){S&=~(1<<(o>>4&7));break;}
                    goto bad;
                case 9:if(o==0x9409){pc=W(30);cycles++;break;}if(o==0x9509){push(pc);push(pc>>8);pc=W(30);cycles+=2;break;}goto bad;
                case 12:case 13:pc=flash[pc];cycles+=2;break;
                case 14:case 15:{uint16_t t=flash[pc++];push(pc);push(pc>>8);pc=t;cycles+=3;break;}
                default:goto bad;}
                break;
            }
            if((o&0xfe00)==0x9600){int b=24+(o>>4&3)*2;uint16_t v=W(b),w;k=(o&15)|(o>>2&0x30);int s=o&0x100;w=s?v-k:v+k;sw(b,w);
                fl(0x1f,(w?0:2)|(w>>15?4:0)|((s?w>v:w<v)?1:0)|((s?(v&~w):(~v&w))>>15?8:0));if(((S>>2)^(S>>3))&1)S|=16;cycles++;break;}
            if((o&0xfc00)==0x9800){int a=(o>>3&31)+32,b=o&7;int hit;switch(o>>8&3){case 0:mem[a]&=~(1<<b);cycles++;break;case 2:mem[a]|=1<<b;cycles++;break;case 1:hit=!(mem[a]>>b&1);goto sk;default:hit=mem[a]>>b&1;sk:if(hit){int t=two(flash[pc]);pc+=1+t;cycles+=1+t;}}break;}
            goto bad;
        case 11:{int a=(o&15)|(o>>5&0x30);if(o&0x800)mem[a+32]=R[d];else R[d]=mem[a+32];break;}
        case 12:pc+=((int16_t)(o<<4))>>4;cycles++;break;
        case 13:push(pc);push(pc>>8);pc+=((int16_t)(o<<4))>>4;cycles+=2;break;
        case 14:R[di]=k;break;
        case 15:
            if(!(o&0x800)){int b=o&7,off=((int8_t)(o>>2&0xfe))>>1;int hit=(S>>b&1)==!(o&0x400);if(hit){pc+=off;cycles++;}break;}
            if((o&0xfe08)==0xf800){R[d]=(R[d]&~(1<<(o&7)))|((S>>6&1)<<(o&7));break;}
            if((o&0xfe08)==0xfa00){fl(64,(R[d]>>(o&7)&1)<<6);break;}
            {int hit=(R[d]>>(o&7)&1)==!!(o&0x200);if(hit){int t=two(flash[pc]);pc+=1+t;cycles+=1+t;}break;}
        }
        if(fault){fault|=(uint32_t)at<<0;return fault|0x80000000u|((uint32_t)at<<0);}
        continue;
    bad:fault=0x40000000u|at;return fault;
    }
    return fault=0x50000000u;
}
