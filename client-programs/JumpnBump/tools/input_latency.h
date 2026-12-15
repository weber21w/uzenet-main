/* Native instrumentation only. Timestamp the unchanged production FIFO and
 * UART; do not add emulated work or substitute a host sender. */
typedef struct {unsigned start,raw,pad,qfirst,qdone,wfirst,wpad,wdone,qok,wok;} InputEvent;
typedef struct {unsigned start,count,escaped;unsigned char data[26];unsigned when[26];} InputParser;
static InputEvent input_events[4096];
static InputParser input_qparser,input_wparser;
static unsigned input_count,input_fields,input_pad,input_qhead,input_qinit;
static void input_frame(InputParser *p,unsigned b,unsigned cycle,unsigned wire){
    if(b==0x7e){
        if(p->count){
            if(p->escaped)fail("unfinished input TX escape");
            unsigned crc=0;for(unsigned k=0;k<p->count;k++)crc=crc8(crc,p->data[k]);
            if(crc)fail("input TX CRC or interleaving");
            if(p->data[0]==0x31){
                if(p->count!=15 || p->data[1]!=1 || p->data[2] || p->data[3]!=1)fail("unexpected client input envelope");
                if(p->data[10]&~7u)fail("invalid compact input bits");
                for(unsigned k=4;k<14;k++)if(k!=10 && p->data[k])fail("unexpected client input payload");
                if(input_count){
                    InputEvent *e=&input_events[input_count-1];
                    if((int32_t)(p->start-e->start)>=0 && p->data[10]==e->pad){
                        if(wire && !e->wok){e->wfirst=p->start;e->wpad=p->when[10]+4960;e->wdone=cycle+4960;e->wok=1;}
                        if(!wire && !e->qok){e->qfirst=p->start;e->qdone=cycle;e->qok=1;}
                    }
                }
            }
        }
        p->start=cycle;p->count=p->escaped=0;return;
    }
    if(b==0x7d && !p->escaped){p->escaped=1;return;}
    if(p->escaped){if(b!=0x5d && b!=0x5e)fail("invalid input TX escape");b^=32;p->escaped=0;}
    if(p->count>=26)fail("oversized input TX frame");
    p->data[p->count]=b;p->when[p->count++]=cycle;
}
static void input_queue_watch(unsigned cycle){
    unsigned head=read8(S_TX_HEAD);
    if(!input_qinit){input_qhead=head;input_qinit=1;return;}
    while(input_qhead!=head){input_frame(&input_qparser,read8(S_TX_BUF+input_qhead),cycle,0);input_qhead=(input_qhead+1)&63;}
}
static void input_wire(unsigned b,unsigned cycle){input_frame(&input_wparser,b,cycle,1);}
static void input_field(unsigned cycle){
    static const unsigned raw[]={128,0,64,0,1,0,192,16};
    static const unsigned compact[]={2,0,1,0,4,0,3,4};
    input_fields++;
    if(issued>WARMUP && measured+32<target && input_fields%16==1){
        if(input_count && (!input_events[input_count-1].qok || !input_events[input_count-1].wok))fail("input event not transmitted before next sample");
        if(input_count>=4096)fail("input event buffer full");
        InputEvent *e=&input_events[input_count];
        input_pad=raw[input_count%8];e->raw=input_pad;e->pad=compact[input_count%8];e->start=cycle;input_count++;
    }
    /* Input sample has completed: provide the same cache/argument to both
     * ROMs. Baseline ignores the argument and samples this cache later. */
    write16(S_JOYPAD,input_pad);cpu->iors[24]=input_pad;
}
static void input_report(const char *path){
    FILE *f=fopen(path,"w");if(!f)fail("input CSV open");
    fprintf(f,"event,raw,compact,start_cycle,first_queued_cycles,complete_queued_cycles,first_uart_cycles,pad_uart_complete_cycles,frame_uart_complete_cycles\n");
    unsigned qmax=0,wmax=0,pmax=0,fmax=0;uint64_t qsum=0,wsum=0,psum=0,fsum=0;
    if(!input_count)fail("no input latency events");
    for(unsigned k=0;k<input_count;k++){
        InputEvent *e=&input_events[k];if(!e->qok || !e->wok)fail("incomplete input latency event");
        unsigned q=e->qdone-e->start,w=e->wfirst-e->start,p=e->wpad-e->start,end=e->wdone-e->start;
        if(q>qmax)qmax=q;if(w>wmax)wmax=w;if(p>pmax)pmax=p;if(end>fmax)fmax=end;
        qsum+=q;wsum+=w;psum+=p;fsum+=end;
        fprintf(f,"%u,%u,%u,%u,%u,%u,%u,%u,%u\n",k+1,e->raw,e->pad,e->start,e->qfirst-e->start,q,w,p,end);
    }
    fclose(f);
    printf(",\"input_latency\":{\"events\":%u,\"maximum_complete_queue_cycles\":%u,\"mean_complete_queue_cycles\":%.3f,\"maximum_first_uart_cycles\":%u,\"mean_first_uart_cycles\":%.3f,\"maximum_pad_uart_complete_cycles\":%u,\"mean_pad_uart_complete_cycles\":%.3f,\"maximum_frame_uart_complete_cycles\":%u,\"mean_frame_uart_complete_cycles\":%.3f}",input_count,qmax,(double)qsum/input_count,wmax,(double)wsum/input_count,pmax,(double)psum/input_count,fmax,(double)fsum/input_count);
}
