/* Independent per-pixel oracle for the actual AVR assembly compositors.
 * Entry arguments are captured from the AVR ABI; compare before each RET.
 * This runs only in the native emulator fixture, never in the shipped ROM. */
static uint8_t oracle_expected[BUFFER_SIZE],oracle_entry[32768];
static unsigned oracle_return,oracle_active,oracle_calls,oracle_errors,oracle_ready;
static unsigned regword(cu_state_cpu_t*c,unsigned r){return c->iors[r]|((unsigned)c->iors[r+1]<<8);}
static void oracle_pixel(unsigned address,unsigned bit,unsigned colour){
 if(address<BUFFER || address>=BUFFER+BUFFER_SIZE/2){oracle_errors++;return;}
 unsigned at=address-BUFFER;uint8_t mask=128u>>bit;
 for(unsigned plane=0;plane<2;plane++){
  uint8_t*dest=oracle_expected+at+plane*BUFFER_SIZE/2;
  if(colour&(1u<<plane))*dest|=mask;else *dest&=~mask;
 }
}
static void graphics_oracle(cu_state_cpu_t*c,unsigned pc){
 if(!oracle_ready){
  for(unsigned i=0;i<sizeof(profile_functions)/sizeof(*profile_functions);i++){
   const char*n=profile_functions[i].name;unsigned kind=0;
   if(!strncmp(n,"ColourBlitRows",14))kind=1+(n[14]-'0');
   if(!strncmp(n,"ColourBlitColumn",16))kind=1+(n[16]-'0');
   if(!strncmp(n,"ColourClipRows",14))kind=5+(n[14]-'0');
   if(!strncmp(n,"ColourFillRows",14))kind=9+(n[14]-'0');
   if(!strcmp(n,"ColourBlitSpriteRows"))kind=13;
   if(!strcmp(n,"ColourClearPlanes"))kind=14;
   if(kind)oracle_entry[profile_functions[i].at]=kind;
  }
  oracle_ready=1;
 }
 if(oracle_active && pc==oracle_return){
  if(memcmp(oracle_expected,c->sram+BUFFER,BUFFER_SIZE)){
   if(!oracle_errors)fprintf(stderr,"Colour assembly oracle mismatch at pc=%04x\n",pc*2);
   oracle_errors++;
  }
  oracle_active=0;oracle_calls++;
 }
 unsigned kind=oracle_entry[pc];if(!kind)return;
 if(oracle_active){oracle_errors++;return;}
 memcpy(oracle_expected,c->sram+BUFFER,BUFFER_SIZE);
 for(unsigned i=0;i<sizeof(profile_functions)/sizeof(*profile_functions);i++)if(profile_functions[i].at==pc)oracle_return=pc+profile_functions[i].size-1;
 oracle_active=1;
 if(kind==14){
  memset(oracle_expected,c->iors[24],BUFFER_SIZE/2);
  memset(oracle_expected+BUFFER_SIZE/2,c->iors[22],BUFFER_SIZE/2);return;
 }
 if(kind>=9 && kind<=12){
  unsigned dest=regword(c,24),rows=c->iors[22],cols=c->iors[20];
  for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<cols;x++){
   unsigned mask=255;if(!x)mask&=c->iors[18];if(x==cols-1)mask&=c->iors[16];
   for(unsigned bit=0;bit<8;bit++)if(mask&(128u>>bit))oracle_pixel(dest+y*17+x,bit,kind-9);
  }
  return;
 }
 unsigned source=regword(c,24),dest=regword(c,22),rows=c->iors[20],cols=c->iors[18];
 unsigned shift=0,mult=c->iors[16],skip=0,limit=cols+c->iors[12];
 if(mult){shift=8;while(mult>1){mult>>=1;shift--;}}
 if(kind>=5 && kind<=8){skip=c->iors[10];limit=c->iors[8];}
 for(unsigned y=0;y<rows;y++)for(unsigned x=0;x<cols;x++){
  unsigned mask=c->crom[source++],low=0,high=0;
  if(kind==13){unsigned kit=c->iors[10];low=kit==1?c->crom[source]:0;high=c->crom[source+1+kit];source+=4;}
  if(x==cols-1)mask&=c->iors[14];
  for(unsigned bit=0;bit<8;bit++)if(mask&(128u>>bit)){
   unsigned out=x+(bit+shift)/8;if(out<skip||out>=limit)continue;
   unsigned colour=kind==13?!!(low&(128u>>bit))+2*!!(high&(128u>>bit)):(kind-1)%4;
   oracle_pixel(dest+y*17+out-skip,(bit+shift)%8,colour);
  }
 }
}
