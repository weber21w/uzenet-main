"""Add a timed test UART to the PRIVATE CUzeBox copy, not upstream."""
from pathlib import Path
def patch(directory):
    p=directory/'cu_avr.c';s=p.read_text()
    anchor='static boole    profiler_enabled = FALSE;'
    assert s.count(anchor)==1
    s=s.replace(anchor,anchor+'\n'+(Path(__file__).with_name('network_uart_probe.inc')).read_text())
    # Track RX enable and PA7 transitions even when the AVR is not reading
    # UART status. Lazy pumping otherwise backdates bytes across a pause.
    anchor='   if(stack_probe_enabled){'
    assert s.count(anchor)==1
    s=s.replace(anchor,'   if(np_active)np_pump();\n'+anchor)
    s=s.replace('cu_esp_uzebox_write(cval, cpu_state.cycle);','if(np_active)np_write(cval);else cu_esp_uzebox_write(cval, cpu_state.cycle);')
    s=s.replace('ret = cu_esp_uzebox_read(cpu_state.cycle);','ret = np_active?np_read():cu_esp_uzebox_read(cpu_state.cycle);')
    s=s.replace('cpu_state.iors[CU_IO_UCSR0A] |= cu_esp_uzebox_status(cpu_state.cycle);','cpu_state.iors[CU_IO_UCSR0A] |= np_active?np_status():cu_esp_uzebox_status(cpu_state.cycle);')
    anchor='static auint cu_avr_read_io(auint port)'
    before,after=s.split(anchor,1)
    after=after.replace('switch (port){','''switch (port){
  case CU_IO_PINA:
   ret=cpu_state.iors[port];
   if(np_active)ret=(ret&127U)|((np_ack||np_ready())?0U:128U);
   break;
''',1)
    p.write_text(before+anchor+after)
    p=directory/'api_server.c';s=p.read_text()
    anchor='static void api_handle_stack(char* rest)'
    s=s.replace(anchor,r'''extern int cu_avr_net_probe(unsigned op,unsigned value);
static void api_net_probe(char *rest){
 char out[2048],*tok=api_next_token(&rest);int n=0,v;
 if(tok && !strcmp(tok,"ON"))cu_avr_net_probe(0,0);
 else if(tok && !strcmp(tok,"ACK")){
  tok=api_next_token(&rest);cu_avr_net_probe(1,tok?atoi(tok):0);
 }else if(tok && !strcmp(tok,"RX")){
  while((tok=api_next_token(&rest))!=NULL)if(cu_avr_net_probe(2,atoi(tok))<0){
   api_queue_json("{\"ok\":0,\"error\":\"test RX queue full\"}");return;
  }
 }
 n=snprintf(out,sizeof out,"{\"ok\":1,\"overrun\":%d,\"pending\":%d,\"ready\":%d,\"received\":%d,\"tx\":[",
  cu_avr_net_probe(4,0),cu_avr_net_probe(5,0),cu_avr_net_probe(6,0),cu_avr_net_probe(7,0));
 int first=1;while((v=cu_avr_net_probe(3,0))>=0){
  n+=snprintf(out+n,sizeof(out)-n,"%s%d",first?"":",",v);first=0;
 }
 snprintf(out+n,sizeof(out)-n,"]}");api_queue_json(out);
}
'''+anchor)
    anchor='}else if ((strcmp(cmd, "STACK") == 0)'
    assert s.count(anchor)==1
    s=s.replace(anchor,'}else if (strcmp(cmd, "NET_PROBE") == 0){\n api_net_probe(rest);\n '+anchor)
    p.write_text(s)
