/* Private emulator fixture, never compiled into the game. Byte arrival is
 * timed in AVR clocks and continues during masked interrupts. Two hardware
 * RX slots; PA7 pause deliberately permits the full 13-byte ESP tail. */
static unsigned np_at,np_active,np_ack,np_w,np_r,np_tw,np_tr,np_count,np_tail,np_low,np_overrun,np_received;
static uint8 np_in[256],np_out[256],np_fifo[2];
static auint np_next,np_tx_ready;
static unsigned np_ready(void){
 return (cpu_state.iors[CU_IO_DDRA]&128U) && !(cpu_state.iors[CU_IO_PORTA]&128U);
}
static auint np_byte_cycles(void){
 return 10U*(cpu_state.iors[CU_IO_UBRR0L]+((auint)cpu_state.iors[CU_IO_UBRR0H]<<8)+1U)*
  ((cpu_state.iors[CU_IO_UCSR0A]&2U)?8U:16U);
}
static void np_pump(void){
 auint cycle=cpu_state.cycle,period=np_byte_cycles();unsigned ready=np_at||np_ready();
 if(np_low && !ready)np_tail=13;
 np_low=ready;
 if(!(cpu_state.iors[CU_IO_UCSR0B]&16U) || np_r==np_w || (!ready&&!np_tail)){
  np_next=cycle+period;return;
 }
 while((sint32)(cycle-np_next)>=0 && np_r!=np_w && (ready||np_tail)){
  uint8 b=np_in[np_r++&255U];np_r&=255U;np_received++;
  if(np_count<2)np_fifo[np_count++]=b;else {
   np_overrun++;
   fprintf(stderr,"UART overrun pc=%x cycle=%u next=%u period=%u\n",
    (unsigned)cpu_state.pc,(unsigned)cycle,(unsigned)np_next,(unsigned)period);
  }
  if(!ready)np_tail--;
  np_next+=period;
 }
 if(np_r==np_w || (!ready&&!np_tail))np_next=cycle+period;
}
static auint np_status(void){
 np_pump();
 return ((sint32)(cpu_state.cycle-np_tx_ready)>=0?32U:0U)|
        (np_count?128U:0U)|(np_overrun?8U:0U);
}
static auint np_read(void){
 np_pump();if(!np_count)return 255;
 auint b=np_fifo[0];np_fifo[0]=np_fifo[1];np_count--;return b;
}
static void np_write(auint b){
 np_pump();
 if(((np_tw+1U)&255U)==np_tr){np_overrun++;return;}
 np_out[np_tw++&255U]=b;np_tw&=255U;np_tx_ready=cpu_state.cycle+np_byte_cycles();
}
int cu_avr_net_probe(unsigned op,unsigned value){
 if(op==0){
  np_at=np_active=1;np_ack=np_w=np_r=np_tw=np_tr=np_count=np_tail=np_low=np_overrun=np_received=0;
  np_next=cpu_state.cycle+2480;np_tx_ready=cpu_state.cycle;return 0;
 }
 if(op==1){if(value)np_at=0;np_ack=value;return 0;}
 if(op==2){
  if(((np_w+1U)&255U)==np_r)return -1;
  /* A newly injected response starts now, not at the last UART status read
   * (which may predate the handshake by several video fields). */
  if(np_w==np_r)np_next=cpu_state.cycle+np_byte_cycles();
  np_in[np_w++&255U]=value;np_w&=255U;return 0;
 }
 if(op==3){if(np_tr==np_tw)return -1;int b=np_out[np_tr++&255U];np_tr&=255U;return b;}
 if(op==4)return np_overrun;
 if(op==5)return (np_w-np_r)&255U;
 if(op==6)return np_ready();
 if(op==7)return np_received;
 return -1;
}
