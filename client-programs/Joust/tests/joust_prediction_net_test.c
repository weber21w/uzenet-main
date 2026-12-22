/* Actual UART application state machine; borrow the established wire fixture. */
#define main LegacyJoustNetworkTest
#include "joust_net_test.c"
#undef main
int main(void){
 for(u8 slot=0;slot<2;slot++){
  memset(ram,0,sizeof ram);physical=JOUST_UZEBOX_BTN_LEFT;start(slot);
  u8 samples[132]={0};samples[0]=physical;
  assert(JoustNet_Seat()==slot && JoustPreview_Count(net.preview)==1 && JoustPreview_Prefix(net.preview)==2);
  u16 queued=net.preview;u8 preview[2],state[JOUST7800_RAM_SIZE];memcpy(state,ram,sizeof state);
  u8 status=JoustNet_Status();
  for(u8 i=0;i<4;i++)assert(JoustNet_Preview(JOUST_UZEBOX_BTN_RIGHT,preview)==2);
  assert(!JoustNet_Preview(0,preview) && JoustNet_Status()==status);
  assert(net.preview==queued && !memcmp(state,ram,sizeof state));
  /* TX retries and compact status transactions must not append another sample. */
  tick+=16;pump();drain();assert(net.preview==queued);
  reply(0,0,0);drain();assert(joust_network_phase==JNET_STATUS_INPUT);
  const u8 waiting[]={UM_STATUS_WAIT_INPUT,0,0,0};reply(UM_OK,waiting,4);drain();
  assert(net.preview==queued && JoustNet_Status()==UM_STATUS_WAIT_INPUT && !JoustNet_Preview(0,preview));
  for(unsigned frame=0;frame<130;frame++){
   tn=0;
   u8 pads[2]={0,0},a,b;pads[slot]=frame<2?0:samples[frame-2];
   reply(UM_OK,pads,2);assert(JoustNet_Inputs(0,&a,&b));
   joust_buttons[0]=a;joust_buttons[1]=b;JoustNet_Complete();
   assert(JoustPreview_Prefix(net.preview)==(frame==0?1:0));
   assert(JoustPreview_Count(net.preview)==(frame==0?1:2));
   assert(JoustNet_Preview(JOUST_UZEBOX_BTN_A,preview));
   assert(JoustNet_Status()==UM_STATUS_RUNNING);
   physical=(frame&1)?JOUST_UZEBOX_BTN_A:JOUST_UZEBOX_BTN_RIGHT;samples[frame+1]=physical;
   if(!((frame+1)&63)){
    queued=net.preview;
    for(unsigned i=0;i<JOUST7800_RAM_SIZE/16+2 && joust_network_phase!=JNET_CHECK;i++)pump();
    assert(joust_network_phase==JNET_CHECK && net.preview==queued);drain();reply(UM_OK,0,0);
    assert(JoustPreview_Count(net.preview)==3 && (net.preview&255)==(queued&255));
   }
   pump();drain();assert(joust_network_phase==JNET_WAIT && JoustPreview_Count(net.preview)<=3);
  }
  /* A timeline reset discards the old FIFO and re-arms two neutral grants. */
  net.preview=0xffff;net.status=0x86;joust_network_phase=JNET_JOIN_COMMIT;
  net.serial.pending=1;net.serial.length=0;reply(UM_OK,0,0);drain();
  assert(joust_network_phase==JNET_WAIT && JoustPreview_Prefix(net.preview)==2 && JoustPreview_Count(net.preview)==1);
  /* A mismatch suppresses only the preview, never the authoritative grant. */
  net.preview=JoustPreview_Append(0,JOUST_UZEBOX_BTN_LEFT);
  u8 pads[2]={0,0},a,b;reply(UM_OK,pads,2);assert(JoustNet_Inputs(0,&a,&b));
  joust_buttons[0]=a;joust_buttons[1]=b;JoustNet_Complete();
  assert(JoustPreview_Prefix(net.preview)==3 && !JoustNet_Preview(0,preview));
  assert(joust_network_phase==JNET_NEXT);
  /* This wire-only fixture has no asynchronous ESP cancel responder. The
   * paired emulator suite covers the real cancellation fence and teardown. */
  net.serial.phase=UM_IDLE;JoustNet_Stop();
 }
 puts("Prediction UART: 260 delayed grants, both seats, retry/status/hash isolation, age saturation, join reset and mismatch fallback passed");
}
