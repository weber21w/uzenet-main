/* Host-only latency probes; the shipped ROM contains zero-cost PC markers. */
#define LATENCY_FRAMES 8192
static uint32_t capture_cycles[LATENCY_FRAMES],latch_cycles[LATENCY_FRAMES],queue_cycles[LATENCY_FRAMES];
static uint32_t wire_cycles[LATENCY_FRAMES],udp_cycles[LATENCY_FRAMES],confirm_cycles[LATENCY_FRAMES],apply_cycles[LATENCY_FRAMES];
static uint32_t last_latch,confirmed_until,field_latch[65536];
static uint32_t read32(cu_state_cpu_t*c,unsigned at){return word(c,at)|((uint32_t)word(c,at+2)<<16);}
static void latency_pc(cu_state_cpu_t*c,unsigned pc){
 uint32_t cycle=cu_avr_getcycle();
 if(pc==CONTROLLER_PC){last_latch=cycle;field_latch[word(c,VSYNC)]=cycle;}
 if(pc==NET_CAPTURE_PC){unsigned frame=read32(c,NET+NS_PRODUCED);if(frame>=2&&frame<LATENCY_FRAMES){capture_cycles[frame]=cycle;latch_cycles[frame]=field_latch[word(c,SAMPLE_FIELD)];}}
 if(pc==NET_QUEUED_PC){unsigned first=read32(c,NET+NS_REQUEST+5),count=c->sram[NET+NS_REQUEST+9];for(unsigned f=first;f<first+count&&f<LATENCY_FRAMES;f++)if(!queue_cycles[f])queue_cycles[f]=cycle;}
 if(pc==NET_CONFIRMED_PC){unsigned end=read32(c,NET+NS_REMOTE);while(confirmed_until<end&&confirmed_until<LATENCY_FRAMES)confirm_cycles[confirmed_until++]=cycle;}
 if(pc==NET_APPLIED_PC){unsigned f=read32(c,NET+NS_CONSUMED);if(f<LATENCY_FRAMES)apply_cycles[f]=cycle;}
}
void fixture_input_wire(const uint8_t*p,uint8_t n){
 if(n<9)return;unsigned first=ur_get32(p+4),count=p[8];
 for(unsigned f=first;f<first+count&&f<LATENCY_FRAMES;f++)if(!wire_cycles[f])wire_cycles[f]=cu_avr_getcycle();
}
void fixture_input_udp(const uint8_t*p){
 /* UV3: the first record's type is p[10]; its data, from p[12], starts with the newest frame[4], seats, width and count. */
 if((p[0]&UV3_FLAG_OOB) || (p[10]!=UV3_REC_INPUT && p[10]!=UV3_REC_INPUT_DIRECT))return;
 unsigned last=ur_get32(p+12),count=(p[17]>>6)+1;
 for(unsigned i=0;i<count;i++)if(last>=i && last-i<LATENCY_FRAMES && !udp_cycles[last-i])udp_cycles[last-i]=cu_avr_getcycle();
}
static int sort_unsigned(const void*a,const void*b){uint32_t x=*(const uint32_t*)a,y=*(const uint32_t*)b;return (x>y)-(x<y);}
static void latency_metric(const char*name,const uint32_t*from,const uint32_t*to){
 uint32_t values[LATENCY_FRAMES];unsigned n=0;
 for(unsigned f=12;f<LATENCY_FRAMES;f++)if(from[f]&&to[f]&&apply_cycles[f]&&to[f]>=from[f])values[n++]=to[f]-from[f];
 if(!n){fprintf(stderr,"No input latency samples: %s\n",name);exit(16);}
 qsort(values,n,sizeof(*values),sort_unsigned);
 printf("LATENCY %s n=%u median=%.3f p95=%.3f worst=%.3f ms\n",name,n,values[n/2]/28636.36,values[(n-1)*95/100]/28636.36,values[n-1]/28636.36);
}
static void report_latency(void){
 latency_metric("latch_to_capture",latch_cycles,capture_cycles);
 latency_metric("capture_to_uart_queued",capture_cycles,queue_cycles);
 latency_metric("capture_to_esp",capture_cycles,wire_cycles);
 latency_metric("capture_to_udp",capture_cycles,udp_cycles);
 latency_metric("capture_to_confirmed",capture_cycles,confirm_cycles);
 latency_metric("latch_to_apply",latch_cycles,apply_cycles);
}
