/* Fast host-only counterpart of gb_offline.py. Pure routines, no GB hardware
 * emulation. Emits pre-frame state + ordered register writes for the exporter.
 * Independently compared with Python execution before trusting music exports. */
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#ifdef _WIN32
#include <fcntl.h>
#include <io.h>
#endif
static uint8_t rom[1048576],mem[65536],r[8],f;
static uint16_t sp=0xD000,pc,bank=1;
static uint8_t writes[8192];static unsigned nw;
static uint8_t rd(uint16_t a){
    if(a<0x4000)return rom[a];
    if(a<0x8000){if(bank>=64)exit(4);return rom[bank*0x4000UL+a-0x4000];}
    if(a>=0xE000 && a<0xFE00)a-=0x2000;
    return mem[a];
}
static void wr(uint16_t a,uint8_t v){
    if(a>=0x2000 && a<0x3000){bank=(bank&256)|v;return;}
    if(a>=0x3000 && a<0x4000){bank=(bank&255)|((v&1)<<8);return;}
    if(a<0x8000)return;
    if(a>=0xE000 && a<0xFE00)a-=0x2000;
    if(a>=0xFF10 && a<=0xFF3F){if(nw+2>sizeof writes)exit(5);writes[nw++]=a;writes[nw++]=v;}
    mem[a]=v;
}
static uint16_t pair(int p){return p==3?sp:(r[p*2]<<8)|r[p*2+1];}
static void setpair(int p,uint16_t v){if(p==3)sp=v;else{r[p*2]=v>>8;r[p*2+1]=v;}}
static uint8_t reg(int n){return n==6?rd(pair(2)):r[n];}
static void setreg(int n,uint8_t v){if(n==6)wr(pair(2),v);else r[n]=v;}
static uint8_t byte(void){return rd(pc++);}
static uint16_t word(void){uint16_t lo=byte();return lo|((uint16_t)byte()<<8);}
static void push(uint16_t v){wr(--sp,v>>8);wr(--sp,v);}
static uint16_t pop(void){uint16_t lo=rd(sp++);return lo|((uint16_t)rd(sp++)<<8);}
static int cond(int n){return n==0?!(f&128):n==1?!!(f&128):n==2?!(f&16):!!(f&16);}
static void alu(int op,uint8_t b){
    int a=r[7],c=!!(f&16),v;
    if(op<=1){if(op==0)c=0;v=a+b+c;f=(!(v&255)?128:0)|(((a&15)+(b&15)+c>15)?32:0)|(v>255?16:0);}
    else if(op==2||op==3||op==7){if(op!=3)c=0;v=a-b-c;f=64|(!(v&255)?128:0)|((a&15)<(b&15)+c?32:0)|(v<0?16:0);}
    else{v=op==4?(a&b):op==5?(a^b):(a|b);f=(!v?128:0)|(op==4?32:0);}
    if(op!=7)r[7]=v;
}
static void step(void){
    unsigned op=byte(),x=op>>6,y=(op>>3)&7,z=op&7,p=y>>1,q=y&1;
    int a,b,c,v,bit;
    if(x==1){if(op==0x76)exit(6);setreg(y,reg(z));return;}
    if(x==2){alu(y,reg(z));return;}
    if(x==0){
        switch(z){
        case 0:
            if(y==0)return;
            if(y==1){a=word();wr(a,sp);wr(a+1,sp>>8);return;}
            if(y==2)exit(7);
            a=(int8_t)byte();if(y==3||cond(y-4))pc+=a;break;
        case 1:
            if(!q)setpair(p,word());
            else{a=pair(2);b=pair(p);v=a+b;f=(f&128)|(((a&4095)+(b&4095)>4095)?32:0)|(v>65535?16:0);setpair(2,v);}break;
        case 2:
            a=pair(p<2?p:2);if(q)r[7]=rd(a);else wr(a,r[7]);
            if(p>=2)setpair(2,a+(p==2?1:-1));
            break;
        case 3:setpair(p,pair(p)+(q?-1:1));break;
        case 4:case 5:
            a=reg(y);v=(a+(z==4?1:-1))&255;
            f=(f&16)|(!v?128:0)|(z==5?64:0)|((a&15)==(z==4?15:0)?32:0);setreg(y,v);break;
        case 6:setreg(y,byte());break;
        default:
            a=r[7];c=!!(f&16);
            if(y<4){bit=(y==0||y==2)?a>>7:a&1;v=(y==0||y==2)?(a<<1)|(y==0?bit:c):(a>>1)|((y==1?bit:c)<<7);r[7]=v;f=bit*16;}
            else if(y==4){b=0;if((f&32)||(!(f&64)&&(a&15)>9))b|=6;if(c||(!(f&64)&&a>0x99)){b|=0x60;c=1;}a=(a+((f&64)?-b:b))&255;r[7]=a;f=(f&64)|(!a?128:0)|(c?16:0);}
            else if(y==5){r[7]^=255;f|=96;}
            else if(y==6)f=(f&128)|16;
            else f=(f&128)|(c?0:16);
        }return;
    }
    switch(z){
    case 0:
        if(y<4){if(cond(y))pc=pop();}
        else if(y==4||y==6){a=0xFF00+byte();if(y==4)wr(a,r[7]);else r[7]=rd(a);}
        else{b=byte();a=sp;v=a+(int8_t)b;f=(((a&15)+(b&15)>15)?32:0)|(((a&255)+b>255)?16:0);setpair(y==5?3:2,v);}break;
    case 1:
        if(!q){v=pop();if(p==3){r[7]=v>>8;f=v&0xF0;}else setpair(p,v);}
        else if(p<=1)pc=pop();else if(p==2)pc=pair(2);else sp=pair(2);
        break;
    case 2:
        if(y<4){a=word();if(cond(y))pc=a;}
        else{a=(y==4||y==6)?0xFF00+r[1]:word();if(y==4||y==5)wr(a,r[7]);else r[7]=rd(a);}break;
    case 3:
        if(y==0)pc=word();
        else if(y==1){
            unsigned cb=byte(),group=cb>>6,n=(cb>>3)&7,target=cb&7;a=reg(target);
            if(group==1)f=(f&16)|32|((a&(1<<n))?0:128);
            else if(group==2)setreg(target,a&~(1<<n));
            else if(group==3)setreg(target,a|(1<<n));
            else{c=!!(f&16);bit=(n==0||n==2||n==4)?a>>7:a&1;
                switch(n){case 0:v=(a<<1)|(a>>7);break;case 1:v=(a>>1)|(a<<7);break;
                case 2:v=(a<<1)|c;break;case 3:v=(a>>1)|(c<<7);break;case 4:v=a<<1;break;
                case 5:v=(a>>1)|(a&128);break;case 6:v=(a>>4)|(a<<4);bit=0;break;default:v=a>>1;}
                v&=255;setreg(target,v);f=(!v?128:0)|bit*16;
            }
        }else if(y!=6&&y!=7)exit(8);break;
    case 4:if(y>=4)exit(9);a=word();if(cond(y)){push(pc);pc=a;}break;
    case 5:
        if(!q)push(p==3?(r[7]<<8)|f:pair(p));else if(p==0){a=word();push(pc);pc=a;}else exit(10);break;
    case 6:alu(y,byte());break;
    default:push(pc);pc=y*8;
    }
}
static void call(uint16_t address){
    push(0xFFFF);pc=address;
    for(unsigned i=0;i<200000;i++){if(pc==0xFFFF){if(sp!=0xD000)exit(11);return;}step();}
    fprintf(stderr,"Routine limit at %02X:%04X\n",bank,pc);exit(12);
}
int main(int argc,char **argv){
    if(argc!=4)return 1;
    FILE *file=fopen(argv[1],"rb");if(!file)return 2;
    if(fread(rom,1,sizeof rom,file)!=sizeof rom)return 3;
    fclose(file);
#ifdef _WIN32
    _setmode(_fileno(stdout),_O_BINARY);
#endif
    bank=0x1B;call(0x4000);uint8_t initial[32];unsigned ni=nw;memcpy(initial,writes,ni);
    mem[0xFFBF]=0xFF; /* Fanfare returns to silence; gameplay chooses next track. */
    mem[0xFFFE]=1;
    mem[0xD368]=strtoul(argv[2],0,0);
    for(unsigned frame=0,limit=strtoul(argv[3],0,0);frame<limit;frame++){
        fwrite(mem+0xD300,1,256,stdout);fwrite(mem+0xFF10,1,48,stdout);fwrite(r,1,8,stdout);putchar(f);
        nw=0;call(0x08C6);
        unsigned total=nw+(frame==0?ni:0);putchar(total&255);putchar(total>>8);
        if(frame==0)fwrite(initial,1,ni,stdout);
        fwrite(writes,1,nw,stdout);
        if(ferror(stdout))return 0;
    }
    return 0;
}
