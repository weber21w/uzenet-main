/* Generated native DALLES work counter. Do not edit. */
/* Original source SHA256:267f09ddb77a1d471cf31d6e4fca00eed32534e098a9912e5fb431cb3f0d1d66 */
static uint8_t gm[117];
union {uint8_t audio[OREGON_RAFT_AUDIO_BYTES];struct {uint8_t zp[256],stack[128];} graphics;} oregon_raft_workspace;
#define gzp (oregon_raft_workspace.graphics.zp)
#define gst (oregon_raft_workspace.graphics.stack)
uint8_t *OregonRaftGraphicsClockAudioBuffer(void){return oregon_raft_workspace.audio;}
static uint8_t ga,gx,gy,gn,gz,gp,gsp,gio;
static uint32_t gc;
#ifdef OREGON_GRAPHICS_CLOCK_TEST
uint32_t graphics_work_hist[3072];
#define GCHARGE(pc,n) do {uint32_t ticks=(n);gc+=ticks;graphics_work_hist[(pc)-0x3000u]+=ticks;} while(0)
#else
#define GCHARGE(pc,n) do {gc+=(n);} while(0)
#endif
volatile uint8_t oregon_raft_graphics_clock_error;volatile uint16_t oregon_raft_graphics_clock_address;
static const uint8_t gm_initial[] PROGMEM={250,255,254,255,255,255,255,255,0,0,0,0,0,255,255,0,0,0,0,0,0,0,255,0,0,0,0,0,0,255,255,255,255,255,255,255,255,255,255,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,24,212,0,0,0,0,0,0,0,0,0,0,0,0,0,0,224,212,0,0,0,0,0,0,0,0,0,0,0,0,0,0,168,213,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0};
static const uint8_t g_art_words[] PROGMEM={15,0,190,129,204,128,104,130,118,129,126,131,176,130,0,0,22,4,6,28,128,128,128,240,129,128,128,252,135,128,224,247,143,128,248,223,190,255,128,192,255,255,142,128,128,224,255,253,225,255,192,255,192,253,192,191,136,128,193,141,224,195,179,132,240,208,179,128,130,220,147,144,138,230,140,132,168,230,128,129,128,132,163,230,160,128,128,152,130,128,128,144,160,192,136,144,130,132,5,14,128,191,254,129,131,128,224,255,231,140,204,153,128,179,230,128,127,127,127,7,124,127,127,1,112,127,64,127,3,0,127,31,0,126,0,120,0,96,127,135,63,0,3,120,15,126,127,3,0,124,7,0,0,64,0,127,1,0,7,64,6,34,213,130,213,128,128,134,149,128,128,156,133,128,128,148,160,134,192,129,200,129,224,129,178,128,184,128,140,128,160,0,192,1,128,0,139,128,0,80,0,84,0,85,6,25,243,135,252,159,255,159,255,135,128,248,255,129,128,254,191,128,240,255,252,255,255,225,191,224,255,231,35,0,0,97,11,0,0,100,2,1,34,0,10,0};
static const uint8_t g_art_index[] PROGMEM={0,1,2,3,4,5,6,7,7,7,7,7,7,7,7,7,8,9,10,10,10,10,11,12,10,13,14,10,15,16,10,17,16,10,18,16,19,20,21,22,23,16,22,24,21,22,25,14,22,26,12,22,27,28,19,29,21,10,30,31,19,32,33,19,34,35,10,36,37,10,38,39,40,41,42,39,43,28,19,10,44,45,46,10,10,47,10,10,48,10,10,39,10,10,42,10,10,10,10,10,10,10,49,10,10,10,11,16,10,25,10,50,51,22,20,52,53,54,22,55,52,56,57,10,10,10,10,10,10,10,10,10,10,10,10,10,10,10,9,58,59,60,58,61,62,58,0,63,58,64,63,58,7,63,65,7,63,59,7,63,59,7,63,59,7,63,59,7,63,59,7,66,59,7,67,59,7,68,65,7,68,59,7,7,69,7,7,61,7,7,70,7,7,0,7,68,0,7,67,0,7,66,70,7,63,61,7,62,59,7,60,65,7,58,58,68,58,58,71,58,58,72,58,49,58,64,58,73,74,65,7,62,75,76,59,7,63,75,7,61,7,77,78,76,61,7,62,79,58,58,58,58,58,58,58,58,58,58,58,80,81,42,39,82,39,83,84,83,85,86,43,83,12,40,85,10,43,40,10,87,43,10,43,40,10,40,43,10,43,40,10,83,83,10,39,40,10,88,89,10,90,91,10,92,93,19,94,21,19,52,44,19,10,52,45,19,10,40,11,10,43,22,10,40,45,10,43,22,10,40,45,52,43,19,94,40,10,92,43,10,90,11,10,95,19,52,96,19,94,97,10,98,76,10,10,99,10,10,100,10,10,101,102,10,22,103,10,22,104,10,10,105,10,22,106,10,107,108,10,109,110,43,25,16,107,111,52,107,112,10,107,105,10,107,106,52,107,113,52,107,114,52,107,114,52,107,113,52,107,115,52,10,68,64,7,68,116,7,117,118,7,119,120,7,100,121,7,76,122,7,7,7,7,7,7,7,7,76};
static uint8_t g_art_read(uint16_t offset){if(offset>=204u)offset-=170u;uint8_t word=pgm_read_byte(g_art_index+(offset>>1));return pgm_read_byte(g_art_words+(uint16_t)word*2u+(offset&1u));}
static uint8_t gr(uint16_t a){
if(a<256u)return gzp[a];
if(a>=0x3a85u && a<0x3ab5u)return gm[48u+a-0x3a85u];
if(a>=0x3ab5u && a<0x3ac4u)return gm[96u+a-0x3ab5u];
if(a>=0x333du && a<0x3340u)return gm[23u+a-0x333du];
if(a>=0x3bc9u && a<0x3bcfu)return gm[111u+a-0x3bc9u];
if(a>=0xd000u && a<0xd000u+1046u)return g_art_read(a-0xd000u);
if(a>=0xd670u && a<0xdd70u){uint16_t off=a-0xd670u;uint8_t shift=off>>8,value=off&127u;return (off&128u)?value>>(7u-shift):(uint8_t)(value<<shift)&127u;}
if(a>=0x34fbu && a<0x367bu){uint16_t y=a-(a<0x35bbu?0x34fbu:0x35bbu);if(y<192u){uint16_t row=(y&7u)*1024u+((y>>3)&7u)*128u+(y>>6)*40u;return a<0x35bbu?(uint8_t)row:(uint8_t)(row>>8);}}
/* Original overlapping BIT instructions skip bytes; only carry survives. */
if(a==0x2c0au || a==0x2438u)return 0;
if(a>=0x33f3u && a<0x33f9u)return (uint8_t)(7u<<(a-0x33f3u));
if(a>=0x377cu && a<0x3783u){uint8_t shift=a-0x377cu;return shift?(uint8_t)((1u<<shift)-1u):0;}
if((a>=0x4000u && a<0x6000u)||(a>=0xd418u && a<0xd670u)||(a>=0xc080u && a<0xc090u))return 0;
switch(a){
case 0x3139:return gm[0];
case 0x313a:return gm[1];
case 0x314c:return gm[2];
case 0x314d:return gm[3];
case 0x316b:return gm[4];
case 0x316c:return gm[5];
case 0x316e:return gm[6];
case 0x3170:return gm[7];
case 0x31a8:return gm[8];
case 0x31a9:return gm[9];
case 0x31aa:return gm[10];
case 0x31ab:return gm[11];
case 0x31ac:return gm[12];
case 0x31ec:return gm[13];
case 0x31ed:return gm[14];
case 0x3286:return gm[15];
case 0x3287:return gm[16];
case 0x3288:return gm[17];
case 0x3289:return gm[18];
case 0x32f3:return gm[19];
case 0x32f4:return gm[20];
case 0x32f5:return gm[21];
case 0x3301:return gm[22];
case 0x33f1:return gm[26];
case 0x33f2:return gm[27];
case 0x34de:return gm[28];
case 0x36a9:return gm[29];
case 0x36aa:return gm[30];
case 0x3722:return gm[31];
case 0x3728:return gm[32];
case 0x3729:return gm[33];
case 0x3738:return gm[34];
case 0x3739:return gm[35];
case 0x3747:return gm[36];
case 0x3748:return gm[37];
case 0x375d:return gm[38];
case 0x377a:return gm[39];
case 0x377b:return gm[40];
case 0x3893:return gm[41];
case 0x3931:return gm[42];
case 0x3967:return gm[43];
case 0x3968:return gm[44];
case 0x39e9:return gm[45];
case 0x3a55:return gm[46];
case 0x3a84:return gm[47];
case 0x031e:return 0u;
case 0x031f:return 0xc0u;
case 0x032a:return 0x70u;
case 0x032b:return 0xd6u;
case 0x03c0:return gio;
default:oregon_raft_graphics_clock_error=1;oregon_raft_graphics_clock_address=a;return 0;}}
static void gw(uint16_t a,uint8_t v){
if(a<256u){gzp[a]=v;return;}
if(a>=0x3a85u && a<0x3ab5u){gm[48u+a-0x3a85u]=v;return;}
if(a>=0x3ab5u && a<0x3ac4u){gm[96u+a-0x3ab5u]=v;return;}
if(a>=0x333du && a<0x3340u){gm[23u+a-0x333du]=v;return;}
if(a>=0x3bc9u && a<0x3bcfu){gm[111u+a-0x3bc9u]=v;return;}
if((a>=0x4000u && a<0x6000u)||(a>=0xd418u && a<0xd670u))return;
switch(a){
case 0x3139:gm[0]=v;return;
case 0x313a:gm[1]=v;return;
case 0x314c:gm[2]=v;return;
case 0x314d:gm[3]=v;return;
case 0x316b:gm[4]=v;return;
case 0x316c:gm[5]=v;return;
case 0x316e:gm[6]=v;return;
case 0x3170:gm[7]=v;return;
case 0x31a8:gm[8]=v;return;
case 0x31a9:gm[9]=v;return;
case 0x31aa:gm[10]=v;return;
case 0x31ab:gm[11]=v;return;
case 0x31ac:gm[12]=v;return;
case 0x31ec:gm[13]=v;return;
case 0x31ed:gm[14]=v;return;
case 0x3286:gm[15]=v;return;
case 0x3287:gm[16]=v;return;
case 0x3288:gm[17]=v;return;
case 0x3289:gm[18]=v;return;
case 0x32f3:gm[19]=v;return;
case 0x32f4:gm[20]=v;return;
case 0x32f5:gm[21]=v;return;
case 0x3301:gm[22]=v;return;
case 0x33f1:gm[26]=v;return;
case 0x33f2:gm[27]=v;return;
case 0x34de:gm[28]=v;return;
case 0x36a9:gm[29]=v;return;
case 0x36aa:gm[30]=v;return;
case 0x3722:gm[31]=v;return;
case 0x3728:gm[32]=v;return;
case 0x3729:gm[33]=v;return;
case 0x3738:gm[34]=v;return;
case 0x3739:gm[35]=v;return;
case 0x3747:gm[36]=v;return;
case 0x3748:gm[37]=v;return;
case 0x375d:gm[38]=v;return;
case 0x377a:gm[39]=v;return;
case 0x377b:gm[40]=v;return;
case 0x3893:gm[41]=v;return;
case 0x3931:gm[42]=v;return;
case 0x3967:gm[43]=v;return;
case 0x3968:gm[44]=v;return;
case 0x39e9:gm[45]=v;return;
case 0x3a55:gm[46]=v;return;
case 0x3a84:gm[47]=v;return;
case 0x03c0:gio=v;return;default:oregon_raft_graphics_clock_error=2;oregon_raft_graphics_clock_address=a;}}
static void gpush(uint8_t v){if(gsp<128u){oregon_raft_graphics_clock_error=3;return;}gst[gsp--&127u]=v;}
static uint8_t gpop(void){if(gsp==255u){oregon_raft_graphics_clock_error=4;return 0;}return gst[++gsp&127u];}
static void gadc(uint8_t value,uint8_t subtract){uint8_t old=ga,operand=subtract?(uint8_t)~value:value;uint16_t sum=(uint16_t)old+operand+(gp&1u);ga=(uint8_t)sum;gn=gz=ga;gp=(gp&0xbeu)|(sum>>8)|((~(old^operand)&(old^ga)&128u)>>1);}
static uint16_t gf_36cc(void);
static uint16_t gf_3ace(void);
static uint16_t gf_3ac4(void);
static uint32_t gf_37fa(void);
static uint32_t gf_3932(void);
static uint16_t gf_3a09(void);
static uint16_t gf_30cb(void);
static uint16_t gf_39ea(void);
static uint16_t gf_3251(void);
static uint16_t gf_394b(void);
static uint16_t gf_3a56(void);
static uint16_t gf_31ad(void);
static uint16_t gf_38ba(void);
static uint16_t gf_39c9(void);
static uint16_t gf_328a(void);
static uint16_t gf_32f6(void);
static uint16_t gf_3328(void);
static uint16_t gf_332a(void);
static uint16_t gf_3969(void);
static uint16_t gf_3783(void);
static uint16_t gf_33c7(void);
static uint16_t gf_349e(void);
static uint16_t gf_34df(void);
static uint16_t gf_36cc(void){uint16_t gc=0;goto g_36cc_36cc;
g_36cc_367b:{ /* LDA zpg */
GCHARGE(0x367bu,3u);
ga=gzp[0xfeu];gn=gz=ga;
goto g_36cc_367d;
}
g_36cc_367d:{ /* STA abs */
GCHARGE(0x367du,4u);
uint16_t base=0x36a9u;
gm[29]=ga;
goto g_36cc_3680;
}
g_36cc_3680:{ /* LDA zpg */
GCHARGE(0x3680u,3u);
ga=gzp[0xffu];gn=gz=ga;
goto g_36cc_3682;
}
g_36cc_3682:{ /* STA abs */
GCHARGE(0x3682u,4u);
uint16_t base=0x36aau;
gm[30]=ga;
goto g_36cc_3685;
}
g_36cc_3685:{ /* LDX imm */
GCHARGE(0x3685u,2u);
gx=0x00u;gn=gz=gx;
goto g_36cc_3687;
}
g_36cc_3687:{ /* STX zpg */
GCHARGE(0x3687u,3u);
gzp[0x95]=gx;
goto g_36cc_3689;
}
g_36cc_3689:{ /* LDX zpg */
GCHARGE(0x3689u,3u);
gx=gzp[0xeeu];gn=gz=gx;
goto g_36cc_368b;
}
g_36cc_368b:{ /* CPX imm */
GCHARGE(0x368bu,2u);
uint8_t v=0xc0u;gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_36cc_368d;
}
g_36cc_368d:{ /* BCS rel */
GCHARGE(0x368du,2u);if(gp&1u){GCHARGE(0x368du,1u);goto g_36cc_36b7;}
goto g_36cc_368f;
}
g_36cc_368f:{ /* LDA abx */
GCHARGE(0x368fu,4u);
uint16_t base=0x34fbu;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x368fu,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_3692;
}
g_36cc_3692:{ /* STA zpg */
GCHARGE(0x3692u,3u);
gzp[0x26]=ga;
goto g_36cc_3694;
}
g_36cc_3694:{ /* LDA abx */
GCHARGE(0x3694u,4u);
uint16_t base=0x35bbu;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3694u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_3697;
}
g_36cc_3697:{ /* ORA abs */
GCHARGE(0x3697u,4u);
uint16_t base=0x00e6u;
ga|=gzp[0xe6];gn=gz=ga;
goto g_36cc_369a;
}
g_36cc_369a:{ /* STA zpg */
GCHARGE(0x369au,3u);
gzp[0x27]=ga;
goto g_36cc_369c;
}
g_36cc_369c:{ /* LDX zpg */
GCHARGE(0x369cu,3u);
gx=gzp[0x93u];gn=gz=gx;
goto g_36cc_369e;
}
g_36cc_369e:{ /* STX zpg */
GCHARGE(0x369eu,3u);
gzp[0x96]=gx;
goto g_36cc_36a0;
}
g_36cc_36a0:{ /* LDX imm */
GCHARGE(0x36a0u,2u);
gx=0x00u;gn=gz=gx;
goto g_36cc_36a2;
}
g_36cc_36a2:{ /* LDY zpg */
GCHARGE(0x36a2u,3u);
gy=gzp[0xecu];gn=gz=gy;
goto g_36cc_36a4;
}
g_36cc_36a4:{ /* CPY imm */
GCHARGE(0x36a4u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_36cc_36a6;
}
g_36cc_36a6:{ /* BCS rel */
GCHARGE(0x36a6u,2u);if(gp&1u){GCHARGE(0x36a6u,1u);goto g_36cc_36b1;}
goto g_36cc_36a8;
}
g_36cc_36a8:{ /* LDA abx */
GCHARGE(0x36a8u,4u);
uint16_t base=(uint16_t)gm[29]|((uint16_t)gm[30]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x36a8u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_36ab;
}
g_36cc_36ab:{ /* EOR iny */
GCHARGE(0x36abu,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x36abu,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_36ad;
}
g_36cc_36ad:{ /* EOR iny */
GCHARGE(0x36adu,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x36adu,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_36af;
}
g_36cc_36af:{ /* STA iny */
GCHARGE(0x36afu,6u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_36cc_36b1;
}
g_36cc_36b1:{ /* INY imp */
GCHARGE(0x36b1u,2u);
gy++;gn=gz=gy;
goto g_36cc_36b2;
}
g_36cc_36b2:{ /* INX imp */
GCHARGE(0x36b2u,2u);
gx++;gn=gz=gx;
goto g_36cc_36b3;
}
g_36cc_36b3:{ /* DEC zpg */
GCHARGE(0x36b3u,5u);
uint8_t v=(uint8_t)(gzp[0x96u]-1u);gn=gz=v;
gzp[0x96]=v;
goto g_36cc_36b5;
}
g_36cc_36b5:{ /* BNE rel */
GCHARGE(0x36b5u,2u);if(gz){GCHARGE(0x36b5u,1u);goto g_36cc_36a4;}
goto g_36cc_36b7;
}
g_36cc_36b7:{ /* INC zpg */
GCHARGE(0x36b7u,5u);
uint8_t v=(uint8_t)(gzp[0xeeu]+1u);gn=gz=v;
gzp[0xee]=v;
goto g_36cc_36b9;
}
g_36cc_36b9:{ /* CLC imp */
GCHARGE(0x36b9u,2u);
gp&=0xfeu;
goto g_36cc_36ba;
}
g_36cc_36ba:{ /* LDA zpg */
GCHARGE(0x36bau,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_36cc_36bc;
}
g_36cc_36bc:{ /* ADC abs */
GCHARGE(0x36bcu,4u);
uint16_t base=0x36a9u;
gadc(gm[29],0);
goto g_36cc_36bf;
}
g_36cc_36bf:{ /* STA abs */
GCHARGE(0x36bfu,4u);
uint16_t base=0x36a9u;
gm[29]=ga;
goto g_36cc_36c2;
}
g_36cc_36c2:{ /* BCC rel */
GCHARGE(0x36c2u,2u);if(!(gp&1u)){GCHARGE(0x36c2u,1u);goto g_36cc_36c7;}
goto g_36cc_36c4;
}
g_36cc_36c4:{ /* INC abs */
GCHARGE(0x36c4u,6u);
uint16_t base=0x36aau;
uint8_t v=(uint8_t)(gm[30]+1u);gn=gz=v;
gm[30]=v;
goto g_36cc_36c7;
}
g_36cc_36c7:{ /* DEC zpg */
GCHARGE(0x36c7u,5u);
uint8_t v=(uint8_t)(gzp[0x94u]-1u);gn=gz=v;
gzp[0x94]=v;
goto g_36cc_36c9;
}
g_36cc_36c9:{ /* BNE rel */
GCHARGE(0x36c9u,2u);if(gz){GCHARGE(0x36c9u,1u);goto g_36cc_3689;}
goto g_36cc_36cb;
}
g_36cc_36cb:{ /* RTS imp */
GCHARGE(0x36cbu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
g_36cc_36cc:{ /* STA zpg */
GCHARGE(0x36ccu,3u);
gzp[0x93]=ga;
goto g_36cc_36ce;
}
g_36cc_36ce:{ /* STY zpg */
GCHARGE(0x36ceu,3u);
gzp[0x94]=gy;
goto g_36cc_36d0;
}
g_36cc_36d0:{ /* LDA zpg */
GCHARGE(0x36d0u,3u);
ga=gzp[0xfeu];gn=gz=ga;
goto g_36cc_36d2;
}
g_36cc_36d2:{ /* STA abs */
GCHARGE(0x36d2u,4u);
uint16_t base=0x3728u;
gm[32]=ga;
goto g_36cc_36d5;
}
g_36cc_36d5:{ /* LDA zpg */
GCHARGE(0x36d5u,3u);
ga=gzp[0xffu];gn=gz=ga;
goto g_36cc_36d7;
}
g_36cc_36d7:{ /* STA abs */
GCHARGE(0x36d7u,4u);
uint16_t base=0x3729u;
gm[33]=ga;
goto g_36cc_36da;
}
g_36cc_36da:{ /* TXA imp */
GCHARGE(0x36dau,2u);
ga=gx;gn=gz=ga;
goto g_36cc_36db;
}
g_36cc_36db:{ /* LSR acc */
GCHARGE(0x36dbu,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v&1u);v=(v>>1);
gn=gz=v;
ga=v;
goto g_36cc_36dc;
}
g_36cc_36dc:{ /* ROR abs */
GCHARGE(0x36dcu,6u);
uint16_t base=0x377au;
uint8_t v=gm[39];uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v&1u);v=(v>>1)|(carry?128u:0u);
gn=gz=v;
gm[39]=v;
goto g_36cc_36df;
}
g_36cc_36df:{ /* LSR acc */
GCHARGE(0x36dfu,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v&1u);v=(v>>1);
gn=gz=v;
ga=v;
goto g_36cc_36e0;
}
g_36cc_36e0:{ /* ROR abs */
GCHARGE(0x36e0u,6u);
uint16_t base=0x377bu;
uint8_t v=gm[40];uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v&1u);v=(v>>1)|(carry?128u:0u);
gn=gz=v;
gm[40]=v;
goto g_36cc_36e3;
}
g_36cc_36e3:{ /* LDX zpg */
GCHARGE(0x36e3u,3u);
gx=gzp[0xedu];gn=gz=gx;
goto g_36cc_36e5;
}
g_36cc_36e5:{ /* BEQ rel */
GCHARGE(0x36e5u,2u);if(!gz){GCHARGE(0x36e5u,1u);goto g_36cc_367b;}
goto g_36cc_36e7;
}
g_36cc_36e7:{ /* LDA abx */
GCHARGE(0x36e7u,4u);
uint16_t base=0x377cu;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x36e7u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_36ea;
}
g_36cc_36ea:{ /* STA abs */
GCHARGE(0x36eau,4u);
uint16_t base=0x3722u;
gm[31]=ga;
goto g_36cc_36ed;
}
g_36cc_36ed:{ /* STA abs */
GCHARGE(0x36edu,4u);
uint16_t base=0x375du;
gm[38]=ga;
goto g_36cc_36f0;
}
g_36cc_36f0:{ /* JSR abs */
GCHARGE(0x36f0u,6u);
gpush(0x36u);gpush(0xf2u);gc+=gf_3ac4();
goto g_36cc_36f3;
}
g_36cc_36f3:{ /* STA abs */
GCHARGE(0x36f3u,4u);
uint16_t base=0x3738u;
gm[34]=ga;
goto g_36cc_36f6;
}
g_36cc_36f6:{ /* STY abs */
GCHARGE(0x36f6u,4u);
uint16_t base=0x3739u;
gm[35]=gy;
goto g_36cc_36f9;
}
g_36cc_36f9:{ /* JSR abs */
GCHARGE(0x36f9u,6u);
gpush(0x36u);gpush(0xfbu);gc+=gf_3ace();
goto g_36cc_36fc;
}
g_36cc_36fc:{ /* STA abs */
GCHARGE(0x36fcu,4u);
uint16_t base=0x3747u;
gm[36]=ga;
goto g_36cc_36ff;
}
g_36cc_36ff:{ /* STY abs */
GCHARGE(0x36ffu,4u);
uint16_t base=0x3748u;
gm[37]=gy;
goto g_36cc_3702;
}
g_36cc_3702:{ /* LDX zpg */
GCHARGE(0x3702u,3u);
gx=gzp[0xeeu];gn=gz=gx;
goto g_36cc_3704;
}
g_36cc_3704:{ /* CPX imm */
GCHARGE(0x3704u,2u);
uint8_t v=0xc0u;gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_36cc_3706;
}
g_36cc_3706:{ /* BCS rel */
GCHARGE(0x3706u,2u);if(gp&1u){GCHARGE(0x3706u,1u);goto g_36cc_3762;}
goto g_36cc_3708;
}
g_36cc_3708:{ /* LDA abx */
GCHARGE(0x3708u,4u);
uint16_t base=0x34fbu;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3708u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_370b;
}
g_36cc_370b:{ /* STA zpg */
GCHARGE(0x370bu,3u);
gzp[0x26]=ga;
goto g_36cc_370d;
}
g_36cc_370d:{ /* LDA abx */
GCHARGE(0x370du,4u);
uint16_t base=0x35bbu;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x370du,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_3710;
}
g_36cc_3710:{ /* ORA abs */
GCHARGE(0x3710u,4u);
uint16_t base=0x00e6u;
ga|=gzp[0xe6];gn=gz=ga;
goto g_36cc_3713;
}
g_36cc_3713:{ /* STA zpg */
GCHARGE(0x3713u,3u);
gzp[0x27]=ga;
goto g_36cc_3715;
}
g_36cc_3715:{ /* LDX imm */
GCHARGE(0x3715u,2u);
gx=0x00u;gn=gz=gx;
goto g_36cc_3717;
}
g_36cc_3717:{ /* STX zpg */
GCHARGE(0x3717u,3u);
gzp[0x96]=gx;
goto g_36cc_3719;
}
g_36cc_3719:{ /* LDX zpg */
GCHARGE(0x3719u,3u);
gx=gzp[0x93u];gn=gz=gx;
goto g_36cc_371b;
}
g_36cc_371b:{ /* STX zpg */
GCHARGE(0x371bu,3u);
gzp[0x95]=gx;
goto g_36cc_371d;
}
g_36cc_371d:{ /* LDY zpg */
GCHARGE(0x371du,3u);
gy=gzp[0xecu];gn=gz=gy;
goto g_36cc_371f;
}
g_36cc_371f:{ /* LDA iny */
GCHARGE(0x371fu,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x371fu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_3721;
}
g_36cc_3721:{ /* AND imm */
GCHARGE(0x3721u,2u);
ga&=gm[31];gn=gz=ga;
goto g_36cc_3723;
}
g_36cc_3723:{ /* STA zpg */
GCHARGE(0x3723u,3u);
gzp[0x5e]=ga;
goto g_36cc_3725;
}
g_36cc_3725:{ /* LDX zpg */
GCHARGE(0x3725u,3u);
gx=gzp[0x96u];gn=gz=gx;
goto g_36cc_3727;
}
g_36cc_3727:{ /* LDA abx */
GCHARGE(0x3727u,4u);
uint16_t base=(uint16_t)gm[32]|((uint16_t)gm[33]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3727u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_372a;
}
g_36cc_372a:{ /* CLV imp */
GCHARGE(0x372au,2u);
gp&=0xbfu;
goto g_36cc_372b;
}
g_36cc_372b:{ /* BPL rel */
GCHARGE(0x372bu,2u);if(!(gn&128u)){GCHARGE(0x372bu,1u);goto g_36cc_3730;}
goto g_36cc_372d;
}
g_36cc_372d:{ /* BIT abs */
GCHARGE(0x372du,4u);
uint16_t base=0x3779u;
uint8_t v=0x60u;gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_36cc_3730;
}
g_36cc_3730:{ /* AND imm */
GCHARGE(0x3730u,2u);
ga&=0x7fu;gn=gz=ga;
goto g_36cc_3732;
}
g_36cc_3732:{ /* TAX imp */
GCHARGE(0x3732u,2u);
gx=ga;gn=gz=gx;
goto g_36cc_3733;
}
g_36cc_3733:{ /* CPY imm */
GCHARGE(0x3733u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_36cc_3735;
}
g_36cc_3735:{ /* BCS rel */
GCHARGE(0x3735u,2u);if(gp&1u){GCHARGE(0x3735u,1u);goto g_36cc_3746;}
goto g_36cc_3737;
}
g_36cc_3737:{ /* LDA abx */
GCHARGE(0x3737u,4u);
uint16_t base=(uint16_t)gm[34]|((uint16_t)gm[35]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3737u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_373a;
}
g_36cc_373a:{ /* ORA zpg */
GCHARGE(0x373au,3u);
ga|=gzp[0x5eu];gn=gz=ga;
goto g_36cc_373c;
}
g_36cc_373c:{ /* BVC rel */
GCHARGE(0x373cu,2u);if(!(gp&64u)){GCHARGE(0x373cu,1u);goto g_36cc_3740;}
goto g_36cc_373e;
}
g_36cc_373e:{ /* ORA imm */
GCHARGE(0x373eu,2u);
ga|=0x80u;gn=gz=ga;
goto g_36cc_3740;
}
g_36cc_3740:{ /* EOR iny */
GCHARGE(0x3740u,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3740u,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_3742;
}
g_36cc_3742:{ /* EOR iny */
GCHARGE(0x3742u,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3742u,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_3744;
}
g_36cc_3744:{ /* STA iny */
GCHARGE(0x3744u,6u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_36cc_3746;
}
g_36cc_3746:{ /* LDA abx */
GCHARGE(0x3746u,4u);
uint16_t base=(uint16_t)gm[36]|((uint16_t)gm[37]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3746u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_36cc_3749;
}
g_36cc_3749:{ /* STA zpg */
GCHARGE(0x3749u,3u);
gzp[0x5e]=ga;
goto g_36cc_374b;
}
g_36cc_374b:{ /* INY imp */
GCHARGE(0x374bu,2u);
gy++;gn=gz=gy;
goto g_36cc_374c;
}
g_36cc_374c:{ /* INC zpg */
GCHARGE(0x374cu,5u);
uint8_t v=(uint8_t)(gzp[0x96u]+1u);gn=gz=v;
gzp[0x96]=v;
goto g_36cc_374e;
}
g_36cc_374e:{ /* DEC zpg */
GCHARGE(0x374eu,5u);
uint8_t v=(uint8_t)(gzp[0x95u]-1u);gn=gz=v;
gzp[0x95]=v;
goto g_36cc_3750;
}
g_36cc_3750:{ /* BNE rel */
GCHARGE(0x3750u,2u);if(gz){GCHARGE(0x3750u,1u);goto g_36cc_3725;}
goto g_36cc_3752;
}
g_36cc_3752:{ /* CPY imm */
GCHARGE(0x3752u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_36cc_3754;
}
g_36cc_3754:{ /* BCS rel */
GCHARGE(0x3754u,2u);if(gp&1u){GCHARGE(0x3754u,1u);goto g_36cc_3762;}
goto g_36cc_3756;
}
g_36cc_3756:{ /* BVC rel */
GCHARGE(0x3756u,2u);if(!(gp&64u)){GCHARGE(0x3756u,1u);goto g_36cc_375a;}
goto g_36cc_3758;
}
g_36cc_3758:{ /* ORA imm */
GCHARGE(0x3758u,2u);
ga|=0x80u;gn=gz=ga;
goto g_36cc_375a;
}
g_36cc_375a:{ /* EOR iny */
GCHARGE(0x375au,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x375au,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_375c;
}
g_36cc_375c:{ /* AND imm */
GCHARGE(0x375cu,2u);
ga&=gm[38];gn=gz=ga;
goto g_36cc_375e;
}
g_36cc_375e:{ /* EOR iny */
GCHARGE(0x375eu,5u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x375eu,((base&255u)+gy>255u));
ga^=gr(address);gn=gz=ga;
goto g_36cc_3760;
}
g_36cc_3760:{ /* STA iny */
GCHARGE(0x3760u,6u);
uint8_t pointer=0x26u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_36cc_3762;
}
g_36cc_3762:{ /* INC zpg */
GCHARGE(0x3762u,5u);
uint8_t v=(uint8_t)(gzp[0xeeu]+1u);gn=gz=v;
gzp[0xee]=v;
goto g_36cc_3764;
}
g_36cc_3764:{ /* CLC imp */
GCHARGE(0x3764u,2u);
gp&=0xfeu;
goto g_36cc_3765;
}
g_36cc_3765:{ /* LDA zpg */
GCHARGE(0x3765u,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_36cc_3767;
}
g_36cc_3767:{ /* ADC abs */
GCHARGE(0x3767u,4u);
uint16_t base=0x3728u;
gadc(gm[32],0);
goto g_36cc_376a;
}
g_36cc_376a:{ /* STA abs */
GCHARGE(0x376au,4u);
uint16_t base=0x3728u;
gm[32]=ga;
goto g_36cc_376d;
}
g_36cc_376d:{ /* BCC rel */
GCHARGE(0x376du,2u);if(!(gp&1u)){GCHARGE(0x376du,1u);goto g_36cc_3772;}
goto g_36cc_376f;
}
g_36cc_376f:{ /* INC abs */
GCHARGE(0x376fu,6u);
uint16_t base=0x3729u;
uint8_t v=(uint8_t)(gm[33]+1u);gn=gz=v;
gm[33]=v;
goto g_36cc_3772;
}
g_36cc_3772:{ /* DEC zpg */
GCHARGE(0x3772u,5u);
uint8_t v=(uint8_t)(gzp[0x94u]-1u);gn=gz=v;
gzp[0x94]=v;
goto g_36cc_3774;
}
g_36cc_3774:{ /* BEQ rel */
GCHARGE(0x3774u,2u);if(!gz){GCHARGE(0x3774u,1u);goto g_36cc_3779;}
goto g_36cc_3776;
}
g_36cc_3776:{ /* JMP abs */
GCHARGE(0x3776u,3u);
goto g_36cc_3702;
}
g_36cc_3779:{ /* RTS imp */
GCHARGE(0x3779u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3ace(void){uint16_t gc=0;goto g_3ace_3ace;
g_3ace_3ace:{ /* JSR abs */
GCHARGE(0x3aceu,6u);
gpush(0x3au);gpush(0xd0u);gc+=gf_3ac4();
goto g_3ace_3ad1;
}
g_3ace_3ad1:{ /* CLC imp */
GCHARGE(0x3ad1u,2u);
gp&=0xfeu;
goto g_3ace_3ad2;
}
g_3ace_3ad2:{ /* ADC imm */
GCHARGE(0x3ad2u,2u);
gadc(0x80u,0);
goto g_3ace_3ad4;
}
g_3ace_3ad4:{ /* BCC rel */
GCHARGE(0x3ad4u,2u);if(!(gp&1u)){GCHARGE(0x3ad4u,1u);goto g_3ace_3ad7;}
goto g_3ace_3ad6;
}
g_3ace_3ad6:{ /* INY imp */
GCHARGE(0x3ad6u,2u);
gy++;gn=gz=gy;
goto g_3ace_3ad7;
}
g_3ace_3ad7:{ /* RTS imp */
GCHARGE(0x3ad7u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3ac4(void){uint16_t gc=0;goto g_3ac4_3ac4;
g_3ac4_3ac4:{ /* TXA imp */
GCHARGE(0x3ac4u,2u);
ga=gx;gn=gz=ga;
goto g_3ac4_3ac5;
}
g_3ac4_3ac5:{ /* CLC imp */
GCHARGE(0x3ac5u,2u);
gp&=0xfeu;
goto g_3ac4_3ac6;
}
g_3ac4_3ac6:{ /* ADC abs */
GCHARGE(0x3ac6u,4u);
uint16_t base=0x032bu;
gadc(0xd6u,0);
goto g_3ac4_3ac9;
}
g_3ac4_3ac9:{ /* TAY imp */
GCHARGE(0x3ac9u,2u);
gy=ga;gn=gz=gy;
goto g_3ac4_3aca;
}
g_3ac4_3aca:{ /* LDA abs */
GCHARGE(0x3acau,4u);
uint16_t base=0x032au;
ga=0x70u;gn=gz=ga;
goto g_3ac4_3acd;
}
g_3ac4_3acd:{ /* RTS imp */
GCHARGE(0x3acdu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint32_t gf_37fa(void){uint32_t gc=0;goto g_37fa_37fa;
g_37fa_37fa:{ /* STA zpg */
GCHARGE(0x37fau,3u);
gzp[0xee]=ga;
goto g_37fa_37fc;
}
g_37fa_37fc:{ /* STY zpg */
GCHARGE(0x37fcu,3u);
gzp[0xef]=gy;
goto g_37fa_37fe;
}
g_37fa_37fe:{ /* LDY imm */
GCHARGE(0x37feu,2u);
gy=0x00u;gn=gz=gy;
goto g_37fa_3800;
}
g_37fa_3800:{ /* LDA iny */
GCHARGE(0x3800u,5u);
uint8_t pointer=0xeeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3800u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3802;
}
g_37fa_3802:{ /* TAX imp */
GCHARGE(0x3802u,2u);
gx=ga;gn=gz=gx;
goto g_37fa_3803;
}
g_37fa_3803:{ /* STX abs */
GCHARGE(0x3803u,4u);
uint16_t base=0x3893u;
gm[41]=gx;
goto g_37fa_3806;
}
g_37fa_3806:{ /* JSR abs */
GCHARGE(0x3806u,6u);
gpush(0x38u);gpush(0x08u);gc+=gf_39ea();
goto g_37fa_3809;
}
g_37fa_3809:{ /* STA zpg */
GCHARGE(0x3809u,3u);
gzp[0xec]=ga;
goto g_37fa_380b;
}
g_37fa_380b:{ /* STY zpg */
GCHARGE(0x380bu,3u);
gzp[0xed]=gy;
goto g_37fa_380d;
}
g_37fa_380d:{ /* LDY imm */
GCHARGE(0x380du,2u);
gy=0x01u;gn=gz=gy;
goto g_37fa_380f;
}
g_37fa_380f:{ /* LDA iny */
GCHARGE(0x380fu,5u);
uint8_t pointer=0xeeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x380fu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3811;
}
g_37fa_3811:{ /* PHA imp */
GCHARGE(0x3811u,3u);
gpush(ga);
goto g_37fa_3812;
}
g_37fa_3812:{ /* JSR abs */
GCHARGE(0x3812u,6u);
gpush(0x38u);gpush(0x14u);gc+=gf_349e();
goto g_37fa_3815;
}
g_37fa_3815:{ /* STY zpg */
GCHARGE(0x3815u,3u);
gzp[0x3c]=gy;
goto g_37fa_3817;
}
g_37fa_3817:{ /* LDY imm */
GCHARGE(0x3817u,2u);
gy=0x03u;gn=gz=gy;
goto g_37fa_3819;
}
g_37fa_3819:{ /* STA iny */
GCHARGE(0x3819u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_381b;
}
g_37fa_381b:{ /* LDA zpg */
GCHARGE(0x381bu,3u);
ga=gzp[0x3cu];gn=gz=ga;
goto g_37fa_381d;
}
g_37fa_381d:{ /* LDY imm */
GCHARGE(0x381du,2u);
gy=0x05u;gn=gz=gy;
goto g_37fa_381f;
}
g_37fa_381f:{ /* STA iny */
GCHARGE(0x381fu,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3821;
}
g_37fa_3821:{ /* LDY imm */
GCHARGE(0x3821u,2u);
gy=0x06u;gn=gz=gy;
goto g_37fa_3823;
}
g_37fa_3823:{ /* LDA zpg */
GCHARGE(0x3823u,3u);
ga=gzp[0xfeu];gn=gz=ga;
goto g_37fa_3825;
}
g_37fa_3825:{ /* STA iny */
GCHARGE(0x3825u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3827;
}
g_37fa_3827:{ /* LDA zpg */
GCHARGE(0x3827u,3u);
ga=gzp[0xffu];gn=gz=ga;
goto g_37fa_3829;
}
g_37fa_3829:{ /* INY imp */
GCHARGE(0x3829u,2u);
gy++;gn=gz=gy;
goto g_37fa_382a;
}
g_37fa_382a:{ /* STA iny */
GCHARGE(0x382au,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_382c;
}
g_37fa_382c:{ /* PLA imp */
GCHARGE(0x382cu,4u);
ga=gpop();gn=gz=ga;
goto g_37fa_382d;
}
g_37fa_382d:{ /* CLC imp */
GCHARGE(0x382du,2u);
gp&=0xfeu;
goto g_37fa_382e;
}
g_37fa_382e:{ /* ADC imm */
GCHARGE(0x382eu,2u);
gadc(0x01u,0);
goto g_37fa_3830;
}
g_37fa_3830:{ /* JSR abs */
GCHARGE(0x3830u,6u);
gpush(0x38u);gpush(0x32u);gc+=gf_349e();
goto g_37fa_3833;
}
g_37fa_3833:{ /* LDY imm */
GCHARGE(0x3833u,2u);
gy=0x08u;gn=gz=gy;
goto g_37fa_3835;
}
g_37fa_3835:{ /* LDA zpg */
GCHARGE(0x3835u,3u);
ga=gzp[0xfeu];gn=gz=ga;
goto g_37fa_3837;
}
g_37fa_3837:{ /* STA iny */
GCHARGE(0x3837u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3839;
}
g_37fa_3839:{ /* INY imp */
GCHARGE(0x3839u,2u);
gy++;gn=gz=gy;
goto g_37fa_383a;
}
g_37fa_383a:{ /* LDA zpg */
GCHARGE(0x383au,3u);
ga=gzp[0xffu];gn=gz=ga;
goto g_37fa_383c;
}
g_37fa_383c:{ /* STA iny */
GCHARGE(0x383cu,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_383e;
}
g_37fa_383e:{ /* LDY imm */
GCHARGE(0x383eu,2u);
gy=0x03u;gn=gz=gy;
goto g_37fa_3840;
}
g_37fa_3840:{ /* LDA iny */
GCHARGE(0x3840u,5u);
uint8_t pointer=0xeeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3840u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3842;
}
g_37fa_3842:{ /* TAX imp */
GCHARGE(0x3842u,2u);
gx=ga;gn=gz=gx;
goto g_37fa_3843;
}
g_37fa_3843:{ /* DEY imp */
GCHARGE(0x3843u,2u);
gy--;gn=gz=gy;
goto g_37fa_3844;
}
g_37fa_3844:{ /* LDA iny */
GCHARGE(0x3844u,5u);
uint8_t pointer=0xeeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3844u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3846;
}
g_37fa_3846:{ /* JSR abs */
GCHARGE(0x3846u,6u);
gpush(0x38u);gpush(0x48u);gc+=gf_3783();
goto g_37fa_3849;
}
g_37fa_3849:{ /* LDY imm */
GCHARGE(0x3849u,2u);
gy=0x02u;gn=gz=gy;
goto g_37fa_384b;
}
g_37fa_384b:{ /* STA iny */
GCHARGE(0x384bu,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_384d;
}
g_37fa_384d:{ /* TXA imp */
GCHARGE(0x384du,2u);
ga=gx;gn=gz=ga;
goto g_37fa_384e;
}
g_37fa_384e:{ /* DEY imp */
GCHARGE(0x384eu,2u);
gy--;gn=gz=gy;
goto g_37fa_384f;
}
g_37fa_384f:{ /* STA iny */
GCHARGE(0x384fu,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3851;
}
g_37fa_3851:{ /* LDY imm */
GCHARGE(0x3851u,2u);
gy=0x04u;gn=gz=gy;
goto g_37fa_3853;
}
g_37fa_3853:{ /* LDA iny */
GCHARGE(0x3853u,5u);
uint8_t pointer=0xeeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3853u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3855;
}
g_37fa_3855:{ /* LDY imm */
GCHARGE(0x3855u,2u);
gy=0x04u;gn=gz=gy;
goto g_37fa_3857;
}
g_37fa_3857:{ /* STA iny */
GCHARGE(0x3857u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3859;
}
g_37fa_3859:{ /* LDX abs */
GCHARGE(0x3859u,4u);
uint16_t base=0x3893u;
gx=gm[41];gn=gz=gx;
goto g_37fa_385c;
}
g_37fa_385c:{ /* JSR abs */
GCHARGE(0x385cu,6u);
gpush(0x38u);gpush(0x5eu);gc+=gf_38ba();
goto g_37fa_385f;
}
g_37fa_385f:{ /* LDX abs */
GCHARGE(0x385fu,4u);
uint16_t base=0x3893u;
gx=gm[41];gn=gz=gx;
goto g_37fa_3862;
}
g_37fa_3862:{ /* JSR abs */
GCHARGE(0x3862u,6u);
gpush(0x38u);gpush(0x64u);gc+=gf_394b();
goto g_37fa_3865;
}
g_37fa_3865:{ /* LDY imm */
GCHARGE(0x3865u,2u);
gy=0x00u;gn=gz=gy;
goto g_37fa_3867;
}
g_37fa_3867:{ /* LDA imm */
GCHARGE(0x3867u,2u);
ga=0x80u;gn=gz=ga;
goto g_37fa_3869;
}
g_37fa_3869:{ /* STA iny */
GCHARGE(0x3869u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_386b;
}
g_37fa_386b:{ /* LDX abs */
GCHARGE(0x386bu,4u);
uint16_t base=0x3893u;
gx=gm[41];gn=gz=gx;
goto g_37fa_386e;
}
g_37fa_386e:{ /* JSR abs */
GCHARGE(0x386eu,6u);
gpush(0x38u);gpush(0x70u);gc+=gf_3932();
goto g_37fa_3871;
}
g_37fa_3871:{ /* LDX imm */
GCHARGE(0x3871u,2u);
gx=0x03u;gn=gz=gx;
goto g_37fa_3873;
}
g_37fa_3873:{ /* LDY imm */
GCHARGE(0x3873u,2u);
gy=0x05u;gn=gz=gy;
goto g_37fa_3875;
}
g_37fa_3875:{ /* LDA iny */
GCHARGE(0x3875u,5u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3875u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_3877;
}
g_37fa_3877:{ /* STA zpx */
GCHARGE(0x3877u,4u);
gzp[(uint8_t)(0x86u+gx)]=ga;
goto g_37fa_3879;
}
g_37fa_3879:{ /* DEY imp */
GCHARGE(0x3879u,2u);
gy--;gn=gz=gy;
goto g_37fa_387a;
}
g_37fa_387a:{ /* DEX imp */
GCHARGE(0x387au,2u);
gx--;gn=gz=gx;
goto g_37fa_387b;
}
g_37fa_387b:{ /* BPL rel */
GCHARGE(0x387bu,2u);if(!(gn&128u)){GCHARGE(0x387bu,1u);goto g_37fa_3875;}
goto g_37fa_387d;
}
g_37fa_387d:{ /* LDX imm */
GCHARGE(0x387du,2u);
gx=0x03u;gn=gz=gx;
goto g_37fa_387f;
}
g_37fa_387f:{ /* LDY imm */
GCHARGE(0x387fu,2u);
gy=0x0du;gn=gz=gy;
goto g_37fa_3881;
}
g_37fa_3881:{ /* LDA zpx */
GCHARGE(0x3881u,4u);
ga=gzp[(uint8_t)(0x86u+gx)];gn=gz=ga;
goto g_37fa_3883;
}
g_37fa_3883:{ /* STA iny */
GCHARGE(0x3883u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3885;
}
g_37fa_3885:{ /* DEY imp */
GCHARGE(0x3885u,2u);
gy--;gn=gz=gy;
goto g_37fa_3886;
}
g_37fa_3886:{ /* DEX imp */
GCHARGE(0x3886u,2u);
gx--;gn=gz=gx;
goto g_37fa_3887;
}
g_37fa_3887:{ /* BPL rel */
GCHARGE(0x3887u,2u);if(!(gn&128u)){GCHARGE(0x3887u,1u);goto g_37fa_3881;}
goto g_37fa_3889;
}
g_37fa_3889:{ /* LDY imm */
GCHARGE(0x3889u,2u);
gy=0x0bu;gn=gz=gy;
goto g_37fa_388b;
}
g_37fa_388b:{ /* LDA iny */
GCHARGE(0x388bu,5u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x388bu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_37fa_388d;
}
g_37fa_388d:{ /* CLC imp */
GCHARGE(0x388du,2u);
gp&=0xfeu;
goto g_37fa_388e;
}
g_37fa_388e:{ /* ADC imm */
GCHARGE(0x388eu,2u);
gadc(0x01u,0);
goto g_37fa_3890;
}
g_37fa_3890:{ /* STA iny */
GCHARGE(0x3890u,6u);
uint8_t pointer=0xecu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_37fa_3892;
}
g_37fa_3892:{ /* RTS imp */
GCHARGE(0x3892u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint32_t gf_3932(void){uint32_t gc=0;goto g_3932_3932;
g_3932_3932:{ /* LDA abx */
GCHARGE(0x3932u,4u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3932u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_3932_3935;
}
g_3932_3935:{ /* BPL rel */
GCHARGE(0x3935u,2u);if(!(gn&128u)){GCHARGE(0x3935u,1u);goto g_3932_3947;}
goto g_3932_3937;
}
g_3932_3937:{ /* JSR abs */
GCHARGE(0x3937u,6u);
gpush(0x39u);gpush(0x39u);gc+=gf_39ea();
goto g_3932_393a;
}
g_3932_393a:{ /* STA zpg */
GCHARGE(0x393au,3u);
gzp[0x30]=ga;
goto g_3932_393c;
}
g_3932_393c:{ /* STY zpg */
GCHARGE(0x393cu,3u);
gzp[0x31]=gy;
goto g_3932_393e;
}
g_3932_393e:{ /* LDY imm */
GCHARGE(0x393eu,2u);
gy=0x00u;gn=gz=gy;
goto g_3932_3940;
}
g_3932_3940:{ /* LDA iny */
GCHARGE(0x3940u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3940u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3932_3942;
}
g_3932_3942:{ /* BPL rel */
GCHARGE(0x3942u,2u);if(!(gn&128u)){GCHARGE(0x3942u,1u);goto g_3932_3947;}
goto g_3932_3944;
}
g_3932_3944:{ /* JSR abs */
GCHARGE(0x3944u,6u);
gpush(0x39u);gpush(0x46u);gc+=gf_3a09();
goto g_3932_3947;
}
g_3932_3947:{ /* DEX imp */
GCHARGE(0x3947u,2u);
gx--;gn=gz=gx;
goto g_3932_3948;
}
g_3932_3948:{ /* BPL rel */
GCHARGE(0x3948u,2u);if(!(gn&128u)){GCHARGE(0x3948u,1u);goto g_3932_3932;}
goto g_3932_394a;
}
g_3932_394a:{ /* RTS imp */
GCHARGE(0x394au,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3a09(void){uint16_t gc=0;goto g_3a09_3a09;
g_3a09_3a09:{ /* STX abs */
GCHARGE(0x3a09u,4u);
uint16_t base=0x3a55u;
gm[46]=gx;
goto g_3a09_3a0c;
}
g_3a09_3a0c:{ /* JSR abs */
GCHARGE(0x3a0cu,6u);
gpush(0x3au);gpush(0x0eu);gc+=gf_39ea();
goto g_3a09_3a0f;
}
g_3a09_3a0f:{ /* STA zpg */
GCHARGE(0x3a0fu,3u);
gzp[0x30]=ga;
goto g_3a09_3a11;
}
g_3a09_3a11:{ /* STY zpg */
GCHARGE(0x3a11u,3u);
gzp[0x31]=gy;
goto g_3a09_3a13;
}
g_3a09_3a13:{ /* LDY imm */
GCHARGE(0x3a13u,2u);
gy=0x01u;gn=gz=gy;
goto g_3a09_3a15;
}
g_3a09_3a15:{ /* LDA iny */
GCHARGE(0x3a15u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a15u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a09_3a17;
}
g_3a09_3a17:{ /* TAX imp */
GCHARGE(0x3a17u,2u);
gx=ga;gn=gz=gx;
goto g_3a09_3a18;
}
g_3a09_3a18:{ /* DEY imp */
GCHARGE(0x3a18u,2u);
gy--;gn=gz=gy;
goto g_3a09_3a19;
}
g_3a09_3a19:{ /* LDA imm */
GCHARGE(0x3a19u,2u);
ga=0x80u;gn=gz=ga;
goto g_3a09_3a1b;
}
g_3a09_3a1b:{ /* STA iny */
GCHARGE(0x3a1bu,6u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_3a09_3a1d;
}
g_3a09_3a1d:{ /* JSR abs */
GCHARGE(0x3a1du,6u);
gpush(0x3au);gpush(0x1fu);gc+=gf_3ac4();
goto g_3a09_3a20;
}
g_3a09_3a20:{ /* STA zpg */
GCHARGE(0x3a20u,3u);
gzp[0xd2]=ga;
goto g_3a09_3a22;
}
g_3a09_3a22:{ /* STY zpg */
GCHARGE(0x3a22u,3u);
gzp[0xd3]=gy;
goto g_3a09_3a24;
}
g_3a09_3a24:{ /* JSR abs */
GCHARGE(0x3a24u,6u);
gpush(0x3au);gpush(0x26u);gc+=gf_3ace();
goto g_3a09_3a27;
}
g_3a09_3a27:{ /* STA zpg */
GCHARGE(0x3a27u,3u);
gzp[0xd4]=ga;
goto g_3a09_3a29;
}
g_3a09_3a29:{ /* STY zpg */
GCHARGE(0x3a29u,3u);
gzp[0xd5]=gy;
goto g_3a09_3a2b;
}
g_3a09_3a2b:{ /* LDX imm */
GCHARGE(0x3a2bu,2u);
gx=0x03u;gn=gz=gx;
goto g_3a09_3a2d;
}
g_3a09_3a2d:{ /* LDY imm */
GCHARGE(0x3a2du,2u);
gy=0x05u;gn=gz=gy;
goto g_3a09_3a2f;
}
g_3a09_3a2f:{ /* LDA iny */
GCHARGE(0x3a2fu,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a2fu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a09_3a31;
}
g_3a09_3a31:{ /* STA zpx */
GCHARGE(0x3a31u,4u);
gzp[(uint8_t)(0x86u+gx)]=ga;
goto g_3a09_3a33;
}
g_3a09_3a33:{ /* DEY imp */
GCHARGE(0x3a33u,2u);
gy--;gn=gz=gy;
goto g_3a09_3a34;
}
g_3a09_3a34:{ /* DEX imp */
GCHARGE(0x3a34u,2u);
gx--;gn=gz=gx;
goto g_3a09_3a35;
}
g_3a09_3a35:{ /* BPL rel */
GCHARGE(0x3a35u,2u);if(!(gn&128u)){GCHARGE(0x3a35u,1u);goto g_3a09_3a2f;}
goto g_3a09_3a37;
}
g_3a09_3a37:{ /* LDX imm */
GCHARGE(0x3a37u,2u);
gx=0x03u;gn=gz=gx;
goto g_3a09_3a39;
}
g_3a09_3a39:{ /* LDY imm */
GCHARGE(0x3a39u,2u);
gy=0x09u;gn=gz=gy;
goto g_3a09_3a3b;
}
g_3a09_3a3b:{ /* LDA iny */
GCHARGE(0x3a3bu,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a3bu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a09_3a3d;
}
g_3a09_3a3d:{ /* STA zpx */
GCHARGE(0x3a3du,4u);
gzp[(uint8_t)(0x93u+gx)]=ga;
goto g_3a09_3a3f;
}
g_3a09_3a3f:{ /* DEY imp */
GCHARGE(0x3a3fu,2u);
gy--;gn=gz=gy;
goto g_3a09_3a40;
}
g_3a09_3a40:{ /* DEX imp */
GCHARGE(0x3a40u,2u);
gx--;gn=gz=gx;
goto g_3a09_3a41;
}
g_3a09_3a41:{ /* BPL rel */
GCHARGE(0x3a41u,2u);if(!(gn&128u)){GCHARGE(0x3a41u,1u);goto g_3a09_3a3b;}
goto g_3a09_3a43;
}
g_3a09_3a43:{ /* LDY imm */
GCHARGE(0x3a43u,2u);
gy=0x0eu;gn=gz=gy;
goto g_3a09_3a45;
}
g_3a09_3a45:{ /* LDA iny */
GCHARGE(0x3a45u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a45u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a09_3a47;
}
g_3a09_3a47:{ /* STA zpg */
GCHARGE(0x3a47u,3u);
gzp[0x97]=ga;
goto g_3a09_3a49;
}
g_3a09_3a49:{ /* INY imp */
GCHARGE(0x3a49u,2u);
gy++;gn=gz=gy;
goto g_3a09_3a4a;
}
g_3a09_3a4a:{ /* LDA iny */
GCHARGE(0x3a4au,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a4au,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a09_3a4c;
}
g_3a09_3a4c:{ /* STA zpg */
GCHARGE(0x3a4cu,3u);
gzp[0x98]=ga;
goto g_3a09_3a4e;
}
g_3a09_3a4e:{ /* JSR abs */
GCHARGE(0x3a4eu,6u);
gpush(0x3au);gpush(0x50u);gc+=gf_30cb();
goto g_3a09_3a51;
}
g_3a09_3a51:{ /* LDX abs */
GCHARGE(0x3a51u,4u);
uint16_t base=0x3a55u;
gx=gm[46];gn=gz=gx;
goto g_3a09_3a54;
}
g_3a09_3a54:{ /* RTS imp */
GCHARGE(0x3a54u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_30cb(void){uint16_t gc=0;goto g_30cb_30cb;
g_30cb_30cb:{ /* LDA zpg */
GCHARGE(0x30cbu,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_30cb_30cd;
}
g_30cb_30cd:{ /* STA abs */
GCHARGE(0x30cdu,4u);
uint16_t base=0x3139u;
gm[0]=ga;
goto g_30cb_30d0;
}
g_30cb_30d0:{ /* LDA zpg */
GCHARGE(0x30d0u,3u);
ga=gzp[0x94u];gn=gz=ga;
goto g_30cb_30d2;
}
g_30cb_30d2:{ /* STA abs */
GCHARGE(0x30d2u,4u);
uint16_t base=0x313au;
gm[1]=ga;
goto g_30cb_30d5;
}
g_30cb_30d5:{ /* LDA zpg */
GCHARGE(0x30d5u,3u);
ga=gzp[0x95u];gn=gz=ga;
goto g_30cb_30d7;
}
g_30cb_30d7:{ /* STA abs */
GCHARGE(0x30d7u,4u);
uint16_t base=0x314cu;
gm[2]=ga;
goto g_30cb_30da;
}
g_30cb_30da:{ /* LDA zpg */
GCHARGE(0x30dau,3u);
ga=gzp[0x96u];gn=gz=ga;
goto g_30cb_30dc;
}
g_30cb_30dc:{ /* STA abs */
GCHARGE(0x30dcu,4u);
uint16_t base=0x314du;
gm[3]=ga;
goto g_30cb_30df;
}
g_30cb_30df:{ /* LDA zpg */
GCHARGE(0x30dfu,3u);
ga=gzp[0x97u];gn=gz=ga;
goto g_30cb_30e1;
}
g_30cb_30e1:{ /* STA abs */
GCHARGE(0x30e1u,4u);
uint16_t base=0x316bu;
gm[4]=ga;
goto g_30cb_30e4;
}
g_30cb_30e4:{ /* LDA zpg */
GCHARGE(0x30e4u,3u);
ga=gzp[0x98u];gn=gz=ga;
goto g_30cb_30e6;
}
g_30cb_30e6:{ /* STA abs */
GCHARGE(0x30e6u,4u);
uint16_t base=0x316cu;
gm[5]=ga;
goto g_30cb_30e9;
}
g_30cb_30e9:{ /* LDY imm */
GCHARGE(0x30e9u,2u);
gy=0x7fu;gn=gz=gy;
goto g_30cb_30eb;
}
g_30cb_30eb:{ /* LDA iny */
GCHARGE(0x30ebu,5u);
uint8_t pointer=0xd4u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x30ebu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_30ed;
}
g_30cb_30ed:{ /* STA abs */
GCHARGE(0x30edu,4u);
uint16_t base=0x31a8u;
gm[8]=ga;
goto g_30cb_30f0;
}
g_30cb_30f0:{ /* EOR imm */
GCHARGE(0x30f0u,2u);
ga^=0x7fu;gn=gz=ga;
goto g_30cb_30f2;
}
g_30cb_30f2:{ /* STA abs */
GCHARGE(0x30f2u,4u);
uint16_t base=0x31acu;
gm[12]=ga;
goto g_30cb_30f5;
}
g_30cb_30f5:{ /* LDX imm */
GCHARGE(0x30f5u,2u);
gx=0x00u;gn=gz=gx;
goto g_30cb_30f7;
}
g_30cb_30f7:{ /* STX abs */
GCHARGE(0x30f7u,4u);
uint16_t base=0x31a9u;
gm[9]=gx;
goto g_30cb_30fa;
}
g_30cb_30fa:{ /* LDA zpg */
GCHARGE(0x30fau,3u);
ga=gzp[0x88u];gn=gz=ga;
goto g_30cb_30fc;
}
g_30cb_30fc:{ /* STA zpg */
GCHARGE(0x30fcu,3u);
gzp[0x8c]=ga;
goto g_30cb_30fe;
}
g_30cb_30fe:{ /* LDY zpg */
GCHARGE(0x30feu,3u);
gy=gzp[0x8cu];gn=gz=gy;
goto g_30cb_3100;
}
g_30cb_3100:{ /* CPY imm */
GCHARGE(0x3100u,2u);
uint8_t v=0xc0u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_30cb_3102;
}
g_30cb_3102:{ /* BCC rel */
GCHARGE(0x3102u,2u);if(!(gp&1u)){GCHARGE(0x3102u,1u);goto g_30cb_3114;}
goto g_30cb_3104;
}
g_30cb_3104:{ /* INC abs */
GCHARGE(0x3104u,6u);
uint16_t base=0x316bu;
uint8_t v=(uint8_t)(gm[4]+1u);gn=gz=v;
gm[4]=v;
goto g_30cb_3107;
}
g_30cb_3107:{ /* BNE rel */
GCHARGE(0x3107u,2u);if(gz){GCHARGE(0x3107u,1u);goto g_30cb_310c;}
goto g_30cb_3109;
}
g_30cb_3109:{ /* INC abs */
GCHARGE(0x3109u,6u);
uint16_t base=0x316cu;
uint8_t v=(uint8_t)(gm[5]+1u);gn=gz=v;
gm[5]=v;
goto g_30cb_310c;
}
g_30cb_310c:{ /* TXA imp */
GCHARGE(0x310cu,2u);
ga=gx;gn=gz=ga;
goto g_30cb_310d;
}
g_30cb_310d:{ /* CLC imp */
GCHARGE(0x310du,2u);
gp&=0xfeu;
goto g_30cb_310e;
}
g_30cb_310e:{ /* ADC zpg */
GCHARGE(0x310eu,3u);
gadc(gzp[0x87u],0);
goto g_30cb_3110;
}
g_30cb_3110:{ /* TAX imp */
GCHARGE(0x3110u,2u);
gx=ga;gn=gz=gx;
goto g_30cb_3111;
}
g_30cb_3111:{ /* JMP abs */
GCHARGE(0x3111u,3u);
goto g_30cb_319e;
}
g_30cb_3114:{ /* LDA aby */
GCHARGE(0x3114u,4u);
uint16_t base=0x34fbu;
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3114u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_3117;
}
g_30cb_3117:{ /* STA zpg */
GCHARGE(0x3117u,3u);
gzp[0x99]=ga;
goto g_30cb_3119;
}
g_30cb_3119:{ /* LDA aby */
GCHARGE(0x3119u,4u);
uint16_t base=0x35bbu;
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3119u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_311c;
}
g_30cb_311c:{ /* ORA zpg */
GCHARGE(0x311cu,3u);
ga|=gzp[0xe6u];gn=gz=ga;
goto g_30cb_311e;
}
g_30cb_311e:{ /* STA zpg */
GCHARGE(0x311eu,3u);
gzp[0x9a]=ga;
goto g_30cb_3120;
}
g_30cb_3120:{ /* LDA zpg */
GCHARGE(0x3120u,3u);
ga=gzp[0x86u];gn=gz=ga;
goto g_30cb_3122;
}
g_30cb_3122:{ /* STA zpg */
GCHARGE(0x3122u,3u);
gzp[0x8a]=ga;
goto g_30cb_3124;
}
g_30cb_3124:{ /* LDA zpg */
GCHARGE(0x3124u,3u);
ga=gzp[0x87u];gn=gz=ga;
goto g_30cb_3126;
}
g_30cb_3126:{ /* STA zpg */
GCHARGE(0x3126u,3u);
gzp[0x8b]=ga;
goto g_30cb_3128;
}
g_30cb_3128:{ /* LDA abs */
GCHARGE(0x3128u,4u);
uint16_t base=0x31a8u;
ga=gm[8];gn=gz=ga;
goto g_30cb_312b;
}
g_30cb_312b:{ /* STA abs */
GCHARGE(0x312bu,4u);
uint16_t base=0x31aau;
gm[10]=ga;
goto g_30cb_312e;
}
g_30cb_312e:{ /* LDA abs */
GCHARGE(0x312eu,4u);
uint16_t base=0x31a9u;
ga=gm[9];gn=gz=ga;
goto g_30cb_3131;
}
g_30cb_3131:{ /* STA abs */
GCHARGE(0x3131u,4u);
uint16_t base=0x31abu;
gm[11]=ga;
goto g_30cb_3134;
}
g_30cb_3134:{ /* LDA imm */
GCHARGE(0x3134u,2u);
ga=0x00u;gn=gz=ga;
goto g_30cb_3136;
}
g_30cb_3136:{ /* STA zpg */
GCHARGE(0x3136u,3u);
gzp[0x3e]=ga;
goto g_30cb_3138;
}
g_30cb_3138:{ /* LDA abx */
GCHARGE(0x3138u,4u);
uint16_t base=(uint16_t)gm[0]|((uint16_t)gm[1]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3138u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_313b;
}
g_30cb_313b:{ /* AND imm */
GCHARGE(0x313bu,2u);
ga&=0x7fu;gn=gz=ga;
goto g_30cb_313d;
}
g_30cb_313d:{ /* TAY imp */
GCHARGE(0x313du,2u);
gy=ga;gn=gz=gy;
goto g_30cb_313e;
}
g_30cb_313e:{ /* LDA iny */
GCHARGE(0x313eu,5u);
uint8_t pointer=0xd2u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x313eu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_3140;
}
g_30cb_3140:{ /* ORA abs */
GCHARGE(0x3140u,4u);
uint16_t base=0x31aau;
ga|=gm[10];gn=gz=ga;
goto g_30cb_3143;
}
g_30cb_3143:{ /* STA abs */
GCHARGE(0x3143u,4u);
uint16_t base=0x316eu;
gm[6]=ga;
goto g_30cb_3146;
}
g_30cb_3146:{ /* LDA iny */
GCHARGE(0x3146u,5u);
uint8_t pointer=0xd4u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3146u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_3148;
}
g_30cb_3148:{ /* STA abs */
GCHARGE(0x3148u,4u);
uint16_t base=0x31aau;
gm[10]=ga;
goto g_30cb_314b;
}
g_30cb_314b:{ /* LDA abx */
GCHARGE(0x314bu,4u);
uint16_t base=(uint16_t)gm[2]|((uint16_t)gm[3]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x314bu,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_314e;
}
g_30cb_314e:{ /* ASL acc */
GCHARGE(0x314eu,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_30cb_314f;
}
g_30cb_314f:{ /* ROR zpg */
GCHARGE(0x314fu,5u);
uint8_t v=gzp[0x3eu];uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v&1u);v=(v>>1)|(carry?128u:0u);
gn=gz=v;
gzp[0x3e]=v;
goto g_30cb_3151;
}
g_30cb_3151:{ /* LSR acc */
GCHARGE(0x3151u,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v&1u);v=(v>>1);
gn=gz=v;
ga=v;
goto g_30cb_3152;
}
g_30cb_3152:{ /* TAY imp */
GCHARGE(0x3152u,2u);
gy=ga;gn=gz=gy;
goto g_30cb_3153;
}
g_30cb_3153:{ /* LDA iny */
GCHARGE(0x3153u,5u);
uint8_t pointer=0xd2u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3153u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_3155;
}
g_30cb_3155:{ /* ORA zpg */
GCHARGE(0x3155u,3u);
ga|=gzp[0x3eu];gn=gz=ga;
goto g_30cb_3157;
}
g_30cb_3157:{ /* ORA abs */
GCHARGE(0x3157u,4u);
uint16_t base=0x31abu;
ga|=gm[11];gn=gz=ga;
goto g_30cb_315a;
}
g_30cb_315a:{ /* STA abs */
GCHARGE(0x315au,4u);
uint16_t base=0x3170u;
gm[7]=ga;
goto g_30cb_315d;
}
g_30cb_315d:{ /* LDA iny */
GCHARGE(0x315du,5u);
uint8_t pointer=0xd4u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x315du,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_315f;
}
g_30cb_315f:{ /* STA abs */
GCHARGE(0x315fu,4u);
uint16_t base=0x31abu;
gm[11]=ga;
goto g_30cb_3162;
}
g_30cb_3162:{ /* LDY zpg */
GCHARGE(0x3162u,3u);
gy=gzp[0x8au];gn=gz=gy;
goto g_30cb_3164;
}
g_30cb_3164:{ /* CPY imm */
GCHARGE(0x3164u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_30cb_3166;
}
g_30cb_3166:{ /* BCS rel */
GCHARGE(0x3166u,2u);if(gp&1u){GCHARGE(0x3166u,1u);goto g_30cb_3173;}
goto g_30cb_3168;
}
g_30cb_3168:{ /* LDA iny */
GCHARGE(0x3168u,5u);
uint8_t pointer=0x99u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3168u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_30cb_316a;
}
g_30cb_316a:{ /* STA abx */
GCHARGE(0x316au,5u);
uint16_t base=(uint16_t)gm[4]|((uint16_t)gm[5]<<8);
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_30cb_316d;
}
g_30cb_316d:{ /* AND imm */
GCHARGE(0x316du,2u);
ga&=gm[6];gn=gz=ga;
goto g_30cb_316f;
}
g_30cb_316f:{ /* EOR imm */
GCHARGE(0x316fu,2u);
ga^=gm[7];gn=gz=ga;
goto g_30cb_3171;
}
g_30cb_3171:{ /* STA iny */
GCHARGE(0x3171u,6u);
uint8_t pointer=0x99u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_30cb_3173;
}
g_30cb_3173:{ /* INX imp */
GCHARGE(0x3173u,2u);
gx++;gn=gz=gx;
goto g_30cb_3174;
}
g_30cb_3174:{ /* INY imp */
GCHARGE(0x3174u,2u);
gy++;gn=gz=gy;
goto g_30cb_3175;
}
g_30cb_3175:{ /* STY zpg */
GCHARGE(0x3175u,3u);
gzp[0x8a]=gy;
goto g_30cb_3177;
}
g_30cb_3177:{ /* DEC zpg */
GCHARGE(0x3177u,5u);
uint8_t v=(uint8_t)(gzp[0x8bu]-1u);gn=gz=v;
gzp[0x8b]=v;
goto g_30cb_3179;
}
g_30cb_3179:{ /* BMI rel */
GCHARGE(0x3179u,2u);if(gn&128u){GCHARGE(0x3179u,1u);goto g_30cb_319e;}
goto g_30cb_317b;
}
g_30cb_317b:{ /* BNE rel */
GCHARGE(0x317bu,2u);if(gz){GCHARGE(0x317bu,1u);goto g_30cb_3134;}
goto g_30cb_317d;
}
g_30cb_317d:{ /* INC abs */
GCHARGE(0x317du,6u);
uint16_t base=0x316bu;
uint8_t v=(uint8_t)(gm[4]+1u);gn=gz=v;
gm[4]=v;
goto g_30cb_3180;
}
g_30cb_3180:{ /* BNE rel */
GCHARGE(0x3180u,2u);if(gz){GCHARGE(0x3180u,1u);goto g_30cb_3185;}
goto g_30cb_3182;
}
g_30cb_3182:{ /* INC abs */
GCHARGE(0x3182u,6u);
uint16_t base=0x316cu;
uint8_t v=(uint8_t)(gm[5]+1u);gn=gz=v;
gm[5]=v;
goto g_30cb_3185;
}
g_30cb_3185:{ /* DEX imp */
GCHARGE(0x3185u,2u);
gx--;gn=gz=gx;
goto g_30cb_3186;
}
g_30cb_3186:{ /* CPY imm */
GCHARGE(0x3186u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_30cb_3188;
}
g_30cb_3188:{ /* BCS rel */
GCHARGE(0x3188u,2u);if(gp&1u){GCHARGE(0x3188u,1u);goto g_30cb_3162;}
goto g_30cb_318a;
}
g_30cb_318a:{ /* LDA abs */
GCHARGE(0x318au,4u);
uint16_t base=0x31aau;
ga=gm[10];gn=gz=ga;
goto g_30cb_318d;
}
g_30cb_318d:{ /* ORA abs */
GCHARGE(0x318du,4u);
uint16_t base=0x31acu;
ga|=gm[12];gn=gz=ga;
goto g_30cb_3190;
}
g_30cb_3190:{ /* STA abs */
GCHARGE(0x3190u,4u);
uint16_t base=0x316eu;
gm[6]=ga;
goto g_30cb_3193;
}
g_30cb_3193:{ /* LDA abs */
GCHARGE(0x3193u,4u);
uint16_t base=0x31abu;
ga=gm[11];gn=gz=ga;
goto g_30cb_3196;
}
g_30cb_3196:{ /* ORA zpg */
GCHARGE(0x3196u,3u);
ga|=gzp[0x3eu];gn=gz=ga;
goto g_30cb_3198;
}
g_30cb_3198:{ /* STA abs */
GCHARGE(0x3198u,4u);
uint16_t base=0x3170u;
gm[7]=ga;
goto g_30cb_319b;
}
g_30cb_319b:{ /* JMP abs */
GCHARGE(0x319bu,3u);
goto g_30cb_3162;
}
g_30cb_319e:{ /* INC zpg */
GCHARGE(0x319eu,5u);
uint8_t v=(uint8_t)(gzp[0x8cu]+1u);gn=gz=v;
gzp[0x8c]=v;
goto g_30cb_31a0;
}
g_30cb_31a0:{ /* DEC zpg */
GCHARGE(0x31a0u,5u);
uint8_t v=(uint8_t)(gzp[0x89u]-1u);gn=gz=v;
gzp[0x89]=v;
goto g_30cb_31a2;
}
g_30cb_31a2:{ /* BEQ rel */
GCHARGE(0x31a2u,2u);if(!gz){GCHARGE(0x31a2u,1u);goto g_30cb_31a7;}
goto g_30cb_31a4;
}
g_30cb_31a4:{ /* JMP abs */
GCHARGE(0x31a4u,3u);
goto g_30cb_30fe;
}
g_30cb_31a7:{ /* RTS imp */
GCHARGE(0x31a7u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_39ea(void){uint16_t gc=0;goto g_39ea_39ea;
g_39ea_39ea:{ /* STX abs */
GCHARGE(0x39eau,4u);
uint16_t base=0x03c0u;
gio=gx;
goto g_39ea_39ed;
}
g_39ea_39ed:{ /* LDA imm */
GCHARGE(0x39edu,2u);
ga=0x10u;gn=gz=ga;
goto g_39ea_39ef;
}
g_39ea_39ef:{ /* JSR abs */
GCHARGE(0x39efu,6u);
gpush(0x39u);gpush(0xf1u);gc+=gf_3251();
goto g_39ea_39f2;
}
g_39ea_39f2:{ /* CLC imp */
GCHARGE(0x39f2u,2u);
gp&=0xfeu;
goto g_39ea_39f3;
}
g_39ea_39f3:{ /* ADC imm */
GCHARGE(0x39f3u,2u);
gadc(0x85u,0);
goto g_39ea_39f5;
}
g_39ea_39f5:{ /* PHA imp */
GCHARGE(0x39f5u,3u);
gpush(ga);
goto g_39ea_39f6;
}
g_39ea_39f6:{ /* TYA imp */
GCHARGE(0x39f6u,2u);
ga=gy;gn=gz=ga;
goto g_39ea_39f7;
}
g_39ea_39f7:{ /* ADC imm */
GCHARGE(0x39f7u,2u);
gadc(0x3au,0);
goto g_39ea_39f9;
}
g_39ea_39f9:{ /* TAY imp */
GCHARGE(0x39f9u,2u);
gy=ga;gn=gz=gy;
goto g_39ea_39fa;
}
g_39ea_39fa:{ /* PLA imp */
GCHARGE(0x39fau,4u);
ga=gpop();gn=gz=ga;
goto g_39ea_39fb;
}
g_39ea_39fb:{ /* LDX abs */
GCHARGE(0x39fbu,4u);
uint16_t base=0x03c0u;
gx=gio;gn=gz=gx;
goto g_39ea_39fe;
}
g_39ea_39fe:{ /* RTS imp */
GCHARGE(0x39feu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3251(void){uint16_t gc=0;goto g_3251_3251;
g_3251_3251:{ /* LDY imm */
GCHARGE(0x3251u,2u);
gy=0x00u;gn=gz=gy;
goto g_3251_3253;
}
g_3251_3253:{ /* STA abs */
GCHARGE(0x3253u,4u);
uint16_t base=0x3286u;
gm[15]=ga;
goto g_3251_3256;
}
g_3251_3256:{ /* STX abs */
GCHARGE(0x3256u,4u);
uint16_t base=0x3287u;
gm[16]=gx;
goto g_3251_3259;
}
g_3251_3259:{ /* LDA imm */
GCHARGE(0x3259u,2u);
ga=0x00u;gn=gz=ga;
goto g_3251_325b;
}
g_3251_325b:{ /* STA abs */
GCHARGE(0x325bu,4u);
uint16_t base=0x3289u;
gm[18]=ga;
goto g_3251_325e;
}
g_3251_325e:{ /* LDX imm */
GCHARGE(0x325eu,2u);
gx=0x08u;gn=gz=gx;
goto g_3251_3260;
}
g_3251_3260:{ /* ASL acc */
GCHARGE(0x3260u,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_3251_3261;
}
g_3251_3261:{ /* ROL abs */
GCHARGE(0x3261u,6u);
uint16_t base=0x3289u;
uint8_t v=gm[18];uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1)|carry;
gn=gz=v;
gm[18]=v;
goto g_3251_3264;
}
g_3251_3264:{ /* ASL abs */
GCHARGE(0x3264u,6u);
uint16_t base=0x3287u;
uint8_t v=gm[16];
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
gm[16]=v;
goto g_3251_3267;
}
g_3251_3267:{ /* BCC rel */
GCHARGE(0x3267u,2u);if(!(gp&1u)){GCHARGE(0x3267u,1u);goto g_3251_3272;}
goto g_3251_3269;
}
g_3251_3269:{ /* CLC imp */
GCHARGE(0x3269u,2u);
gp&=0xfeu;
goto g_3251_326a;
}
g_3251_326a:{ /* ADC abs */
GCHARGE(0x326au,4u);
uint16_t base=0x3286u;
gadc(gm[15],0);
goto g_3251_326d;
}
g_3251_326d:{ /* BCC rel */
GCHARGE(0x326du,2u);if(!(gp&1u)){GCHARGE(0x326du,1u);goto g_3251_3272;}
goto g_3251_326f;
}
g_3251_326f:{ /* INC abs */
GCHARGE(0x326fu,6u);
uint16_t base=0x3289u;
uint8_t v=(uint8_t)(gm[18]+1u);gn=gz=v;
gm[18]=v;
goto g_3251_3272;
}
g_3251_3272:{ /* DEX imp */
GCHARGE(0x3272u,2u);
gx--;gn=gz=gx;
goto g_3251_3273;
}
g_3251_3273:{ /* BNE rel */
GCHARGE(0x3273u,2u);if(gz){GCHARGE(0x3273u,1u);goto g_3251_3260;}
goto g_3251_3275;
}
g_3251_3275:{ /* STA abs */
GCHARGE(0x3275u,4u);
uint16_t base=0x3288u;
gm[17]=ga;
goto g_3251_3278;
}
g_3251_3278:{ /* TYA imp */
GCHARGE(0x3278u,2u);
ga=gy;gn=gz=ga;
goto g_3251_3279;
}
g_3251_3279:{ /* CLC imp */
GCHARGE(0x3279u,2u);
gp&=0xfeu;
goto g_3251_327a;
}
g_3251_327a:{ /* ADC abs */
GCHARGE(0x327au,4u);
uint16_t base=0x3288u;
gadc(gm[17],0);
goto g_3251_327d;
}
g_3251_327d:{ /* BCC rel */
GCHARGE(0x327du,2u);if(!(gp&1u)){GCHARGE(0x327du,1u);goto g_3251_3282;}
goto g_3251_327f;
}
g_3251_327f:{ /* INC abs */
GCHARGE(0x327fu,6u);
uint16_t base=0x3289u;
uint8_t v=(uint8_t)(gm[18]+1u);gn=gz=v;
gm[18]=v;
goto g_3251_3282;
}
g_3251_3282:{ /* LDY abs */
GCHARGE(0x3282u,4u);
uint16_t base=0x3289u;
gy=gm[18];gn=gz=gy;
goto g_3251_3285;
}
g_3251_3285:{ /* RTS imp */
GCHARGE(0x3285u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_394b(void){uint16_t gc=0;goto g_394b_394b;
g_394b_394b:{ /* STX abs */
GCHARGE(0x394bu,4u);
uint16_t base=0x3967u;
gm[43]=gx;
goto g_394b_394e;
}
g_394b_394e:{ /* LDX imm */
GCHARGE(0x394eu,2u);
gx=0x00u;gn=gz=gx;
goto g_394b_3950;
}
g_394b_3950:{ /* STX abs */
GCHARGE(0x3950u,4u);
uint16_t base=0x3968u;
gm[44]=gx;
goto g_394b_3953;
}
g_394b_3953:{ /* LDA abx */
GCHARGE(0x3953u,4u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3953u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_394b_3956;
}
g_394b_3956:{ /* BPL rel */
GCHARGE(0x3956u,2u);if(!(gn&128u)){GCHARGE(0x3956u,1u);goto g_394b_395b;}
goto g_394b_3958;
}
g_394b_3958:{ /* JSR abs */
GCHARGE(0x3958u,6u);
gpush(0x39u);gpush(0x5au);gc+=gf_3a56();
goto g_394b_395b;
}
g_394b_395b:{ /* INX imp */
GCHARGE(0x395bu,2u);
gx++;gn=gz=gx;
goto g_394b_395c;
}
g_394b_395c:{ /* STX abs */
GCHARGE(0x395cu,4u);
uint16_t base=0x3968u;
gm[44]=gx;
goto g_394b_395f;
}
g_394b_395f:{ /* CPX abs */
GCHARGE(0x395fu,4u);
uint16_t base=0x3967u;
uint8_t v=gm[43];gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_394b_3962;
}
g_394b_3962:{ /* BCC rel */
GCHARGE(0x3962u,2u);if(!(gp&1u)){GCHARGE(0x3962u,1u);goto g_394b_3953;}
goto g_394b_3964;
}
g_394b_3964:{ /* BEQ rel */
GCHARGE(0x3964u,2u);if(!gz){GCHARGE(0x3964u,1u);goto g_394b_3953;}
goto g_394b_3966;
}
g_394b_3966:{ /* RTS imp */
GCHARGE(0x3966u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3a56(void){uint16_t gc=0;goto g_3a56_3a56;
g_3a56_3a56:{ /* STX abs */
GCHARGE(0x3a56u,4u);
uint16_t base=0x3a84u;
gm[47]=gx;
goto g_3a56_3a59;
}
g_3a56_3a59:{ /* JSR abs */
GCHARGE(0x3a59u,6u);
gpush(0x3au);gpush(0x5bu);gc+=gf_39ea();
goto g_3a56_3a5c;
}
g_3a56_3a5c:{ /* STA zpg */
GCHARGE(0x3a5cu,3u);
gzp[0x30]=ga;
goto g_3a56_3a5e;
}
g_3a56_3a5e:{ /* STY zpg */
GCHARGE(0x3a5eu,3u);
gzp[0x31]=gy;
goto g_3a56_3a60;
}
g_3a56_3a60:{ /* LDY imm */
GCHARGE(0x3a60u,2u);
gy=0x00u;gn=gz=gy;
goto g_3a56_3a62;
}
g_3a56_3a62:{ /* LDA iny */
GCHARGE(0x3a62u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a62u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a56_3a64;
}
g_3a56_3a64:{ /* BPL rel */
GCHARGE(0x3a64u,2u);if(!(gn&128u)){GCHARGE(0x3a64u,1u);goto g_3a56_3a80;}
goto g_3a56_3a66;
}
g_3a56_3a66:{ /* LDY imm */
GCHARGE(0x3a66u,2u);
gy=0x0du;gn=gz=gy;
goto g_3a56_3a68;
}
g_3a56_3a68:{ /* LDX imm */
GCHARGE(0x3a68u,2u);
gx=0x03u;gn=gz=gx;
goto g_3a56_3a6a;
}
g_3a56_3a6a:{ /* LDA iny */
GCHARGE(0x3a6au,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a6au,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a56_3a6c;
}
g_3a56_3a6c:{ /* STA zpx */
GCHARGE(0x3a6cu,4u);
gzp[(uint8_t)(0x86u+gx)]=ga;
goto g_3a56_3a6e;
}
g_3a56_3a6e:{ /* DEY imp */
GCHARGE(0x3a6eu,2u);
gy--;gn=gz=gy;
goto g_3a56_3a6f;
}
g_3a56_3a6f:{ /* DEX imp */
GCHARGE(0x3a6fu,2u);
gx--;gn=gz=gx;
goto g_3a56_3a70;
}
g_3a56_3a70:{ /* BPL rel */
GCHARGE(0x3a70u,2u);if(!(gn&128u)){GCHARGE(0x3a70u,1u);goto g_3a56_3a6a;}
goto g_3a56_3a72;
}
g_3a56_3a72:{ /* LDY imm */
GCHARGE(0x3a72u,2u);
gy=0x0eu;gn=gz=gy;
goto g_3a56_3a74;
}
g_3a56_3a74:{ /* LDA iny */
GCHARGE(0x3a74u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a74u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a56_3a76;
}
g_3a56_3a76:{ /* STA zpg */
GCHARGE(0x3a76u,3u);
gzp[0x93]=ga;
goto g_3a56_3a78;
}
g_3a56_3a78:{ /* INY imp */
GCHARGE(0x3a78u,2u);
gy++;gn=gz=gy;
goto g_3a56_3a79;
}
g_3a56_3a79:{ /* LDA iny */
GCHARGE(0x3a79u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3a79u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3a56_3a7b;
}
g_3a56_3a7b:{ /* STA zpg */
GCHARGE(0x3a7bu,3u);
gzp[0x94]=ga;
goto g_3a56_3a7d;
}
g_3a56_3a7d:{ /* JSR abs */
GCHARGE(0x3a7du,6u);
gpush(0x3au);gpush(0x7fu);gc+=gf_31ad();
goto g_3a56_3a80;
}
g_3a56_3a80:{ /* LDX abs */
GCHARGE(0x3a80u,4u);
uint16_t base=0x3a84u;
gx=gm[47];gn=gz=gx;
goto g_3a56_3a83;
}
g_3a56_3a83:{ /* RTS imp */
GCHARGE(0x3a83u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_31ad(void){uint16_t gc=0;goto g_31ad_31ad;
g_31ad_31ad:{ /* CLC imp */
GCHARGE(0x31adu,2u);
gp&=0xfeu;
goto g_31ad_31ae;
}
g_31ad_31ae:{ /* LDA zpg */
GCHARGE(0x31aeu,3u);
ga=gzp[0x86u];gn=gz=ga;
goto g_31ad_31b0;
}
g_31ad_31b0:{ /* ADC zpg */
GCHARGE(0x31b0u,3u);
gadc(gzp[0x87u],0);
goto g_31ad_31b2;
}
g_31ad_31b2:{ /* STA zpg */
GCHARGE(0x31b2u,3u);
gzp[0x8b]=ga;
goto g_31ad_31b4;
}
g_31ad_31b4:{ /* CLC imp */
GCHARGE(0x31b4u,2u);
gp&=0xfeu;
goto g_31ad_31b5;
}
g_31ad_31b5:{ /* LDA zpg */
GCHARGE(0x31b5u,3u);
ga=gzp[0x88u];gn=gz=ga;
goto g_31ad_31b7;
}
g_31ad_31b7:{ /* ADC zpg */
GCHARGE(0x31b7u,3u);
gadc(gzp[0x89u],0);
goto g_31ad_31b9;
}
g_31ad_31b9:{ /* STA zpg */
GCHARGE(0x31b9u,3u);
gzp[0x8d]=ga;
goto g_31ad_31bb;
}
g_31ad_31bb:{ /* LDA zpg */
GCHARGE(0x31bbu,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_31ad_31bd;
}
g_31ad_31bd:{ /* STA abs */
GCHARGE(0x31bdu,4u);
uint16_t base=0x31ecu;
gm[13]=ga;
goto g_31ad_31c0;
}
g_31ad_31c0:{ /* LDA zpg */
GCHARGE(0x31c0u,3u);
ga=gzp[0x94u];gn=gz=ga;
goto g_31ad_31c2;
}
g_31ad_31c2:{ /* STA abs */
GCHARGE(0x31c2u,4u);
uint16_t base=0x31edu;
gm[14]=ga;
goto g_31ad_31c5;
}
g_31ad_31c5:{ /* LDA zpg */
GCHARGE(0x31c5u,3u);
ga=gzp[0x88u];gn=gz=ga;
goto g_31ad_31c7;
}
g_31ad_31c7:{ /* STA zpg */
GCHARGE(0x31c7u,3u);
gzp[0x8c]=ga;
goto g_31ad_31c9;
}
g_31ad_31c9:{ /* LDX imm */
GCHARGE(0x31c9u,2u);
gx=0x00u;gn=gz=gx;
goto g_31ad_31cb;
}
g_31ad_31cb:{ /* LDY zpg */
GCHARGE(0x31cbu,3u);
gy=gzp[0x8cu];gn=gz=gy;
goto g_31ad_31cd;
}
g_31ad_31cd:{ /* CPY imm */
GCHARGE(0x31cdu,2u);
uint8_t v=0xc0u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_31ad_31cf;
}
g_31ad_31cf:{ /* BCC rel */
GCHARGE(0x31cfu,2u);if(!(gp&1u)){GCHARGE(0x31cfu,1u);goto g_31ad_31d9;}
goto g_31ad_31d1;
}
g_31ad_31d1:{ /* TXA imp */
GCHARGE(0x31d1u,2u);
ga=gx;gn=gz=ga;
goto g_31ad_31d2;
}
g_31ad_31d2:{ /* CLC imp */
GCHARGE(0x31d2u,2u);
gp&=0xfeu;
goto g_31ad_31d3;
}
g_31ad_31d3:{ /* ADC zpg */
GCHARGE(0x31d3u,3u);
gadc(gzp[0x87u],0);
goto g_31ad_31d5;
}
g_31ad_31d5:{ /* TAX imp */
GCHARGE(0x31d5u,2u);
gx=ga;gn=gz=gx;
goto g_31ad_31d6;
}
g_31ad_31d6:{ /* JMP abs */
GCHARGE(0x31d6u,3u);
goto g_31ad_31f6;
}
g_31ad_31d9:{ /* LDA aby */
GCHARGE(0x31d9u,4u);
uint16_t base=0x34fbu;
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x31d9u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_31ad_31dc;
}
g_31ad_31dc:{ /* STA zpg */
GCHARGE(0x31dcu,3u);
gzp[0x97]=ga;
goto g_31ad_31de;
}
g_31ad_31de:{ /* LDA aby */
GCHARGE(0x31deu,4u);
uint16_t base=0x35bbu;
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x31deu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_31ad_31e1;
}
g_31ad_31e1:{ /* ORA zpg */
GCHARGE(0x31e1u,3u);
ga|=gzp[0xe6u];gn=gz=ga;
goto g_31ad_31e3;
}
g_31ad_31e3:{ /* STA zpg */
GCHARGE(0x31e3u,3u);
gzp[0x98]=ga;
goto g_31ad_31e5;
}
g_31ad_31e5:{ /* LDY zpg */
GCHARGE(0x31e5u,3u);
gy=gzp[0x86u];gn=gz=gy;
goto g_31ad_31e7;
}
g_31ad_31e7:{ /* CPY imm */
GCHARGE(0x31e7u,2u);
uint8_t v=0x28u;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_31ad_31e9;
}
g_31ad_31e9:{ /* BCS rel */
GCHARGE(0x31e9u,2u);if(gp&1u){GCHARGE(0x31e9u,1u);goto g_31ad_31f0;}
goto g_31ad_31eb;
}
g_31ad_31eb:{ /* LDA abx */
GCHARGE(0x31ebu,4u);
uint16_t base=(uint16_t)gm[13]|((uint16_t)gm[14]<<8);
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x31ebu,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_31ad_31ee;
}
g_31ad_31ee:{ /* STA iny */
GCHARGE(0x31eeu,6u);
uint8_t pointer=0x97u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_31ad_31f0;
}
g_31ad_31f0:{ /* INX imp */
GCHARGE(0x31f0u,2u);
gx++;gn=gz=gx;
goto g_31ad_31f1;
}
g_31ad_31f1:{ /* INY imp */
GCHARGE(0x31f1u,2u);
gy++;gn=gz=gy;
goto g_31ad_31f2;
}
g_31ad_31f2:{ /* CPY zpg */
GCHARGE(0x31f2u,3u);
uint8_t v=gzp[0x8bu];gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_31ad_31f4;
}
g_31ad_31f4:{ /* BNE rel */
GCHARGE(0x31f4u,2u);if(gz){GCHARGE(0x31f4u,1u);goto g_31ad_31e7;}
goto g_31ad_31f6;
}
g_31ad_31f6:{ /* INC zpg */
GCHARGE(0x31f6u,5u);
uint8_t v=(uint8_t)(gzp[0x8cu]+1u);gn=gz=v;
gzp[0x8c]=v;
goto g_31ad_31f8;
}
g_31ad_31f8:{ /* LDY zpg */
GCHARGE(0x31f8u,3u);
gy=gzp[0x8cu];gn=gz=gy;
goto g_31ad_31fa;
}
g_31ad_31fa:{ /* CPY zpg */
GCHARGE(0x31fau,3u);
uint8_t v=gzp[0x8du];gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_31ad_31fc;
}
g_31ad_31fc:{ /* BNE rel */
GCHARGE(0x31fcu,2u);if(gz){GCHARGE(0x31fcu,1u);goto g_31ad_31cd;}
goto g_31ad_31fe;
}
g_31ad_31fe:{ /* RTS imp */
GCHARGE(0x31feu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_38ba(void){uint16_t gc=0;goto g_38ba_38ba;
g_38ba_38ba:{ /* STX abs */
GCHARGE(0x38bau,4u);
uint16_t base=0x3931u;
gm[42]=gx;
goto g_38ba_38bd;
}
g_38ba_38bd:{ /* LDA imm */
GCHARGE(0x38bdu,2u);
ga=0x00u;gn=gz=ga;
goto g_38ba_38bf;
}
g_38ba_38bf:{ /* STA abx */
GCHARGE(0x38bfu,5u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_38c2;
}
g_38ba_38c2:{ /* DEX imp */
GCHARGE(0x38c2u,2u);
gx--;gn=gz=gx;
goto g_38ba_38c3;
}
g_38ba_38c3:{ /* BPL rel */
GCHARGE(0x38c3u,2u);if(!(gn&128u)){GCHARGE(0x38c3u,1u);goto g_38ba_38bf;}
goto g_38ba_38c5;
}
g_38ba_38c5:{ /* LDX abs */
GCHARGE(0x38c5u,4u);
uint16_t base=0x3931u;
gx=gm[42];gn=gz=gx;
goto g_38ba_38c8;
}
g_38ba_38c8:{ /* LDA imm */
GCHARGE(0x38c8u,2u);
ga=0x80u;gn=gz=ga;
goto g_38ba_38ca;
}
g_38ba_38ca:{ /* STA abx */
GCHARGE(0x38cau,5u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_38cd;
}
g_38ba_38cd:{ /* CPX imm */
GCHARGE(0x38cdu,2u);
uint8_t v=0x00u;gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_38ba_38cf;
}
g_38ba_38cf:{ /* BEQ rel */
GCHARGE(0x38cfu,2u);if(!gz){GCHARGE(0x38cfu,2u);goto g_38ba_392d;}
goto g_38ba_38d1;
}
g_38ba_38d1:{ /* JSR abs */
GCHARGE(0x38d1u,6u);
gpush(0x38u);gpush(0xd3u);gc+=gf_39ea();
goto g_38ba_38d4;
}
g_38ba_38d4:{ /* STA zpg */
GCHARGE(0x38d4u,3u);
gzp[0x30]=ga;
goto g_38ba_38d6;
}
g_38ba_38d6:{ /* STY zpg */
GCHARGE(0x38d6u,3u);
gzp[0x31]=gy;
goto g_38ba_38d8;
}
g_38ba_38d8:{ /* JSR abs */
GCHARGE(0x38d8u,6u);
gpush(0x38u);gpush(0xdau);gc+=gf_3969();
goto g_38ba_38db;
}
g_38ba_38db:{ /* LDA imm */
GCHARGE(0x38dbu,2u);
ga=0xb5u;gn=gz=ga;
goto g_38ba_38dd;
}
g_38ba_38dd:{ /* LDY imm */
GCHARGE(0x38ddu,2u);
gy=0x3au;gn=gz=gy;
goto g_38ba_38df;
}
g_38ba_38df:{ /* JSR abs */
GCHARGE(0x38dfu,6u);
gpush(0x38u);gpush(0xe1u);gc+=gf_328a();
goto g_38ba_38e2;
}
g_38ba_38e2:{ /* JSR abs */
GCHARGE(0x38e2u,6u);
gpush(0x38u);gpush(0xe4u);gc+=gf_39c9();
goto g_38ba_38e5;
}
g_38ba_38e5:{ /* LDY imm */
GCHARGE(0x38e5u,2u);
gy=0x02u;gn=gz=gy;
goto g_38ba_38e7;
}
g_38ba_38e7:{ /* LDA abs */
GCHARGE(0x38e7u,4u);
uint16_t base=0x3931u;
ga=gm[42];gn=gz=ga;
goto g_38ba_38ea;
}
g_38ba_38ea:{ /* ASL acc */
GCHARGE(0x38eau,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_38ba_38eb;
}
g_38ba_38eb:{ /* ASL acc */
GCHARGE(0x38ebu,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_38ba_38ec;
}
g_38ba_38ec:{ /* TAX imp */
GCHARGE(0x38ecu,2u);
gx=ga;gn=gz=gx;
goto g_38ba_38ed;
}
g_38ba_38ed:{ /* LDA iny */
GCHARGE(0x38edu,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x38edu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_38ba_38ef;
}
g_38ba_38ef:{ /* STA abx */
GCHARGE(0x38efu,5u);
uint16_t base=0x3ab5u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_38f2;
}
g_38ba_38f2:{ /* INY imp */
GCHARGE(0x38f2u,2u);
gy++;gn=gz=gy;
goto g_38ba_38f3;
}
g_38ba_38f3:{ /* INX imp */
GCHARGE(0x38f3u,2u);
gx++;gn=gz=gx;
goto g_38ba_38f4;
}
g_38ba_38f4:{ /* INX imp */
GCHARGE(0x38f4u,2u);
gx++;gn=gz=gx;
goto g_38ba_38f5;
}
g_38ba_38f5:{ /* CLC imp */
GCHARGE(0x38f5u,2u);
gp&=0xfeu;
goto g_38ba_38f6;
}
g_38ba_38f6:{ /* ADC iny */
GCHARGE(0x38f6u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x38f6u,((base&255u)+gy>255u));
gadc(gr(address),0);
goto g_38ba_38f8;
}
g_38ba_38f8:{ /* STA abx */
GCHARGE(0x38f8u,5u);
uint16_t base=0x3ab5u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_38fb;
}
g_38ba_38fb:{ /* INY imp */
GCHARGE(0x38fbu,2u);
gy++;gn=gz=gy;
goto g_38ba_38fc;
}
g_38ba_38fc:{ /* DEX imp */
GCHARGE(0x38fcu,2u);
gx--;gn=gz=gx;
goto g_38ba_38fd;
}
g_38ba_38fd:{ /* LDA iny */
GCHARGE(0x38fdu,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x38fdu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_38ba_38ff;
}
g_38ba_38ff:{ /* STA abx */
GCHARGE(0x38ffu,5u);
uint16_t base=0x3ab5u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_3902;
}
g_38ba_3902:{ /* INY imp */
GCHARGE(0x3902u,2u);
gy++;gn=gz=gy;
goto g_38ba_3903;
}
g_38ba_3903:{ /* INX imp */
GCHARGE(0x3903u,2u);
gx++;gn=gz=gx;
goto g_38ba_3904;
}
g_38ba_3904:{ /* INX imp */
GCHARGE(0x3904u,2u);
gx++;gn=gz=gx;
goto g_38ba_3905;
}
g_38ba_3905:{ /* CLC imp */
GCHARGE(0x3905u,2u);
gp&=0xfeu;
goto g_38ba_3906;
}
g_38ba_3906:{ /* ADC iny */
GCHARGE(0x3906u,5u);
uint8_t pointer=0x30u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3906u,((base&255u)+gy>255u));
gadc(gr(address),0);
goto g_38ba_3908;
}
g_38ba_3908:{ /* SEC imp */
GCHARGE(0x3908u,2u);
gp|=1u;
goto g_38ba_3909;
}
g_38ba_3909:{ /* SBC imm */
GCHARGE(0x3909u,2u);
gadc(0x01u,1);
goto g_38ba_390b;
}
g_38ba_390b:{ /* STA abx */
GCHARGE(0x390bu,5u);
uint16_t base=0x3ab5u;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_38ba_390e;
}
g_38ba_390e:{ /* LDX abs */
GCHARGE(0x390eu,4u);
uint16_t base=0x3931u;
gx=gm[42];gn=gz=gx;
goto g_38ba_3911;
}
g_38ba_3911:{ /* LDA imm */
GCHARGE(0x3911u,2u);
ga=0xb5u;gn=gz=ga;
goto g_38ba_3913;
}
g_38ba_3913:{ /* LDY imm */
GCHARGE(0x3913u,2u);
gy=0x3au;gn=gz=gy;
goto g_38ba_3915;
}
g_38ba_3915:{ /* JSR abs */
GCHARGE(0x3915u,6u);
gpush(0x39u);gpush(0x17u);gc+=gf_328a();
goto g_38ba_3918;
}
g_38ba_3918:{ /* JSR abs */
GCHARGE(0x3918u,6u);
gpush(0x39u);gpush(0x1au);gc+=gf_39c9();
goto g_38ba_391b;
}
g_38ba_391b:{ /* BCC rel */
GCHARGE(0x391bu,2u);if(!(gp&1u)){GCHARGE(0x391bu,1u);goto g_38ba_392d;}
goto g_38ba_391d;
}
g_38ba_391d:{ /* DEC abs */
GCHARGE(0x391du,6u);
uint16_t base=0x3931u;
uint8_t v=(uint8_t)(gm[42]-1u);gn=gz=v;
gm[42]=v;
goto g_38ba_3920;
}
g_38ba_3920:{ /* BEQ rel */
GCHARGE(0x3920u,2u);if(!gz){GCHARGE(0x3920u,1u);goto g_38ba_392d;}
goto g_38ba_3922;
}
g_38ba_3922:{ /* LDX abs */
GCHARGE(0x3922u,4u);
uint16_t base=0x3931u;
gx=gm[42];gn=gz=gx;
goto g_38ba_3925;
}
g_38ba_3925:{ /* LDA abx */
GCHARGE(0x3925u,4u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x3925u,((base&255u)+gx>255u));
ga=gr(address);gn=gz=ga;
goto g_38ba_3928;
}
g_38ba_3928:{ /* BMI rel */
GCHARGE(0x3928u,2u);if(gn&128u){GCHARGE(0x3928u,1u);goto g_38ba_390e;}
goto g_38ba_392a;
}
g_38ba_392a:{ /* DEX imp */
GCHARGE(0x392au,2u);
gx--;gn=gz=gx;
goto g_38ba_392b;
}
g_38ba_392b:{ /* BPL rel */
GCHARGE(0x392bu,2u);if(!(gn&128u)){GCHARGE(0x392bu,1u);goto g_38ba_3925;}
goto g_38ba_392d;
}
g_38ba_392d:{ /* LDX abs */
GCHARGE(0x392du,4u);
uint16_t base=0x3931u;
gx=gm[42];gn=gz=gx;
goto g_38ba_3930;
}
g_38ba_3930:{ /* RTS imp */
GCHARGE(0x3930u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_39c9(void){uint16_t gc=0;goto g_39c9_39c9;
g_39c9_39c9:{ /* STA zpg */
GCHARGE(0x39c9u,3u);
gzp[0x93]=ga;
goto g_39c9_39cb;
}
g_39c9_39cb:{ /* STY zpg */
GCHARGE(0x39cbu,3u);
gzp[0x94]=gy;
goto g_39c9_39cd;
}
g_39c9_39cd:{ /* LSR abs */
GCHARGE(0x39cdu,6u);
uint16_t base=0x39e9u;
uint8_t v=gm[45];
gp=(gp&0xfeu)|(v&1u);v=(v>>1);
gn=gz=v;
gm[45]=v;
goto g_39c9_39d0;
}
g_39c9_39d0:{ /* LDY abs */
GCHARGE(0x39d0u,4u);
uint16_t base=0x3931u;
gy=gm[42];gn=gz=gy;
goto g_39c9_39d3;
}
g_39c9_39d3:{ /* DEY imp */
GCHARGE(0x39d3u,2u);
gy--;gn=gz=gy;
goto g_39c9_39d4;
}
g_39c9_39d4:{ /* LDA iny */
GCHARGE(0x39d4u,5u);
uint8_t pointer=0x93u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x39d4u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_39c9_39d6;
}
g_39c9_39d6:{ /* ORA aby */
GCHARGE(0x39d6u,4u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x39d6u,((base&255u)+gy>255u));
ga|=gr(address);gn=gz=ga;
goto g_39c9_39d9;
}
g_39c9_39d9:{ /* STA aby */
GCHARGE(0x39d9u,5u);
uint16_t base=0x3ac1u;
uint16_t address=(uint16_t)(base+gy);
gw(address,ga);
goto g_39c9_39dc;
}
g_39c9_39dc:{ /* ORA abs */
GCHARGE(0x39dcu,4u);
uint16_t base=0x39e9u;
ga|=gm[45];gn=gz=ga;
goto g_39c9_39df;
}
g_39c9_39df:{ /* STA abs */
GCHARGE(0x39dfu,4u);
uint16_t base=0x39e9u;
gm[45]=ga;
goto g_39c9_39e2;
}
g_39c9_39e2:{ /* DEY imp */
GCHARGE(0x39e2u,2u);
gy--;gn=gz=gy;
goto g_39c9_39e3;
}
g_39c9_39e3:{ /* BPL rel */
GCHARGE(0x39e3u,2u);if(!(gn&128u)){GCHARGE(0x39e3u,1u);goto g_39c9_39d4;}
goto g_39c9_39e5;
}
g_39c9_39e5:{ /* ASL abs */
GCHARGE(0x39e5u,6u);
uint16_t base=0x39e9u;
uint8_t v=gm[45];
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
gm[45]=v;
goto g_39c9_39e8;
}
g_39c9_39e8:{ /* RTS imp */
GCHARGE(0x39e8u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_328a(void){uint16_t gc=0;goto g_328a_328a;
g_328a_328a:{ /* STA zpg */
GCHARGE(0x328au,3u);
gzp[0x8a]=ga;
goto g_328a_328c;
}
g_328a_328c:{ /* STY zpg */
GCHARGE(0x328cu,3u);
gzp[0x8b]=gy;
goto g_328a_328e;
}
g_328a_328e:{ /* STX abs */
GCHARGE(0x328eu,4u);
uint16_t base=0x32f3u;
gm[19]=gx;
goto g_328a_3291;
}
g_328a_3291:{ /* TXA imp */
GCHARGE(0x3291u,2u);
ga=gx;gn=gz=ga;
goto g_328a_3292;
}
g_328a_3292:{ /* LDX imm */
GCHARGE(0x3292u,2u);
gx=0x86u;gn=gz=gx;
goto g_328a_3294;
}
g_328a_3294:{ /* JSR abs */
GCHARGE(0x3294u,6u);
gpush(0x32u);gpush(0x96u);gc+=gf_332a();
goto g_328a_3297;
}
g_328a_3297:{ /* LDA imm */
GCHARGE(0x3297u,2u);
ga=0x00u;gn=gz=ga;
goto g_328a_3299;
}
g_328a_3299:{ /* STA abs */
GCHARGE(0x3299u,4u);
uint16_t base=0x32f5u;
gm[21]=ga;
goto g_328a_329c;
}
g_328a_329c:{ /* STA abs */
GCHARGE(0x329cu,4u);
uint16_t base=0x32f4u;
gm[20]=ga;
goto g_328a_329f;
}
g_328a_329f:{ /* LDX imm */
GCHARGE(0x329fu,2u);
gx=0x88u;gn=gz=gx;
goto g_328a_32a1;
}
g_328a_32a1:{ /* JSR abs */
GCHARGE(0x32a1u,6u);
gpush(0x32u);gpush(0xa3u);gc+=gf_332a();
goto g_328a_32a4;
}
g_328a_32a4:{ /* LDA imm */
GCHARGE(0x32a4u,2u);
ga=0xd7u;gn=gz=ga;
goto g_328a_32a6;
}
g_328a_32a6:{ /* JSR abs */
GCHARGE(0x32a6u,6u);
gpush(0x32u);gpush(0xa8u);gc+=gf_32f6();
goto g_328a_32a9;
}
g_328a_32a9:{ /* LDX abs */
GCHARGE(0x32a9u,4u);
uint16_t base=0x32f4u;
gx=gm[20];gn=gz=gx;
goto g_328a_32ac;
}
g_328a_32ac:{ /* ROR abx */
GCHARGE(0x32acu,6u);
uint16_t base=0x333du;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x32acu,((base&255u)+gx>255u));
uint8_t v=gr(address);uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v&1u);v=(v>>1)|(carry?128u:0u);
gn=gz=v;
gw(address,v);
goto g_328a_32af;
}
g_328a_32af:{ /* INC abs */
GCHARGE(0x32afu,6u);
uint16_t base=0x32f4u;
uint8_t v=(uint8_t)(gm[20]+1u);gn=gz=v;
gm[20]=v;
goto g_328a_32b2;
}
g_328a_32b2:{ /* LDA abs */
GCHARGE(0x32b2u,4u);
uint16_t base=0x32f4u;
ga=gm[20];gn=gz=ga;
goto g_328a_32b5;
}
g_328a_32b5:{ /* CMP abs */
GCHARGE(0x32b5u,4u);
uint16_t base=0x32f3u;
uint8_t v=gm[19];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_328a_32b8;
}
g_328a_32b8:{ /* BCC rel */
GCHARGE(0x32b8u,2u);if(!(gp&1u)){GCHARGE(0x32b8u,1u);goto g_328a_329f;}
goto g_328a_32ba;
}
g_328a_32ba:{ /* LDA abs */
GCHARGE(0x32bau,4u);
uint16_t base=0x32f3u;
ga=gm[19];gn=gz=ga;
goto g_328a_32bd;
}
g_328a_32bd:{ /* LDX imm */
GCHARGE(0x32bdu,2u);
gx=0x86u;gn=gz=gx;
goto g_328a_32bf;
}
g_328a_32bf:{ /* JSR abs */
GCHARGE(0x32bfu,6u);
gpush(0x32u);gpush(0xc1u);gc+=gf_3328();
goto g_328a_32c2;
}
g_328a_32c2:{ /* LDA imm */
GCHARGE(0x32c2u,2u);
ga=0x00u;gn=gz=ga;
goto g_328a_32c4;
}
g_328a_32c4:{ /* STA abs */
GCHARGE(0x32c4u,4u);
uint16_t base=0x32f4u;
gm[20]=ga;
goto g_328a_32c7;
}
g_328a_32c7:{ /* LDX imm */
GCHARGE(0x32c7u,2u);
gx=0x88u;gn=gz=gx;
goto g_328a_32c9;
}
g_328a_32c9:{ /* JSR abs */
GCHARGE(0x32c9u,6u);
gpush(0x32u);gpush(0xcbu);gc+=gf_3328();
goto g_328a_32cc;
}
g_328a_32cc:{ /* LDA imm */
GCHARGE(0x32ccu,2u);
ga=0x3fu;gn=gz=ga;
goto g_328a_32ce;
}
g_328a_32ce:{ /* JSR abs */
GCHARGE(0x32ceu,6u);
gpush(0x32u);gpush(0xd0u);gc+=gf_32f6();
goto g_328a_32d1;
}
g_328a_32d1:{ /* LDX abs */
GCHARGE(0x32d1u,4u);
uint16_t base=0x32f4u;
gx=gm[20];gn=gz=gx;
goto g_328a_32d4;
}
g_328a_32d4:{ /* AND abx */
GCHARGE(0x32d4u,4u);
uint16_t base=0x333du;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x32d4u,((base&255u)+gx>255u));
ga&=gr(address);gn=gz=ga;
goto g_328a_32d7;
}
g_328a_32d7:{ /* STA abx */
GCHARGE(0x32d7u,5u);
uint16_t base=0x333du;
uint16_t address=(uint16_t)(base+gx);
gw(address,ga);
goto g_328a_32da;
}
g_328a_32da:{ /* ORA abs */
GCHARGE(0x32dau,4u);
uint16_t base=0x32f5u;
ga|=gm[21];gn=gz=ga;
goto g_328a_32dd;
}
g_328a_32dd:{ /* STA abs */
GCHARGE(0x32ddu,4u);
uint16_t base=0x32f5u;
gm[21]=ga;
goto g_328a_32e0;
}
g_328a_32e0:{ /* INC abs */
GCHARGE(0x32e0u,6u);
uint16_t base=0x32f4u;
uint8_t v=(uint8_t)(gm[20]+1u);gn=gz=v;
gm[20]=v;
goto g_328a_32e3;
}
g_328a_32e3:{ /* LDA abs */
GCHARGE(0x32e3u,4u);
uint16_t base=0x32f4u;
ga=gm[20];gn=gz=ga;
goto g_328a_32e6;
}
g_328a_32e6:{ /* CMP abs */
GCHARGE(0x32e6u,4u);
uint16_t base=0x32f3u;
uint8_t v=gm[19];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_328a_32e9;
}
g_328a_32e9:{ /* BCC rel */
GCHARGE(0x32e9u,2u);if(!(gp&1u)){GCHARGE(0x32e9u,1u);goto g_328a_32c7;}
goto g_328a_32eb;
}
g_328a_32eb:{ /* ASL abs */
GCHARGE(0x32ebu,6u);
uint16_t base=0x32f5u;
uint8_t v=gm[21];
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
gm[21]=v;
goto g_328a_32ee;
}
g_328a_32ee:{ /* LDA imm */
GCHARGE(0x32eeu,2u);
ga=0x3du;gn=gz=ga;
goto g_328a_32f0;
}
g_328a_32f0:{ /* LDY imm */
GCHARGE(0x32f0u,2u);
gy=0x33u;gn=gz=gy;
goto g_328a_32f2;
}
g_328a_32f2:{ /* RTS imp */
GCHARGE(0x32f2u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_32f6(void){uint16_t gc=0;goto g_32f6_32f6;
g_32f6_32f6:{ /* STA abs */
GCHARGE(0x32f6u,4u);
uint16_t base=0x3301u;
gm[22]=ga;
goto g_32f6_32f9;
}
g_32f6_32f9:{ /* LDY imm */
GCHARGE(0x32f9u,2u);
gy=0xffu;gn=gz=gy;
goto g_32f6_32fb;
}
g_32f6_32fb:{ /* LDX imm */
GCHARGE(0x32fbu,2u);
gx=0x03u;gn=gz=gx;
goto g_32f6_32fd;
}
g_32f6_32fd:{ /* LDA zpx */
GCHARGE(0x32fdu,4u);
ga=gzp[(uint8_t)(0x86u+gx)];gn=gz=ga;
goto g_32f6_32ff;
}
g_32f6_32ff:{ /* CLC imp */
GCHARGE(0x32ffu,2u);
gp&=0xfeu;
goto g_32f6_3300;
}
g_32f6_3300:{ /* ADC imm */
GCHARGE(0x3300u,2u);
gadc(gm[22],0);
goto g_32f6_3302;
}
g_32f6_3302:{ /* STA zpx */
GCHARGE(0x3302u,4u);
gzp[(uint8_t)(0x93u+gx)]=ga;
goto g_32f6_3304;
}
g_32f6_3304:{ /* BCC rel */
GCHARGE(0x3304u,2u);if(!(gp&1u)){GCHARGE(0x3304u,1u);goto g_32f6_3308;}
goto g_32f6_3306;
}
g_32f6_3306:{ /* STY zpx */
GCHARGE(0x3306u,4u);
gzp[(uint8_t)(0x93u+gx)]=gy;
goto g_32f6_3308;
}
g_32f6_3308:{ /* DEX imp */
GCHARGE(0x3308u,2u);
gx--;gn=gz=gx;
goto g_32f6_3309;
}
g_32f6_3309:{ /* BPL rel */
GCHARGE(0x3309u,2u);if(!(gn&128u)){GCHARGE(0x3309u,2u);goto g_32f6_32fd;}
goto g_32f6_330b;
}
g_32f6_330b:{ /* LDA zpg */
GCHARGE(0x330bu,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_32f6_330d;
}
g_32f6_330d:{ /* CMP zpg */
GCHARGE(0x330du,3u);
uint8_t v=gzp[0x96u];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_32f6_330f;
}
g_32f6_330f:{ /* BEQ rel */
GCHARGE(0x330fu,2u);if(!gz){GCHARGE(0x330fu,1u);goto g_32f6_3321;}
goto g_32f6_3311;
}
g_32f6_3311:{ /* BCS rel */
GCHARGE(0x3311u,2u);if(gp&1u){GCHARGE(0x3311u,1u);goto g_32f6_3323;}
goto g_32f6_3313;
}
g_32f6_3313:{ /* CMP zpg */
GCHARGE(0x3313u,3u);
uint8_t v=gzp[0x95u];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_32f6_3315;
}
g_32f6_3315:{ /* BCS rel */
GCHARGE(0x3315u,2u);if(gp&1u){GCHARGE(0x3315u,1u);goto g_32f6_3321;}
goto g_32f6_3317;
}
g_32f6_3317:{ /* LDA zpg */
GCHARGE(0x3317u,3u);
ga=gzp[0x94u];gn=gz=ga;
goto g_32f6_3319;
}
g_32f6_3319:{ /* CMP zpg */
GCHARGE(0x3319u,3u);
uint8_t v=gzp[0x96u];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_32f6_331b;
}
g_32f6_331b:{ /* BCS rel */
GCHARGE(0x331bu,2u);if(gp&1u){GCHARGE(0x331bu,1u);goto g_32f6_3321;}
goto g_32f6_331d;
}
g_32f6_331d:{ /* CMP zpg */
GCHARGE(0x331du,3u);
uint8_t v=gzp[0x95u];gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_32f6_331f;
}
g_32f6_331f:{ /* BCC rel */
GCHARGE(0x331fu,2u);if(!(gp&1u)){GCHARGE(0x331fu,1u);goto g_32f6_3323;}
goto g_32f6_3321;
}
g_32f6_3321:{ /* SEC imp */
GCHARGE(0x3321u,2u);
gp|=1u;
goto g_32f6_3322;
}
g_32f6_3322:{ /* BIT zpg */
GCHARGE(0x3322u,3u);
uint8_t v=gzp[0x18u];gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_32f6_3324;
}
g_32f6_3323:{ /* CLC imp */
GCHARGE(0x3323u,2u);
gp&=0xfeu;
goto g_32f6_3324;
}
g_32f6_3324:{ /* PHP imp */
GCHARGE(0x3324u,3u);
gp=(gp&0x7fu)|(gn&128u);gp=gz?(gp&0xfdu):(gp|2u);gpush(gp|0x30u);
goto g_32f6_3325;
}
g_32f6_3325:{ /* ROR acc */
GCHARGE(0x3325u,2u);
uint8_t v=ga;uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v&1u);v=(v>>1)|(carry?128u:0u);
gn=gz=v;
ga=v;
goto g_32f6_3326;
}
g_32f6_3326:{ /* PLP imp */
GCHARGE(0x3326u,4u);
gn=gp=gpop()&0xcfu;gz=!(gp&2u);
goto g_32f6_3327;
}
g_32f6_3327:{ /* RTS imp */
GCHARGE(0x3327u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3328(void){uint16_t gc=0;goto g_3328_3328;
g_3328_3328:{ /* ASL acc */
GCHARGE(0x3328u,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_3328_3329;
}
g_3328_3329:{ /* BIT abs */
GCHARGE(0x3329u,4u);
uint16_t base=0x2c0au;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_3328_332c;
}
g_3328_332c:{ /* SEC imp */
GCHARGE(0x332cu,2u);
gp|=1u;
goto g_3328_332d;
}
g_3328_332d:{ /* BIT zpg */
GCHARGE(0x332du,3u);
uint8_t v=gzp[0x18u];gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_3328_332f;
}
g_3328_332f:{ /* ROL acc */
GCHARGE(0x332fu,2u);
uint8_t v=ga;uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1)|carry;
gn=gz=v;
ga=v;
goto g_3328_3330;
}
g_3328_3330:{ /* TAY imp */
GCHARGE(0x3330u,2u);
gy=ga;gn=gz=gy;
goto g_3328_3331;
}
g_3328_3331:{ /* LDA iny */
GCHARGE(0x3331u,5u);
uint8_t pointer=0x8au;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3331u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3328_3333;
}
g_3328_3333:{ /* STA zpx */
GCHARGE(0x3333u,4u);
gzp[(uint8_t)(0x00u+gx)]=ga;
goto g_3328_3335;
}
g_3328_3335:{ /* INY imp */
GCHARGE(0x3335u,2u);
gy++;gn=gz=gy;
goto g_3328_3336;
}
g_3328_3336:{ /* INY imp */
GCHARGE(0x3336u,2u);
gy++;gn=gz=gy;
goto g_3328_3337;
}
g_3328_3337:{ /* INX imp */
GCHARGE(0x3337u,2u);
gx++;gn=gz=gx;
goto g_3328_3338;
}
g_3328_3338:{ /* LDA iny */
GCHARGE(0x3338u,5u);
uint8_t pointer=0x8au;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3338u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3328_333a;
}
g_3328_333a:{ /* STA zpx */
GCHARGE(0x333au,4u);
gzp[(uint8_t)(0x00u+gx)]=ga;
goto g_3328_333c;
}
g_3328_333c:{ /* RTS imp */
GCHARGE(0x333cu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_332a(void){uint16_t gc=0;goto g_332a_332a;
g_332a_332a:{ /* ASL acc */
GCHARGE(0x332au,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_332a_332b;
}
g_332a_332b:{ /* BIT abs */
GCHARGE(0x332bu,4u);
uint16_t base=0x2438u;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_332a_332e;
}
g_332a_332e:{ /* CLC imp */
GCHARGE(0x332eu,2u);
gp&=0xfeu;
goto g_332a_332f;
}
g_332a_332f:{ /* ROL acc */
GCHARGE(0x332fu,2u);
uint8_t v=ga;uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1)|carry;
gn=gz=v;
ga=v;
goto g_332a_3330;
}
g_332a_3330:{ /* TAY imp */
GCHARGE(0x3330u,2u);
gy=ga;gn=gz=gy;
goto g_332a_3331;
}
g_332a_3331:{ /* LDA iny */
GCHARGE(0x3331u,5u);
uint8_t pointer=0x8au;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3331u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_332a_3333;
}
g_332a_3333:{ /* STA zpx */
GCHARGE(0x3333u,4u);
gzp[(uint8_t)(0x00u+gx)]=ga;
goto g_332a_3335;
}
g_332a_3335:{ /* INY imp */
GCHARGE(0x3335u,2u);
gy++;gn=gz=gy;
goto g_332a_3336;
}
g_332a_3336:{ /* INY imp */
GCHARGE(0x3336u,2u);
gy++;gn=gz=gy;
goto g_332a_3337;
}
g_332a_3337:{ /* INX imp */
GCHARGE(0x3337u,2u);
gx++;gn=gz=gx;
goto g_332a_3338;
}
g_332a_3338:{ /* LDA iny */
GCHARGE(0x3338u,5u);
uint8_t pointer=0x8au;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3338u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_332a_333a;
}
g_332a_333a:{ /* STA zpx */
GCHARGE(0x333au,4u);
gzp[(uint8_t)(0x00u+gx)]=ga;
goto g_332a_333c;
}
g_332a_333c:{ /* RTS imp */
GCHARGE(0x333cu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3969(void){uint16_t gc=0;goto g_3969_3969;
g_3969_3969:{ /* STX zpg */
GCHARGE(0x3969u,3u);
gzp[0x97]=gx;
goto g_3969_396b;
}
g_3969_396b:{ /* STX abs */
GCHARGE(0x396bu,4u);
uint16_t base=0x03c0u;
gio=gx;
goto g_3969_396e;
}
g_3969_396e:{ /* STA zpg */
GCHARGE(0x396eu,3u);
gzp[0x93]=ga;
goto g_3969_3970;
}
g_3969_3970:{ /* STY zpg */
GCHARGE(0x3970u,3u);
gzp[0x94]=gy;
goto g_3969_3972;
}
g_3969_3972:{ /* TXA imp */
GCHARGE(0x3972u,2u);
ga=gx;gn=gz=ga;
goto g_3969_3973;
}
g_3969_3973:{ /* ASL acc */
GCHARGE(0x3973u,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_3969_3974;
}
g_3969_3974:{ /* ASL acc */
GCHARGE(0x3974u,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_3969_3975;
}
g_3969_3975:{ /* CLC imp */
GCHARGE(0x3975u,2u);
gp&=0xfeu;
goto g_3969_3976;
}
g_3969_3976:{ /* ADC imm */
GCHARGE(0x3976u,2u);
gadc(0xb5u,0);
goto g_3969_3978;
}
g_3969_3978:{ /* STA zpg */
GCHARGE(0x3978u,3u);
gzp[0x95]=ga;
goto g_3969_397a;
}
g_3969_397a:{ /* LDA imm */
GCHARGE(0x397au,2u);
ga=0x3au;gn=gz=ga;
goto g_3969_397c;
}
g_3969_397c:{ /* ADC imm */
GCHARGE(0x397cu,2u);
gadc(0x00u,0);
goto g_3969_397e;
}
g_3969_397e:{ /* STA zpg */
GCHARGE(0x397eu,3u);
gzp[0x96]=ga;
goto g_3969_3980;
}
g_3969_3980:{ /* LDX imm */
GCHARGE(0x3980u,2u);
gx=0x00u;gn=gz=gx;
goto g_3969_3982;
}
g_3969_3982:{ /* LDY imm */
GCHARGE(0x3982u,2u);
gy=0x0au;gn=gz=gy;
goto g_3969_3984;
}
g_3969_3984:{ /* LDA iny */
GCHARGE(0x3984u,5u);
uint8_t pointer=0x93u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3984u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3969_3986;
}
g_3969_3986:{ /* STA inx */
GCHARGE(0x3986u,6u);
uint8_t pointer=(uint8_t)(0x95u+gx);uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
gw(base,ga);
goto g_3969_3988;
}
g_3969_3988:{ /* CLC imp */
GCHARGE(0x3988u,2u);
gp&=0xfeu;
goto g_3969_3989;
}
g_3969_3989:{ /* LDA imm */
GCHARGE(0x3989u,2u);
ga=0x02u;gn=gz=ga;
goto g_3969_398b;
}
g_3969_398b:{ /* ADC zpg */
GCHARGE(0x398bu,3u);
gadc(gzp[0x95u],0);
goto g_3969_398d;
}
g_3969_398d:{ /* STA zpg */
GCHARGE(0x398du,3u);
gzp[0x95]=ga;
goto g_3969_398f;
}
g_3969_398f:{ /* BCC rel */
GCHARGE(0x398fu,2u);if(!(gp&1u)){GCHARGE(0x398fu,1u);goto g_3969_3993;}
goto g_3969_3991;
}
g_3969_3991:{ /* INC zpg */
GCHARGE(0x3991u,5u);
uint8_t v=(uint8_t)(gzp[0x96u]+1u);gn=gz=v;
gzp[0x96]=v;
goto g_3969_3993;
}
g_3969_3993:{ /* LDA iny */
GCHARGE(0x3993u,5u);
uint8_t pointer=0x93u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3993u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_3969_3995;
}
g_3969_3995:{ /* INY imp */
GCHARGE(0x3995u,2u);
gy++;gn=gz=gy;
goto g_3969_3996;
}
g_3969_3996:{ /* CLC imp */
GCHARGE(0x3996u,2u);
gp&=0xfeu;
goto g_3969_3997;
}
g_3969_3997:{ /* ADC iny */
GCHARGE(0x3997u,5u);
uint8_t pointer=0x93u;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x3997u,((base&255u)+gy>255u));
gadc(gr(address),0);
goto g_3969_3999;
}
g_3969_3999:{ /* SEC imp */
GCHARGE(0x3999u,2u);
gp|=1u;
goto g_3969_399a;
}
g_3969_399a:{ /* SBC imm */
GCHARGE(0x399au,2u);
gadc(0x01u,1);
goto g_3969_399c;
}
g_3969_399c:{ /* STA inx */
GCHARGE(0x399cu,6u);
uint8_t pointer=(uint8_t)(0x95u+gx);uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
gw(base,ga);
goto g_3969_399e;
}
g_3969_399e:{ /* INY imp */
GCHARGE(0x399eu,2u);
gy++;gn=gz=gy;
goto g_3969_399f;
}
g_3969_399f:{ /* LDA zpg */
GCHARGE(0x399fu,3u);
ga=gzp[0x95u];gn=gz=ga;
goto g_3969_39a1;
}
g_3969_39a1:{ /* BNE rel */
GCHARGE(0x39a1u,2u);if(gz){GCHARGE(0x39a1u,1u);goto g_3969_39a5;}
goto g_3969_39a3;
}
g_3969_39a3:{ /* DEC zpg */
GCHARGE(0x39a3u,5u);
uint8_t v=(uint8_t)(gzp[0x96u]-1u);gn=gz=v;
gzp[0x96]=v;
goto g_3969_39a5;
}
g_3969_39a5:{ /* DEC zpg */
GCHARGE(0x39a5u,5u);
uint8_t v=(uint8_t)(gzp[0x95u]-1u);gn=gz=v;
gzp[0x95]=v;
goto g_3969_39a7;
}
g_3969_39a7:{ /* CPY imm */
GCHARGE(0x39a7u,2u);
uint8_t v=0x0eu;gn=gz=(uint8_t)(gy-v);gp=(gp&0xfeu)|(gy>=v);
goto g_3969_39a9;
}
g_3969_39a9:{ /* BCC rel */
GCHARGE(0x39a9u,2u);if(!(gp&1u)){GCHARGE(0x39a9u,1u);goto g_3969_3984;}
goto g_3969_39ab;
}
g_3969_39ab:{ /* SEC imp */
GCHARGE(0x39abu,2u);
gp|=1u;
goto g_3969_39ac;
}
g_3969_39ac:{ /* LDA zpg */
GCHARGE(0x39acu,3u);
ga=gzp[0x93u];gn=gz=ga;
goto g_3969_39ae;
}
g_3969_39ae:{ /* SBC imm */
GCHARGE(0x39aeu,2u);
gadc(0x10u,1);
goto g_3969_39b0;
}
g_3969_39b0:{ /* STA zpg */
GCHARGE(0x39b0u,3u);
gzp[0x93]=ga;
goto g_3969_39b2;
}
g_3969_39b2:{ /* BCS rel */
GCHARGE(0x39b2u,2u);if(gp&1u){GCHARGE(0x39b2u,1u);goto g_3969_39b6;}
goto g_3969_39b4;
}
g_3969_39b4:{ /* DEC zpg */
GCHARGE(0x39b4u,5u);
uint8_t v=(uint8_t)(gzp[0x94u]-1u);gn=gz=v;
gzp[0x94]=v;
goto g_3969_39b6;
}
g_3969_39b6:{ /* SEC imp */
GCHARGE(0x39b6u,2u);
gp|=1u;
goto g_3969_39b7;
}
g_3969_39b7:{ /* LDA zpg */
GCHARGE(0x39b7u,3u);
ga=gzp[0x95u];gn=gz=ga;
goto g_3969_39b9;
}
g_3969_39b9:{ /* SBC imm */
GCHARGE(0x39b9u,2u);
gadc(0x06u,1);
goto g_3969_39bb;
}
g_3969_39bb:{ /* STA zpg */
GCHARGE(0x39bbu,3u);
gzp[0x95]=ga;
goto g_3969_39bd;
}
g_3969_39bd:{ /* BCS rel */
GCHARGE(0x39bdu,2u);if(gp&1u){GCHARGE(0x39bdu,1u);goto g_3969_39c1;}
goto g_3969_39bf;
}
g_3969_39bf:{ /* DEC zpg */
GCHARGE(0x39bfu,5u);
uint8_t v=(uint8_t)(gzp[0x96u]-1u);gn=gz=v;
gzp[0x96]=v;
goto g_3969_39c1;
}
g_3969_39c1:{ /* DEC zpg */
GCHARGE(0x39c1u,5u);
uint8_t v=(uint8_t)(gzp[0x97u]-1u);gn=gz=v;
gzp[0x97]=v;
goto g_3969_39c3;
}
g_3969_39c3:{ /* BPL rel */
GCHARGE(0x39c3u,2u);if(!(gn&128u)){GCHARGE(0x39c3u,1u);goto g_3969_3982;}
goto g_3969_39c5;
}
g_3969_39c5:{ /* LDX abs */
GCHARGE(0x39c5u,4u);
uint16_t base=0x03c0u;
gx=gio;gn=gz=gx;
goto g_3969_39c8;
}
g_3969_39c8:{ /* RTS imp */
GCHARGE(0x39c8u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_3783(void){uint16_t gc=0;goto g_3783_3783;
g_3783_3783:{ /* CPX imm */
GCHARGE(0x3783u,2u);
uint8_t v=0x00u;gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_3783_3785;
}
g_3783_3785:{ /* CLC imp */
GCHARGE(0x3785u,2u);
gp&=0xfeu;
goto g_3783_3786;
}
g_3783_3786:{ /* BPL rel */
GCHARGE(0x3786u,2u);if(!(gn&128u)){GCHARGE(0x3786u,1u);goto g_3783_3795;}
goto g_3783_3788;
}
g_3783_3788:{ /* EOR imm */
GCHARGE(0x3788u,2u);
ga^=0xffu;gn=gz=ga;
goto g_3783_378a;
}
g_3783_378a:{ /* TAY imp */
GCHARGE(0x378au,2u);
gy=ga;gn=gz=gy;
goto g_3783_378b;
}
g_3783_378b:{ /* TXA imp */
GCHARGE(0x378bu,2u);
ga=gx;gn=gz=ga;
goto g_3783_378c;
}
g_3783_378c:{ /* EOR imm */
GCHARGE(0x378cu,2u);
ga^=0xffu;gn=gz=ga;
goto g_3783_378e;
}
g_3783_378e:{ /* TAX imp */
GCHARGE(0x378eu,2u);
gx=ga;gn=gz=gx;
goto g_3783_378f;
}
g_3783_378f:{ /* INY imp */
GCHARGE(0x378fu,2u);
gy++;gn=gz=gy;
goto g_3783_3790;
}
g_3783_3790:{ /* BNE rel */
GCHARGE(0x3790u,2u);if(gz){GCHARGE(0x3790u,1u);goto g_3783_3793;}
goto g_3783_3792;
}
g_3783_3792:{ /* INX imp */
GCHARGE(0x3792u,2u);
gx++;gn=gz=gx;
goto g_3783_3793;
}
g_3783_3793:{ /* TYA imp */
GCHARGE(0x3793u,2u);
ga=gy;gn=gz=ga;
goto g_3783_3794;
}
g_3783_3794:{ /* SEC imp */
GCHARGE(0x3794u,2u);
gp|=1u;
goto g_3783_3795;
}
g_3783_3795:{ /* PHP imp */
GCHARGE(0x3795u,3u);
gp=(gp&0x7fu)|(gn&128u);gp=gz?(gp&0xfdu):(gp|2u);gpush(gp|0x30u);
goto g_3783_3796;
}
g_3783_3796:{ /* JSR abs */
GCHARGE(0x3796u,6u);
gpush(0x37u);gpush(0x98u);gc+=gf_33c7();
goto g_3783_3799;
}
g_3783_3799:{ /* PLP imp */
GCHARGE(0x3799u,4u);
gn=gp=gpop()&0xcfu;gz=!(gp&2u);
goto g_3783_379a;
}
g_3783_379a:{ /* BCC rel */
GCHARGE(0x379au,2u);if(!(gp&1u)){GCHARGE(0x379au,1u);goto g_3783_37ab;}
goto g_3783_379c;
}
g_3783_379c:{ /* EOR imm */
GCHARGE(0x379cu,2u);
ga^=0xffu;gn=gz=ga;
goto g_3783_379e;
}
g_3783_379e:{ /* TAY imp */
GCHARGE(0x379eu,2u);
gy=ga;gn=gz=gy;
goto g_3783_379f;
}
g_3783_379f:{ /* TXA imp */
GCHARGE(0x379fu,2u);
ga=gx;gn=gz=ga;
goto g_3783_37a0;
}
g_3783_37a0:{ /* EOR imm */
GCHARGE(0x37a0u,2u);
ga^=0x07u;gn=gz=ga;
goto g_3783_37a2;
}
g_3783_37a2:{ /* CMP imm */
GCHARGE(0x37a2u,2u);
uint8_t v=0x07u;gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_3783_37a4;
}
g_3783_37a4:{ /* BCC rel */
GCHARGE(0x37a4u,2u);if(!(gp&1u)){GCHARGE(0x37a4u,1u);goto g_3783_37a9;}
goto g_3783_37a6;
}
g_3783_37a6:{ /* LDA imm */
GCHARGE(0x37a6u,2u);
ga=0x00u;gn=gz=ga;
goto g_3783_37a8;
}
g_3783_37a8:{ /* INY imp */
GCHARGE(0x37a8u,2u);
gy++;gn=gz=gy;
goto g_3783_37a9;
}
g_3783_37a9:{ /* TAX imp */
GCHARGE(0x37a9u,2u);
gx=ga;gn=gz=gx;
goto g_3783_37aa;
}
g_3783_37aa:{ /* TYA imp */
GCHARGE(0x37aau,2u);
ga=gy;gn=gz=ga;
goto g_3783_37ab;
}
g_3783_37ab:{ /* RTS imp */
GCHARGE(0x37abu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_33c7(void){uint16_t gc=0;goto g_33c7_33c7;
g_33c7_33c7:{ /* CPX imm */
GCHARGE(0x33c7u,2u);
uint8_t v=0x00u;gn=gz=(uint8_t)(gx-v);gp=(gp&0xfeu)|(gx>=v);
goto g_33c7_33c9;
}
g_33c7_33c9:{ /* BEQ rel */
GCHARGE(0x33c9u,2u);if(!gz){GCHARGE(0x33c9u,1u);goto g_33c7_33d0;}
goto g_33c7_33cb;
}
g_33c7_33cb:{ /* SEC imp */
GCHARGE(0x33cbu,2u);
gp|=1u;
goto g_33c7_33cc;
}
g_33c7_33cc:{ /* SBC imm */
GCHARGE(0x33ccu,2u);
gadc(0xe0u,1);
goto g_33c7_33ce;
}
g_33c7_33ce:{ /* LDX imm */
GCHARGE(0x33ceu,2u);
gx=0x20u;gn=gz=gx;
goto g_33c7_33d0;
}
g_33c7_33d0:{ /* STX abs */
GCHARGE(0x33d0u,4u);
uint16_t base=0x33f1u;
gm[26]=gx;
goto g_33c7_33d3;
}
g_33c7_33d3:{ /* LDX imm */
GCHARGE(0x33d3u,2u);
gx=0x00u;gn=gz=gx;
goto g_33c7_33d5;
}
g_33c7_33d5:{ /* STX abs */
GCHARGE(0x33d5u,4u);
uint16_t base=0x33f2u;
gm[27]=gx;
goto g_33c7_33d8;
}
g_33c7_33d8:{ /* LDX imm */
GCHARGE(0x33d8u,2u);
gx=0x05u;gn=gz=gx;
goto g_33c7_33da;
}
g_33c7_33da:{ /* CMP abx */
GCHARGE(0x33dau,4u);
uint16_t base=0x33f3u;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x33dau,((base&255u)+gx>255u));
uint8_t v=gr(address);gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_33c7_33dd;
}
g_33c7_33dd:{ /* BCC rel */
GCHARGE(0x33ddu,2u);if(!(gp&1u)){GCHARGE(0x33ddu,1u);goto g_33c7_33e2;}
goto g_33c7_33df;
}
g_33c7_33df:{ /* SBC abx */
GCHARGE(0x33dfu,4u);
uint16_t base=0x33f3u;
uint16_t address=(uint16_t)(base+gx);
GCHARGE(0x33dfu,((base&255u)+gx>255u));
gadc(gr(address),1);
goto g_33c7_33e2;
}
g_33c7_33e2:{ /* ROL abs */
GCHARGE(0x33e2u,6u);
uint16_t base=0x33f2u;
uint8_t v=gm[27];uint8_t carry=gp&1u;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1)|carry;
gn=gz=v;
gm[27]=v;
goto g_33c7_33e5;
}
g_33c7_33e5:{ /* DEX imp */
GCHARGE(0x33e5u,2u);
gx--;gn=gz=gx;
goto g_33c7_33e6;
}
g_33c7_33e6:{ /* BPL rel */
GCHARGE(0x33e6u,2u);if(!(gn&128u)){GCHARGE(0x33e6u,1u);goto g_33c7_33da;}
goto g_33c7_33e8;
}
g_33c7_33e8:{ /* TAX imp */
GCHARGE(0x33e8u,2u);
gx=ga;gn=gz=gx;
goto g_33c7_33e9;
}
g_33c7_33e9:{ /* CLC imp */
GCHARGE(0x33e9u,2u);
gp&=0xfeu;
goto g_33c7_33ea;
}
g_33c7_33ea:{ /* LDA abs */
GCHARGE(0x33eau,4u);
uint16_t base=0x33f1u;
ga=gm[26];gn=gz=ga;
goto g_33c7_33ed;
}
g_33c7_33ed:{ /* ADC abs */
GCHARGE(0x33edu,4u);
uint16_t base=0x33f2u;
gadc(gm[27],0);
goto g_33c7_33f0;
}
g_33c7_33f0:{ /* RTS imp */
GCHARGE(0x33f0u,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_349e(void){uint16_t gc=0;goto g_349e_349e;
g_349e_349e:{ /* ASL acc */
GCHARGE(0x349eu,2u);
uint8_t v=ga;
gp=(gp&0xfeu)|(v>>7);v=(uint8_t)(v<<1);
gn=gz=v;
ga=v;
goto g_349e_349f;
}
g_349e_349f:{ /* TAY imp */
GCHARGE(0x349fu,2u);
gy=ga;gn=gz=gy;
goto g_349e_34a0;
}
g_349e_34a0:{ /* INY imp */
GCHARGE(0x34a0u,2u);
gy++;gn=gz=gy;
goto g_349e_34a1;
}
g_349e_34a1:{ /* LDA abs */
GCHARGE(0x34a1u,4u);
uint16_t base=0x031eu;
ga=0u;gn=gz=ga;
goto g_349e_34a4;
}
g_349e_34a4:{ /* STA zpg */
GCHARGE(0x34a4u,3u);
gzp[0xfe]=ga;
goto g_349e_34a6;
}
g_349e_34a6:{ /* LDA abs */
GCHARGE(0x34a6u,4u);
uint16_t base=0x031fu;
ga=0xc0u;gn=gz=ga;
goto g_349e_34a9;
}
g_349e_34a9:{ /* JSR abs */
GCHARGE(0x34a9u,6u);
gpush(0x34u);gpush(0xabu);gc+=gf_34df();
goto g_349e_34ac;
}
g_349e_34ac:{ /* STA zpg */
GCHARGE(0x34acu,3u);
gzp[0xff]=ga;
goto g_349e_34ae;
}
g_349e_34ae:{ /* LDA iny */
GCHARGE(0x34aeu,5u);
uint8_t pointer=0xfeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x34aeu,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_349e_34b0;
}
g_349e_34b0:{ /* STA abs */
GCHARGE(0x34b0u,4u);
uint16_t base=0x34deu;
gm[28]=ga;
goto g_349e_34b3;
}
g_349e_34b3:{ /* AND imm */
GCHARGE(0x34b3u,2u);
ga&=0x3fu;gn=gz=ga;
goto g_349e_34b5;
}
g_349e_34b5:{ /* TAX imp */
GCHARGE(0x34b5u,2u);
gx=ga;gn=gz=gx;
goto g_349e_34b6;
}
g_349e_34b6:{ /* DEY imp */
GCHARGE(0x34b6u,2u);
gy--;gn=gz=gy;
goto g_349e_34b7;
}
g_349e_34b7:{ /* LDA iny */
GCHARGE(0x34b7u,5u);
uint8_t pointer=0xfeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x34b7u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_349e_34b9;
}
g_349e_34b9:{ /* CLC imp */
GCHARGE(0x34b9u,2u);
gp&=0xfeu;
goto g_349e_34ba;
}
g_349e_34ba:{ /* ADC zpg */
GCHARGE(0x34bau,3u);
gadc(gzp[0xfeu],0);
goto g_349e_34bc;
}
g_349e_34bc:{ /* STA zpg */
GCHARGE(0x34bcu,3u);
gzp[0xfe]=ga;
goto g_349e_34be;
}
g_349e_34be:{ /* TXA imp */
GCHARGE(0x34beu,2u);
ga=gx;gn=gz=ga;
goto g_349e_34bf;
}
g_349e_34bf:{ /* ADC zpg */
GCHARGE(0x34bfu,3u);
gadc(gzp[0xffu],0);
goto g_349e_34c1;
}
g_349e_34c1:{ /* STA zpg */
GCHARGE(0x34c1u,3u);
gzp[0xff]=ga;
goto g_349e_34c3;
}
g_349e_34c3:{ /* LDY imm */
GCHARGE(0x34c3u,2u);
gy=0x00u;gn=gz=gy;
goto g_349e_34c5;
}
g_349e_34c5:{ /* LDA iny */
GCHARGE(0x34c5u,5u);
uint8_t pointer=0xfeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x34c5u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_349e_34c7;
}
g_349e_34c7:{ /* TAX imp */
GCHARGE(0x34c7u,2u);
gx=ga;gn=gz=gx;
goto g_349e_34c8;
}
g_349e_34c8:{ /* INY imp */
GCHARGE(0x34c8u,2u);
gy++;gn=gz=gy;
goto g_349e_34c9;
}
g_349e_34c9:{ /* LDA iny */
GCHARGE(0x34c9u,5u);
uint8_t pointer=0xfeu;uint16_t base=(uint16_t)gzp[pointer]|((uint16_t)gzp[(uint8_t)(pointer+1u)]<<8);
uint16_t address=(uint16_t)(base+gy);
GCHARGE(0x34c9u,((base&255u)+gy>255u));
ga=gr(address);gn=gz=ga;
goto g_349e_34cb;
}
g_349e_34cb:{ /* TAY imp */
GCHARGE(0x34cbu,2u);
gy=ga;gn=gz=gy;
goto g_349e_34cc;
}
g_349e_34cc:{ /* LDA zpg */
GCHARGE(0x34ccu,3u);
ga=gzp[0xfeu];gn=gz=ga;
goto g_349e_34ce;
}
g_349e_34ce:{ /* CLC imp */
GCHARGE(0x34ceu,2u);
gp&=0xfeu;
goto g_349e_34cf;
}
g_349e_34cf:{ /* ADC imm */
GCHARGE(0x34cfu,2u);
gadc(0x02u,0);
goto g_349e_34d1;
}
g_349e_34d1:{ /* STA zpg */
GCHARGE(0x34d1u,3u);
gzp[0xfe]=ga;
goto g_349e_34d3;
}
g_349e_34d3:{ /* LDA zpg */
GCHARGE(0x34d3u,3u);
ga=gzp[0xffu];gn=gz=ga;
goto g_349e_34d5;
}
g_349e_34d5:{ /* ADC imm */
GCHARGE(0x34d5u,2u);
gadc(0x00u,0);
goto g_349e_34d7;
}
g_349e_34d7:{ /* STA zpg */
GCHARGE(0x34d7u,3u);
gzp[0xff]=ga;
goto g_349e_34d9;
}
g_349e_34d9:{ /* TXA imp */
GCHARGE(0x34d9u,2u);
ga=gx;gn=gz=ga;
goto g_349e_34da;
}
g_349e_34da:{ /* BIT abs */
GCHARGE(0x34dau,4u);
uint16_t base=0x34deu;
uint8_t v=gm[28];gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_349e_34dd;
}
g_349e_34dd:{ /* RTS imp */
GCHARGE(0x34ddu,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
static uint16_t gf_34df(void){uint16_t gc=0;goto g_34df_34df;
g_34df_34df:{ /* CMP imm */
GCHARGE(0x34dfu,2u);
uint8_t v=0xc0u;gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_34df_34e1;
}
g_34df_34e1:{ /* BCS rel */
GCHARGE(0x34e1u,2u);if(gp&1u){GCHARGE(0x34e1u,1u);goto g_34df_34e5;}
goto g_34df_34e3;
}
g_34df_34e3:{ /* BCC rel */
GCHARGE(0x34e3u,2u);if(!(gp&1u)){GCHARGE(0x34e3u,1u);goto g_34df_34fa;}
goto g_34df_34e5;
}
g_34df_34e5:{ /* CMP imm */
GCHARGE(0x34e5u,2u);
uint8_t v=0xd0u;gn=gz=(uint8_t)(ga-v);gp=(gp&0xfeu)|(ga>=v);
goto g_34df_34e7;
}
g_34df_34e7:{ /* BCS rel */
GCHARGE(0x34e7u,2u);if(gp&1u){GCHARGE(0x34e7u,1u);goto g_34df_34f4;}
goto g_34df_34e9;
}
g_34df_34e9:{ /* BIT abs */
GCHARGE(0x34e9u,4u);
uint16_t base=0xc08bu;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_34df_34ec;
}
g_34df_34ec:{ /* BIT abs */
GCHARGE(0x34ecu,4u);
uint16_t base=0xc08bu;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_34df_34ef;
}
g_34df_34ef:{ /* CLC imp */
GCHARGE(0x34efu,2u);
gp&=0xfeu;
goto g_34df_34f0;
}
g_34df_34f0:{ /* ADC imm */
GCHARGE(0x34f0u,2u);
gadc(0x10u,0);
goto g_34df_34f2;
}
g_34df_34f2:{ /* BCC rel */
GCHARGE(0x34f2u,2u);if(!(gp&1u)){GCHARGE(0x34f2u,1u);goto g_34df_34fa;}
goto g_34df_34f4;
}
g_34df_34f4:{ /* BIT abs */
GCHARGE(0x34f4u,4u);
uint16_t base=0xc083u;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_34df_34f7;
}
g_34df_34f7:{ /* BIT abs */
GCHARGE(0x34f7u,4u);
uint16_t base=0xc083u;
uint8_t v=gr(base);gn=v;gz=ga&v;gp=(gp&0xbfu)|(v&64u);
goto g_34df_34fa;
}
g_34df_34fa:{ /* RTS imp */
GCHARGE(0x34fau,6u);
if(gsp!=255u){(void)gpop();(void)gpop();}return gc;
}
}
void OregonRaftGraphicsClockScratchReset(void){memset(gzp,0,sizeof(gzp));memset(gst,0,sizeof(gst));gzp[0xe6]=0x40;}
void OregonRaftGraphicsClockReset(void){
#ifdef OREGON_GRAPHICS_CLOCK_TEST
memset(graphics_work_hist,0,sizeof(graphics_work_hist));
#endif
memcpy_P(gm,gm_initial,sizeof(gm));memset(gzp,0,sizeof(gzp));gzp[0xe6]=0x40;gio=0;oregon_raft_graphics_clock_error=0;}
uint32_t OregonRaftGraphicsClockPut(uint8_t slot,int16_t x,int16_t y){
 gm[111]=slot;gm[112]=slot?3:1;gm[113]=(uint8_t)x;gm[114]=(uint16_t)x>>8;gm[115]=(uint8_t)y;gm[116]=(uint16_t)y>>8;
 gc=0;gsp=255;ga=0xc9;gy=0x3b;gx=gn=gz=gp=0;gc=gf_37fa();return gc;
}
static const uint16_t g_image_offset[6] PROGMEM={448,206,618,376,896,690};
uint32_t OregonRaftGraphicsClockImage(uint8_t image,int16_t x,int16_t y){
 if(image>=6u){oregon_raft_graphics_clock_error=5;return 0;}
 uint16_t offset=pgm_read_word(g_image_offset+image);uint16_t source=0xd000u+offset;int16_t column=x/7;int8_t phase=x%7;if(phase<0){phase+=7;column--;}
 gzp[0xfe]=source;gzp[0xff]=source>>8;gzp[0xec]=column;gzp[0xed]=phase;gzp[0xee]=y;
 ga=g_art_read(offset-2u);gy=g_art_read(offset-1u);gx=phase;gn=gz=gp=0;gc=0;gsp=255;gc=gf_36cc();return gc;
}
#if defined(OREGON_GRAPHICS_CLOCK_TEST) || defined(OREGON_GRAPHICS_CLOCK_STATE)
void OregonRaftGraphicsClockDpb(uint8_t out[48]){memcpy(out,gm+48,48);}
void OregonRaftGraphicsClockLoadDpb(const uint8_t in[48]){memcpy(gm+48,in,48);}
#endif
