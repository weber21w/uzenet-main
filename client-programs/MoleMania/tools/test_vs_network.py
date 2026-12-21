#!/usr/bin/env python3
"""Host fault-injection tests for the actual v4 game adapter and ESP endpoints.
Linux/WSL: requires UzeNet custom-firmware sources and a C compiler/OpenSSL.
No external network is used. The companion AVR test covers physical UART timing.
"""
import ctypes as C,json,subprocess
from pathlib import Path
R=Path(__file__).resolve().parents[1];D=R/'build/vs-network-host';D.mkdir(parents=True,exist_ok=True)
F=Path('/mnt/c/uzenet-master/custom-firmware')
(D/'uzebox.h').write_text("""#pragma once
#include <stdint.h>
uint16_t GetVsyncCounter(void);
void InitUartRxBuffer(void);void InitUartTxBuffer(void);
int16_t UartReadChar(void);uint8_t UartSendChar(uint8_t);
uint8_t UartUnreadCount(void);uint8_t IsUartRxBufferEmpty(void);
uint8_t IsUartTxBufferEmpty(void);
""")
(D/'host.c').write_text("""#include <stdint.h>
#include <string.h>
#include "net/mole_network.c"
#include "vs_game.h"
static uint8_t input[64],output[8],ih,it,oh,ot,pin,started;
static uint16_t clock_tick;
static MoleVs game;
uint16_t GetVsyncCounter(void){return clock_tick;}
void InitUartRxBuffer(void){ih=it=0;}void InitUartTxBuffer(void){oh=ot=0;}
int16_t UartReadChar(void){if(ih==it)return -1;uint8_t b=input[it];it=(it+1)&63;return b;}
uint8_t UartSendChar(uint8_t b){if(((oh+1)&7)==ot)return 1;output[oh]=b;oh=(oh+1)&7;return 0;}
uint8_t UartUnreadCount(void){return (ih-it)&63;}
uint8_t IsUartRxBufferEmpty(void){return ih==it;}uint8_t IsUartTxBufferEmpty(void){return oh==ot;}
void um_drive(uint8_t low){(void)low;}uint8_t um_pin(void){return pin;}
void un_put(uint8_t b){(void)b;}
void HostReset(void){memset(&net,0,sizeof(net));clock_tick=started=0;pin=1;MoleNetBegin();}
void HostRx(uint8_t b){uint8_t next=(ih+1)&63;if(next!=it){input[ih]=b;ih=next;}else __builtin_trap();}
int HostTx(void){if(ot==oh)return -1;uint8_t b=output[ot];ot=(ot+1)&7;return b;}
unsigned HostSerial(void){return net.serial.phase;}
unsigned HostPhase(void){return net.phase;}
unsigned HostFrame(void){return game.frame;}
unsigned HostHash(void){return MoleVsHash(&game);}
unsigned HostTag(void){return net.serial.tag;}
unsigned HostPending(void){return net.serial.pending;}
void HostMutate(void){game.muddy.x^=1;}
void HostTick(uint16_t pad){
 ++clock_tick;pin=net.serial.phase==UM_LOW_ACK?0:1;
 MoleNetPoll();
 if(net.phase==MOLE_NET_PLAY){
  if(!started){MoleVsInit(&game,MoleNetSeed());started=1;}
  uint16_t pads[2],expected=net.preview_prefix?0:net.preview[0];
  if(MoleNetTake(pads)){
   if(pads[MoleNetSeat()]!=expected)__builtin_trap();
   MoleVsStep(&game,pads);
   if(game.phase==VS_QUIT)MoleNetEnd();
   else if(!(game.frame%120))MoleNetCheck(game.frame-1,MoleVsHash(&game));
  }
  MoleNetSend(pad);
  if(MoleNetPreviewCount()>4)__builtin_trap();
 }
}
""")
def run(*args):subprocess.run(list(map(str,args)),cwd=R,check=True)
run('cc','-std=c99','-O2','-fPIC','-shared','-I'+str(F/'include'),*[F/'src'/('un_'+n+'.c') for n in ('wire','endpoint','services','game','client','direct','relay','pace','oob')],F/'tests/relay_crypto.c',R/'tools/vs_peer_fixture.c','-lcrypto','-o',D/'peer.so')
for i in range(2):run('cc','-std=c99','-O2','-fPIC','-shared','-Wl,-Bsymbolic','-I'+str(D),'-I'+str(R),'-I'+str(R/'net'),D/'host.c',R/'net/mole_uart.c',R/'net/un_minimal.c',R/'net/un_wire.c',R/'vs_game.c','-o',D/f'host{i}.so')
peer=C.CDLL(str(D/'peer.so'));clients=[C.CDLL(str(D/f'host{i}.so')) for i in range(2)]
def record(kind,payload):
 data=bytes([kind])+bytes(payload);crc=0
 for b in data:
  crc^=b
  for _ in range(8):crc=((crc<<1)^(7 if crc&128 else 0))&255
 return bytes([126])+b''.join(bytes([125,b^32]) if b in (125,126) else bytes([b]) for b in data+bytes([crc]))+bytes([126])
def inject(c,data):
 for b in data:c.HostRx(b)
at=[b'+++',b'AT\r\n',b'AT+UART_CUR=57600,8,1,0,0\r\n',b'AT\r\n',b'AT+CIPSEND\r\n']
now=0;steps=[0,0];buf=[bytearray(),bytearray()];caps=[False,False]
def reset():
 global now,steps,buf,caps
 peer.fixture_reset();now=0;steps=[0,0];buf=[bytearray(),bytearray()];caps=[False,False]
 for c in clients:c.HostReset()
def tick(pads=(0,0),drop=None,corrupt=None,mute=False):
 global now
 now+=17
 for i,c in enumerate(clients):
  c.HostTick(pads[i])
  while (b:=c.HostTx())>=0:
   if steps[i]<5:
    buf[i].append(b);assert at[steps[i]].startswith(buf[i]),(i,steps[i],buf[i])
    if bytes(buf[i])==at[steps[i]]:
     if steps[i] in (1,3):inject(c,b'\r\nOK\r\n')
     elif steps[i]==4:inject(c,b'\r\nOK\r\n>')
     steps[i]+=1;buf[i].clear()
   elif not mute:peer.fixture_byte(i,b,now)
  if c.HostSerial()==5 and not caps[i]:inject(c,record(0x80,[85,78,4,2,255,1,0,7,6,40]));caps[i]=True
 if not mute:peer.fixture_poll(now)
 did_drop=did_corrupt=False
 for i,c in enumerate(clients):
  data=[]
  while (b:=peer.fixture_take(i))>=0:data.append(b)
  if data and not mute:
   if drop==i:did_drop=True;continue
   if corrupt==i and len(data)>5:data[3]^=1;did_corrupt=True
   inject(c,data)
 return did_drop,did_corrupt
def connect():
 reset()
 for _ in range(400):
  tick()
  if all(c.HostPhase()==4 for c in clients):return
 raise AssertionError('matching failed')
connect();lost=bad=wrapped=False;tags=[c.HostTag() for c in clients];states={};paired=0
for field in range(1800):
 frames=[c.HostFrame() for c in clients]
 drop=0 if min(frames)>70 and not lost and peer.fixture_opcode(0)==3 else None
 corrupt=1 if min(frames)>160 and not bad and peer.fixture_opcode(1)==3 else None
 # The endpoints retain replies; repeated lost/corrupt deliveries stop after
 # one field. Identical-tag retries must recover without double simulation.
 dl,dc=tick((256 if field%40<10 else 0,256 if field%40<10 else 0),drop,corrupt)
 lost|=dl;bad|=dc
 for i,c in enumerate(clients):
  t=c.HostTag();wrapped|=t<tags[i];tags[i]=t
 for i,c in enumerate(clients):
  assert c.HostPhase()!=5
  f=c.HostFrame();h=c.HostHash()
  if f in states and i!=states[f][0]:assert h==states[f][1],(field,f,'hash divergence');paired+=1
  else:states[f]=(i,h)
 if min(c.HostFrame() for c in clients)>420:break
assert lost and bad and wrapped and peer.fixture_forced_wait() and paired>300 and all(peer.fixture_checks(i)>=3 for i in range(2))
# Withhold every endpoint response. Pending RUN waits stop the game before
# the bounded five-second session timeout, and errors cannot expose old pads.
frames=[c.HostFrame() for c in clients]
for _ in range(340):tick(mute=True)
assert all(c.HostPhase()==5 for c in clients)
assert all(c.HostFrame()<=f+1 for c,f in zip(clients,frames))
# A syntactically valid but wrong-sized RUN is rejected, rather than read
# beyond its payload or treated as neutral remote input.
connect()
for _ in range(30):
 tick()
 if clients[0].HostPending():break
inject(clients[0],record(0xb1,[clients[0].HostTag(),0x80,0,0,0]))
clients[0].HostTick(0);assert clients[0].HostPhase()==5
# Divergent gameplay reaches real CHECK services and terminates both clients.
connect()
for field in range(1000):
 tick()
 if min(c.HostFrame() for c in clients)>30:break
clients[0].HostMutate()
for _ in range(1000):
 tick()
 if all(c.HostPhase()==5 for c in clients):break
assert all(c.HostPhase()==5 for c in clients)
assert any(peer.fixture_desync(i) for i in range(2))
# A delayed seat must reach the same exit boundary before END tears down
# input history. Both endpoints acknowledge a normal end, not an error.
connect()
for _ in range(300):
 tick((12,12))
 if all(c.HostPhase()==7 for c in clients):break
 assert all(c.HostPhase()!=5 for c in clients)
assert all(c.HostPhase()==7 for c in clients)
assert all(peer.fixture_barriers(i)>=2 for i in range(2))
report=dict(passed=True,exit_barrier=True,paired_states=paired,lost_reply=True,corrupt_crc=True,tag_wrap=wrapped,check_wait=True,peer_timeout=True,malformed_run=True,checksum_divergence=True)
(D/'verification.json').write_text(json.dumps(report,indent=2)+'\n');print('PASS UzeNet faults:',json.dumps(report))
