/* Isolated bench workload; one optional UART request per completed game frame.
 * Two128-byte messages per600 frames each way. Leave the first unread until
 * frame180; the second must backpressure a third BEGIN. No SRAM payload copy.
 */
static struct {uint8_t phase,tx,rx,received,busy,cycle;} game_messages;
static uint8_t message_byte(uint8_t source,uint8_t sequence,uint8_t offset){
 switch(offset&15){case 0:return 0x7e;case 1:return 0x7d;case 2:return 0;case 3:return 255;}
 return offset*29u+source*37u+sequence*17u;
}
static uint8_t game_message_step(UnMinimal *s){
 uint16_t at=(rig_game.frames-1)%600+1;
 uint8_t base=game_messages.cycle*2,remote=rig_game.local^3,n,status;
 if(at>=180 && !(at&1) && game_messages.received<2
#ifdef RIG_BENCH_MESSAGE_PACING
    && (game_messages.rx || (game_reply[2]&UM_OOB))
#endif
 ){
  n=game_request(s,game_messages.rx?UM_CHAT_NEXT:UM_CHAT_READ,0,0);
  if(n<3)return 0;
  status=game_reply[2]&~UM_OOB;
  if(game_messages.rx==128){
   if(n!=3 || status!=UM_OK)return 0;
   game_messages.rx=0;game_messages.received++;
  }else if(n==3 && !status && !game_messages.rx){}
  else{
   uint8_t count=128-game_messages.rx;if(count>14)count=14;
   if(n!=8+count || status!=UM_OK || game_reply[3]!=remote || game_reply[4]!=rig_game.local ||
      game_reply[5]!=0x40+base+game_messages.received || game_reply[6]!=128 || game_reply[7]!=game_messages.rx)return 0;
   for(uint8_t i=0;i<count;i++)
    if(game_reply[8+i]!=message_byte(remote,base+game_messages.received,game_messages.rx+i))return 0;
   game_messages.rx+=count;
  }
 }else if(at>=60 && game_messages.phase<7){
  uint8_t seq=base+(game_messages.phase>=3),args[18];
  if(game_messages.phase==0 || game_messages.phase==3 || game_messages.phase==5){
   args[0]=remote;args[1]=0x40+seq;args[2]=128;
   n=game_request(s,UM_CHAT_BEGIN,args,3);
   if(n!=3 || (game_reply[2]&~UM_OOB)!=(game_messages.phase==5?0:UM_OK))return 0;
   if(game_messages.phase==5)game_messages.busy=1;
   game_messages.phase++;game_messages.tx=0;
  }else if(game_messages.phase==1 || game_messages.phase==4){
   uint8_t count=128-game_messages.tx;if(count>18)count=18;
   for(uint8_t i=0;i<count;i++)args[i]=message_byte(rig_game.local,seq,game_messages.tx+i);
   n=game_request(s,UM_CHAT_WRITE,args,count);
   if(n!=3 || (game_reply[2]&~UM_OOB)!=UM_OK)return 0;
   game_messages.tx+=count;if(game_messages.tx==128)game_messages.phase++;
  }else
#ifdef RIG_BENCH_MESSAGE_PACING
   if(!(at&15))
#endif
  {
   n=game_request(s,UM_CHAT_STATUS,0,0);
   if(n!=4 || (game_reply[2]&~UM_OOB)!=UM_OK || (game_reply[3]!=0&&game_reply[3]!=2))return 0;
   if(!game_reply[3])game_messages.phase++;
  }
 }
 if(at==600){
  if(game_messages.phase!=7 || game_messages.received!=2 || !game_messages.busy)return 0;
  game_messages.phase=game_messages.tx=game_messages.rx=game_messages.received=game_messages.busy=0;
  game_messages.cycle++;
 }
 return 1;
}
